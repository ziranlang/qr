#include "services.h"
#include "zx/heap.h"
#include "zx/json.h"

#include <errno.h>
#include <fcntl.h>
#include <gtk/gtk.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <zbar.h>

#define FILE_LIMIT (10u * 1024u * 1024u)
#define TEXT_LIMIT 65535u
#define SIDE_LIMIT 4096u

/* The picker gives one local file to a worker. Its original path and bytes are
 * never returned to the guest. */
typedef struct {
  GString *text;
  const char *error;
} Output;

typedef struct {
  GtkWidget *dialog;
  GCancellable *cancel;
  Output *output;
  unsigned next, id;
  gboolean working, cancelled;
} Picker;

typedef struct {
  gboolean valid;
} Bounds;

static void bound_image(GdkPixbufLoader *loader, int width, int height, void *opaque) {
  Bounds *bounds = opaque;
  bounds->valid = width > 0 && height > 0 && (unsigned)width <= SIDE_LIMIT &&
                  (unsigned)height <= SIDE_LIMIT;
  if (!bounds->valid) {
    gdk_pixbuf_loader_set_size(loader, 1, 1);
  }
}

static gboolean text_bytes(const char *text, size_t length) {
  return length > 0 && length <= TEXT_LIMIT && !memchr(text, '\0', length) &&
         g_utf8_validate(text, (gssize)length, NULL);
}

static const char *decode_codes(const unsigned char *bytes, size_t size,
                                const char *format, GString *text) {
  GdkPixbufLoader *loader = gdk_pixbuf_loader_new_with_type(format, NULL);
  if (!loader) {
    return "format";
  }
  Bounds bounds = {FALSE};
  g_signal_connect(loader, "size-prepared", G_CALLBACK(bound_image), &bounds);
  gboolean wrote = gdk_pixbuf_loader_write(loader, bytes, size, NULL);
  gboolean closed = gdk_pixbuf_loader_close(loader, NULL);
  GdkPixbuf *bitmap = gdk_pixbuf_loader_get_pixbuf(loader);
  if (!wrote || !closed || !bounds.valid || !bitmap) {
    g_object_unref(loader);
    return "format";
  }
  int width = gdk_pixbuf_get_width(bitmap), height = gdk_pixbuf_get_height(bitmap);
  int stride = gdk_pixbuf_get_rowstride(bitmap),
      channels = gdk_pixbuf_get_n_channels(bitmap);
  size_t area = (size_t)width * (size_t)height;
  unsigned char *gray = g_try_malloc(area);
  zbar_image_scanner_t *scanner = gray ? zbar_image_scanner_create() : NULL;
  zbar_image_t *image = scanner ? zbar_image_create() : NULL;
  if (image) {
    const unsigned char *rgb = gdk_pixbuf_read_pixels(bitmap);
    for (int y = 0; y < height; y++) {
      for (int x = 0; x < width; x++) {
        const unsigned char *pixel = rgb + y * stride + x * channels;
        gray[y * width + x] =
            (unsigned char)((pixel[0] * 77 + pixel[1] * 150 + pixel[2] * 29) >> 8);
      }
    }
    zbar_image_scanner_set_config(scanner, ZBAR_NONE, ZBAR_CFG_ENABLE, 0);
    zbar_image_scanner_set_config(scanner, ZBAR_QRCODE, ZBAR_CFG_ENABLE, 1);
    zbar_image_set_format(image, zbar_fourcc('Y', '8', '0', '0'));
    zbar_image_set_size(image, (unsigned)width, (unsigned)height);
    zbar_image_set_data(image, gray, area, NULL);
    if (zbar_scan_image(scanner, image) > 0) {
      for (const zbar_symbol_t *symbol = zbar_image_first_symbol(image); symbol;
           symbol = zbar_symbol_next(symbol)) {
        const char *code = zbar_symbol_get_data(symbol);
        unsigned length = zbar_symbol_get_data_length(symbol);
        if (zbar_symbol_get_type(symbol) == ZBAR_QRCODE && text_bytes(code, length) &&
            text->len + length + (text->len > 0) <= TEXT_LIMIT) {
          if (text->len > 0) {
            g_string_append_c(text, '\n');
          }
          g_string_append_len(text, code, length);
        }
      }
    }
    zbar_image_destroy(image);
  }
  if (scanner) {
    zbar_image_scanner_destroy(scanner);
  }
  if (gray) {
    explicit_bzero(gray, area);
    g_free(gray);
  }
  g_object_unref(loader);
  return text->len > 0 ? NULL : "qr";
}

