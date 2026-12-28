#include "windows_io.h"
#include "image-host.h"
#include "services.h"
#include "zx/heap.h"
#include "wire.h"
#include <stdio.h>

static ZxValue reply(ZxRuntime *r, Output *out) {
  if (out->error) {
    return response(r, "error", "reason", zx_utf8(r, out->error));
  }
  if (!out->width) {
    return response(r, "done", "value",
                    zx_utf8_bytes(r, (const char *)out->bytes, out->length));
  }
  ZxValue bytes = zx_heap_value(r, ZX_STRING, out->length + 8);
  for (int i = 0; i < 4; i++) {
    bytes.heap->text[i] = (out->width >> (i * 8)) & 255;
    bytes.heap->text[i + 4] = (out->height >> (i * 8)) & 255;
  }
  for (size_t i = 0; i < out->length; i++) {
    bytes.heap->text[i + 8] = out->bytes[i];
  }
  return zx_qr_host_frame(r, bytes, "image/x-ziran-rgba");
}

static ZxValue encoded_frame(ZxRuntime *r, const unsigned char *bytes, size_t length,
                             const char *mime) {
  const GUID *type = !strcmp(mime, "image/png")    ? &GUID_ContainerFormatPng
                     : !strcmp(mime, "image/jpeg") ? &GUID_ContainerFormatJpeg
                                                   : NULL;
  Output out = {0};
  decode_pixels(&out, bytes, length, type);
  ZxValue result = out.error ? zx_utf8(r, out.error) : reply(r, &out);
  clear_output(&out);
  return result;
}

static void reset_picker(Picker *p) {
  CloseHandle(p->thread);
  p->thread = NULL;
  p->id = 0;
  p->cancelled = 0;
  clear_output(&p->output);
}

static ZxValue picker_call(ZxRuntime *r, void *opaque, ZxValue input) {
  Picker *p = opaque;
  if (input.type == ZX_NUMBER) {
    return zx_qr_host_image_with_decoder(r, input, encoded_frame);
  }
  if (input.type != ZX_STRING || input.heap->length > 2048) {
    return zx_void();
  }
  if (p->thread && !p->id && WaitForSingleObject(p->thread, 0) == WAIT_OBJECT_0) {
    reset_picker(p);
  }
  ZxValue query = ziran_json_host_read(r, input).value;
  ZxValue op = field(r, query, "op");
  if (equals(op, "available")) {
    return zx_utf8(r, "{\"state\":\"done\"}");
  }
  if (equals(op, "decode")) {
    ZxValue path = field(r, query, "path"), max = field(r, query, "max");
    if (path.type != ZX_STRING || !path.heap->length || max.type != ZX_NUMBER ||
        !(max.number >= 1 && max.number <= FILE_LIMIT - 1)) {
      return zx_utf8(r, "{\"state\":\"error\",\"reason\":\"request\"}");
    }
    WCHAR name[2049] = {0};
    if (path.heap->length >= ARRAYSIZE(name)) {
      return zx_utf8(r, "{\"state\":\"error\",\"reason\":\"request\"}");
    }
    memcpy(name, path.heap->text, path.heap->length * sizeof(WCHAR));
    Output out = {.error = "read"};
    if (wcslen(name) == path.heap->length) {
      read_file(&out, name, (DWORD)max.number);
    }
    ZxValue result = reply(r, &out);
    clear_output(&out);
    return result;
  }
  char id[16];
  if (equals(op, "open")) {
    if (p->thread || p->next == INT_MAX ||
        !(p->thread = CreateThread(NULL, 0, choose_file, p, 0, NULL))) {
      return zx_utf8(r, "{\"state\":\"error\"}");
    }
    p->id = ++p->next;
    snprintf(id, sizeof(id), "%u", p->id);
    return response(r, "pending", "id", zx_utf8(r, id));
  }
  snprintf(id, sizeof(id), "%u", p->id);
  if (!p->id || !equals(field(r, query, "id"), id)) {
    return zx_utf8(r, "{\"state\":\"error\"}");
  }
  if (equals(op, "cancel")) {
    cancel_picker(p);
    return zx_utf8(r, "{\"state\":\"cancelled\"}");
  }
  if (!equals(op, "poll")) {
    return zx_utf8(r, "{\"state\":\"error\"}");
  }
  if (WaitForSingleObject(p->thread, 0) != WAIT_OBJECT_0) {
    return zx_utf8(r, "{\"state\":\"pending\"}");
  }
  ZxValue result =
      p->cancelled ? zx_utf8(r, "{\"state\":\"cancelled\"}") : reply(r, &p->output);
  reset_picker(p);
  return result;
}

static void dispose(void *data) {
  Picker *p = data;
  if (p->thread) {
    cancel_picker(p);
    WaitForSingleObject(p->thread, INFINITE);
    reset_picker(p);
  }
  free(p);
}

void zx_qr_prepare(ZxRuntime *r, void *platform) {
  (void)platform;
  Picker *p = calloc(1, sizeof(*p));
  if (!p) {
    zx_error("qr: cannot allocate picker");
  }
  zx_register_value_service(r, "qr", picker_call, p, dispose);
}
