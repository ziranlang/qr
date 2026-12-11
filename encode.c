#include "result.h"
#include "vendor/qrcodegen.h"

#include <stddef.h>

enum { MAX_TEXT_BYTES = 2953 };

static int correction(zx_value value) {
  if (zxv_equal(value, zxv_undefined())) {
    return qrcodegen_Ecc_MEDIUM;
  }
  if (!zxv_is_string(value) || zxv_length(value) != 1) {
    return -1;
  }
  switch ((int)zxv_char_code(value, 0)) {
  case 'L':
    return qrcodegen_Ecc_LOW;
  case 'M':
    return qrcodegen_Ecc_MEDIUM;
  case 'Q':
    return qrcodegen_Ecc_QUARTILE;
  case 'H':
    return qrcodegen_Ecc_HIGH;
  default:
    return -1;
  }
}

static size_t encode_utf8(zx_value text, uint8_t *bytes, int *eci) {
  size_t length = (size_t)zxv_length(text);
  size_t used = 0;
  for (size_t i = 0; i < length; i++) {
    unsigned int code = (unsigned int)zxv_char_code(text, i);
    if (code >= 0xd800 && code <= 0xdfff) {
      unsigned int low = i + 1 < length ? (unsigned int)zxv_char_code(text, i + 1) : 0;
      if (code <= 0xdbff && low >= 0xdc00 && low <= 0xdfff) {
        code = 0x10000 + ((code - 0xd800) << 10) + low - 0xdc00;
        i++;
      } else {
        code = 0xfffd;
      }
    }
    size_t count = code < 0x80 ? 1 : code < 0x800 ? 2 : code < 0x10000 ? 3 : 4;
    if (used + count > MAX_TEXT_BYTES) {
      return MAX_TEXT_BYTES + 1;
    }
    if (count == 1) {
      bytes[used] = (uint8_t)code;
    } else {
      *eci = 1;
      for (size_t byte = count - 1; byte > 0; byte--) {
        bytes[used + byte] = (uint8_t)(0x80 | (code & 63));
        code >>= 6;
      }
      bytes[used] = (uint8_t)((0xff << (8 - count)) | code);
    }
    used += count;
  }
  return used;
}

zx_value qr_encode(zx_value text, zx_value level) {
  int ecc = correction(level);
  if (!zxv_is_string(text) || ecc < 0) {
    return qr_failure("request");
  }
  if (zxv_length(text) > MAX_TEXT_BYTES) {
    return qr_failure("size");
  }
  uint8_t bytes[MAX_TEXT_BYTES];
  int eci = 0;
  size_t length = encode_utf8(text, bytes, &eci);
  if (length > MAX_TEXT_BYTES) {
    return qr_failure("size");
  }
  uint8_t eci_data[3], payload[MAX_TEXT_BYTES];
  struct qrcodegen_Segment segments[2];
  size_t segment_count = 0;
  if (eci) {
    segments[segment_count++] = qrcodegen_makeEci(26, eci_data);
  }
  segments[segment_count++] = qrcodegen_makeBytes(bytes, length, payload);
  uint8_t work[qrcodegen_BUFFER_LEN_MAX], code[qrcodegen_BUFFER_LEN_MAX];
  if (!qrcodegen_encodeSegmentsAdvanced(
          segments, segment_count, (enum qrcodegen_Ecc)ecc, qrcodegen_VERSION_MIN,
          qrcodegen_VERSION_MAX, qrcodegen_Mask_AUTO, false, work, code)) {
    return qr_failure("size");
  }
  int size = qrcodegen_getSize(code);
  zx_value modules = zxv_array();
  for (int y = 0; y < size; y++) {
    for (int x = 0; x < size; x++) {
      zxv_set(modules, zxv_number(y * size + x),
              zxv_number(qrcodegen_getModule(code, x, y)));
    }
  }
  zx_value result = zxv_object();
  zxv_set(result, zxv_string("ok"), zxv_boolean(1));
  zxv_set(result, zxv_string("size"), zxv_number(size));
  zxv_set(result, zxv_string("modules"), modules);
  return result;
}