static void destroy_output(void *opaque) {
  Output *result = opaque;
  if (result) {
    explicit_bzero(result->text->str, result->text->allocated_len);
    g_string_free(result->text, TRUE);
    g_free(result);
  }
}

static Output *read_file(const char *path, GCancellable *cancel, uint64_t limit) {
  Output *result = g_new0(Output, 1);
  result->text = g_string_new(NULL);
  result->error = "read";
  int file = open(path, O_RDONLY | O_CLOEXEC | O_NONBLOCK);
  if (file < 0) {
    return result;
  }
  struct stat info;
  if (fstat(file, &info) < 0 || !S_ISREG(info.st_mode) || info.st_size <= 0) {
    close(file);
    return result;
  }
  if ((uint64_t)info.st_size > limit) {
    close(file);
    result->error = "size";
    return result;
  }
  size_t size = (size_t)info.st_size;
  unsigned char *bytes = g_try_malloc(size);
  size_t offset = 0;
  while (bytes && offset < size && (!cancel || !g_cancellable_is_cancelled(cancel))) {
    ssize_t amount = read(file, bytes + offset, size - offset);
    if (amount < 0 && errno == EINTR) {
      continue;
    }
    if (amount <= 0) {
      break;
    }
    offset += (size_t)amount;
  }
  unsigned char extra;
  if (offset == size && read(file, &extra, 1) == 0 &&
      (!cancel || !g_cancellable_is_cancelled(cancel))) {
    const char *type = NULL;
    if (size >= 8 && memcmp(bytes, "\x89PNG\r\n\x1a\n", 8) == 0) {
      type = "png";
    } else if (size > 3 && bytes[0] == 0xff && bytes[1] == 0xd8) {
      type = "jpeg";
    }
    if (type) {
      result->error = decode_codes(bytes, size, type, result->text);
    } else if (text_bytes((const char *)bytes, size)) {
      g_string_append_len(result->text, (const char *)bytes, (gssize)size);
      result->error = NULL;
    } else {
      result->error = size > TEXT_LIMIT ? "size" : "format";
    }
  }
  close(file);
  if (bytes) {
    explicit_bzero(bytes, size);
    g_free(bytes);
  }
  return result;
}

static void worker(GTask *task, void *source, void *data, GCancellable *cancel) {
  (void)source;
  g_task_return_pointer(task, read_file(data, cancel, FILE_LIMIT - 1), destroy_output);
}

static void completed(GObject *source, GAsyncResult *result, void *data) {
  (void)source;
  Picker *picker = data;
  picker->output = g_task_propagate_pointer(G_TASK(result), NULL);
  picker->working = FALSE;
  g_clear_object(&picker->cancel);
  if (!picker->id) {
    destroy_output(picker->output);
    picker->output = NULL;
  }
}

static void picked(GtkDialog *dialog, int response, void *data) {
  Picker *picker = data;
  char *path = response == GTK_RESPONSE_ACCEPT
                   ? gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog))
                   : NULL;
  picker->dialog = NULL;
  gtk_widget_destroy(GTK_WIDGET(dialog));
  if (!path) {
    picker->cancelled = TRUE;
    return;
  }
  picker->cancel = g_cancellable_new();
  picker->working = TRUE;
  GTask *task = g_task_new(NULL, picker->cancel, completed, picker);
  g_task_set_task_data(task, path, g_free);
  g_task_run_in_thread(task, worker);
  g_object_unref(task);
}

static void cancel_picker(Picker *picker) {
  picker->id = 0;
  if (picker->dialog) {
    GtkWidget *dialog = picker->dialog;
    picker->dialog = NULL;
    gtk_widget_destroy(dialog);
  }
  if (picker->cancel) {
    g_cancellable_cancel(picker->cancel);
  }
  destroy_output(picker->output);
  picker->output = NULL;
  picker->cancelled = FALSE;
}

static ZxValue field(ZxRuntime *runtime, ZxValue object, const char *key) {
  return object.type == ZX_OBJECT ? zx_get(runtime, object, zx_utf8(runtime, key))
                                  : zx_void();
}

static gboolean equals(ZxValue text, const char *word) {
  if (text.type != ZX_STRING || text.heap->length != strlen(word)) {
    return FALSE;
  }
  for (size_t i = 0; i < text.heap->length; i++) {
    if (text.heap->text[i] != (unsigned char)word[i]) {
      return FALSE;
    }
  }
  return TRUE;
}

static ZxValue response(ZxRuntime *r, const char *state, const char *key,
                        ZxValue value) {
  ZxValue keys[] = {zx_utf8(r, "state"), zx_utf8(r, key)};
  ZxValue fields[] = {zx_utf8(r, state), value};
  return zx_json_stringify(r, zx_object(r, keys, fields, 2));
}

