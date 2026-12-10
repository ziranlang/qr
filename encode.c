#include "vendor/qrcodegen.h"
#include "zx/heap.h"
#include <stdlib.h>

enum { MAX_TEXT_BYTES = 2953 };

void zx_qr_register_frames(ZxRuntime *);

static ZxValue failure(ZxRuntime *r, const char *reason) {
  ZxValue names[] = {zx_utf8(r, "ok"), zx_utf8(r, "error")};
  ZxValue values[] = {zx_boolean(0), zx_utf8(r, reason)};
  return zx_object(r, names, values, 2);
}

static int correction(ZxValue value, enum qrcodegen_Ecc *out) {
  if (value.type == ZX_VOID) {
    *out = qrcodegen_Ecc_MEDIUM;
    return 1;
  }
  if (value.type != ZX_STRING || value.heap->length != 1) {
    return 0;
  }
  switch (value.heap->text[0]) {
  case 'L':
    *out = qrcodegen_Ecc_LOW;
    return 1;
  case 'M':
    *out = qrcodegen_Ecc_MEDIUM;
    return 1;
  case 'Q':
    *out = qrcodegen_Ecc_QUARTILE;
    return 1;
  case 'H':
    *out = qrcodegen_Ecc_HIGH;
    return 1;
  default:
    return 0;
  }
}

static ZxValue encode(ZxRuntime *r, ZxValue self, const ZxValue *args, size_t count) {
  (void)self;
  enum qrcodegen_Ecc ecc;
  if (!count || args[0].type != ZX_STRING ||
      !correction(count > 1 ? args[1] : zx_void(), &ecc)) {
    return failure(r, "request");
  }
  if (args[0].heap->length > MAX_TEXT_BYTES) {
    return failure(r, "size");
  }
  size_t length;
  char *text = zx_to_utf8_bytes(r, args[0], &length);
  if (length > MAX_TEXT_BYTES) {
    free(text);
    return failure(r, "size");
  }
  uint8_t eci_data[3], payload[MAX_TEXT_BYTES];
  struct qrcodegen_Segment segments[2];
  size_t segment_count = 0;
  for (size_t i = 0; i < length; i++) {
    if ((unsigned char)text[i] >= 128) {
      segments[segment_count++] = qrcodegen_makeEci(26, eci_data);
      break;
    }
  }
  segments[segment_count++] =
      qrcodegen_makeBytes((const uint8_t *)text, length, payload);
  free(text);
  uint8_t work[qrcodegen_BUFFER_LEN_MAX], code[qrcodegen_BUFFER_LEN_MAX];
  if (!qrcodegen_encodeSegmentsAdvanced(segments, segment_count, ecc,
                                        qrcodegen_VERSION_MIN, qrcodegen_VERSION_MAX,
                                        qrcodegen_Mask_AUTO, false, work, code)) {
    return failure(r, "size");
  }
  int size = qrcodegen_getSize(code);
  ZxValue modules = zx_heap_value(r, ZX_ARRAY, (size_t)size * (size_t)size);
  for (int y = 0; y < size; y++) {
    for (int x = 0; x < size; x++) {
      modules.heap->items[y * size + x] = zx_number(qrcodegen_getModule(code, x, y));
    }
  }
  ZxValue names[] = {zx_utf8(r, "ok"), zx_utf8(r, "size"), zx_utf8(r, "modules")};
  ZxValue values[] = {zx_boolean(1), zx_number(size), modules};
  return zx_object(r, names, values, 3);
}

void zx_qr_register(ZxRuntime *r, void *platform) {
  (void)platform;
  zx_register_native(r, "qr.encode", encode);
  zx_qr_register_frames(r);
}
