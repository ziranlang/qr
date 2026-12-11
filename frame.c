#include "result.h"
#include "scan.h"

#include <stdlib.h>
#include <string.h>

static unsigned byte_at(zx_value bytes, size_t index) {
  return (unsigned)zxv_char_code(bytes, index);
}

static unsigned little_endian(zx_value bytes, size_t index) {
  return byte_at(bytes, index) | byte_at(bytes, index + 1) << 8 |
         byte_at(bytes, index + 2) << 16 | byte_at(bytes, index + 3) << 24;
}

zx_value qr_scan_frame(zx_value bytes, zx_value mime) {
  int rgba = zxv_equal(mime, zxv_string("image/x-ziran-rgba"));
  if ((!rgba && !zxv_equal(mime, zxv_string("image/x-ziran-gray"))) ||
      !zxv_is_string(bytes) || zxv_length(bytes) < 8) {
    return qr_failure("format");
  }
  unsigned width = little_endian(bytes, 0), height = little_endian(bytes, 4);
  size_t area = (size_t)width * height;
  if (width == 0 || height == 0 || width > ZX_QR_SIDE_LIMIT ||
      height > ZX_QR_SIDE_LIMIT || zxv_length(bytes) - 8 != area * (rgba ? 4u : 1u)) {
    return qr_failure("format");
  }
  unsigned char *gray = malloc(area);
  char *text = malloc(ZX_QR_TEXT_LIMIT + 1);
  if (!gray || !text) {
    free(gray);
    free(text);
    return qr_failure("memory");
  }
  if (rgba) {
    for (size_t i = 0; i < area; i++) {
      size_t pixel = 8 + i * 4;
      gray[i] = (unsigned char)((byte_at(bytes, pixel) * 77 +
                                 byte_at(bytes, pixel + 1) * 150 +
                                 byte_at(bytes, pixel + 2) * 29) >>
                                8);
    }
  } else {
    for (size_t i = 0; i < area; i++) {
      gray[i] = (unsigned char)byte_at(bytes, i + 8);
    }
  }
  size_t written = 0;
  const char *problem =
      zx_qr_scan_gray(gray, width, height, width, text, ZX_QR_TEXT_LIMIT, &written);
  zx_value result;
  if (problem) {
    result = qr_failure(problem);
  } else {
    text[written] = 0;
    result = zxv_object();
    zxv_set(result, zxv_string("ok"), zxv_boolean(1));
    zxv_set(result, zxv_string("text"), zxv_string(text));
  }
  memset(gray, 0, area);
  memset(text, 0, written);
  free(gray);
  free(text);
  return result;
}