static ZxValue reply(ZxRuntime *r, Output *output) {
  if (!output || output->error) {
    return response(r, "error", "reason", zx_utf8(r, output ? output->error : "read"));
  }
  return response(r, "done", "value",
                  zx_utf8_bytes(r, output->text->str, output->text->len));
}

static ZxValue picker_call(ZxRuntime *r, void *opaque, ZxValue input) {
  Picker *picker = opaque;
  if (input.type != ZX_STRING || input.heap->length > 2048) {
    return zx_void();
  }
  for (int i = 0; i < 32 && g_main_context_pending(NULL); i++) {
    g_main_context_iteration(NULL, FALSE);
  }
  ZxValue query = field(r, zx_json_parse(r, input, 1), "value");
  ZxValue op = field(r, query, "op");
  if (equals(op, "available")) {
    return zx_utf8(r, gtk_init_check(NULL, NULL) ? "{\"state\":\"done\"}"
                                                 : "{\"state\":\"unavailable\"}");
  }
  if (equals(op, "decode")) {
    ZxValue path = field(r, query, "path"), max = field(r, query, "max");
    if (path.type != ZX_STRING || path.heap->length == 0 || max.type != ZX_NUMBER ||
        !(max.number >= 1 && max.number <= FILE_LIMIT - 1)) {
      return zx_utf8(r, "{\"state\":\"error\",\"reason\":\"request\"}");
    }
    size_t length = 0;
    char *name = zx_to_utf8_bytes(r, path, &length);
    Output *output = NULL;
    if (strlen(name) == length) {
      output = read_file(name, NULL, (uint64_t)max.number);
    }
    free(name);
    ZxValue result = reply(r, output);
    destroy_output(output);
    return result;
  }
  if (equals(op, "open")) {
    if (picker->working || picker->id || picker->next == 2147483647u ||
        !gtk_init_check(NULL, NULL)) {
      return zx_utf8(r, "{\"state\":\"error\"}");
    }
    picker->id = ++picker->next;
    picker->dialog = gtk_file_chooser_dialog_new(
        "Import text or a QR image", NULL, GTK_FILE_CHOOSER_ACTION_OPEN, "Cancel",
        GTK_RESPONSE_CANCEL, "Open", GTK_RESPONSE_ACCEPT, NULL);
    gtk_file_chooser_set_local_only(GTK_FILE_CHOOSER(picker->dialog), TRUE);
    GtkFileFilter *supported = gtk_file_filter_new();
    gtk_file_filter_set_name(supported, "Text, JSON and QR images");
    gtk_file_filter_add_pattern(supported, "*.[tT][xX][tT]");
    gtk_file_filter_add_pattern(supported, "*.[jJ][sS][oO][nN]");
    gtk_file_filter_add_mime_type(supported, "image/png");
    gtk_file_filter_add_mime_type(supported, "image/jpeg");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(picker->dialog), supported);
    GtkFileFilter *all = gtk_file_filter_new();
    gtk_file_filter_set_name(all, "All files");
    gtk_file_filter_add_pattern(all, "*");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(picker->dialog), all);
    g_signal_connect(picker->dialog, "response", G_CALLBACK(picked), picker);
    gtk_widget_show(picker->dialog);
    char id[16];
    g_snprintf(id, sizeof id, "%u", picker->id);
    return response(r, "pending", "id", zx_utf8(r, id));
  }
  char id[16];
  g_snprintf(id, sizeof id, "%u", picker->id);
  if (!picker->id || !equals(field(r, query, "id"), id)) {
    return zx_utf8(r, "{\"state\":\"error\"}");
  }
  if (equals(op, "cancel")) {
    cancel_picker(picker);
    return zx_utf8(r, "{\"state\":\"cancelled\"}");
  }
  if (!equals(op, "poll")) {
    return zx_utf8(r, "{\"state\":\"error\"}");
  }
  if (picker->dialog || picker->working) {
    return zx_utf8(r, "{\"state\":\"pending\"}");
  }
  ZxValue result = picker->cancelled ? zx_utf8(r, "{\"state\":\"cancelled\"}")
                                     : reply(r, picker->output);
  cancel_picker(picker);
  return result;
}

static void dispose(void *opaque) {
  Picker *picker = opaque;
  cancel_picker(picker);
  while (picker->working) {
    g_main_context_iteration(NULL, TRUE);
  }
  g_free(picker);
}

void zx_qr_prepare(ZxRuntime *r, void *platform) {
  (void)platform;
  zx_register_service(r, "qr", picker_call, g_new0(Picker, 1), dispose);
}
