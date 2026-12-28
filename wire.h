#ifndef ZIRAN_QR_WIRE_H
#define ZIRAN_QR_WIRE_H
#include "../json/host.h"
#include <string.h>

static ZxValue field(ZxRuntime *runtime, ZxValue object, const char *key) {
  return object.type == ZX_OBJECT ? zx_get(runtime, object, zx_utf8(runtime, key))
                                  : zx_void();
}

static int equals(ZxValue text, const char *word) {
  if (text.type != ZX_STRING || text.heap->length != strlen(word)) {
    return 0;
  }
  for (size_t i = 0; i < text.heap->length; i++) {
    if (text.heap->text[i] != (unsigned char)word[i]) {
      return 0;
    }
  }
  return 1;
}

/* Replies are raw JSON data. A value with no RFC 8259 form is a defect in
 * this provider: fail with its name instead of dropping it. */
static ZxValue qr_wire(ZxRuntime *r, ZxValue data) {
  ZiranJsonHostResult written = ziran_json_host_write(r, data);
  if (written.error) {
    zx_error("qr JSON data: %s", written.error);
  }
  return written.value;
}

static ZxValue response(ZxRuntime *r, const char *state, const char *key,
                        ZxValue value) {
  ZxValue keys[] = {zx_utf8(r, "state"), zx_utf8(r, key)};
  ZxValue fields[] = {zx_utf8(r, state), value};
  return qr_wire(r, zx_object(r, keys, fields, 2));
}

#endif
