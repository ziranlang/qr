#include "scan.h"
#include "vendor/quirc/quirc.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

int zx_qr_finder_count(const struct quirc *reader);

static int utf8_text(const uint8_t *text, size_t length) {
  size_t i = 0;
  while (i < length) {
    uint8_t first = text[i];
    size_t extra;
    uint32_t value;
    if (first == 0) {
      return 0;
    }
    if (first < 0x80) {
      i++;
      continue;
    }
    if (first >= 0xc2 && first <= 0xdf) {
      extra = 1;
      value = first & 0x1f;
    } else if (first >= 0xe0 && first <= 0xef) {
      extra = 2;
      value = first & 0x0f;
    } else if (first >= 0xf0 && first <= 0xf4) {
      extra = 3;
      value = first & 0x07;
    } else {
      return 0;
    }
    if (length - i <= extra) {
      return 0;
    }
    for (size_t k = 1; k <= extra; k++) {
      if ((text[i + k] & 0xc0) != 0x80) {
        return 0;
      }
      value = value << 6 | (text[i + k] & 0x3f);
    }
    if ((extra == 2 && (value < 0x800 || (value >= 0xd800 && value <= 0xdfff))) ||
        (extra == 3 && (value < 0x10000 || value > 0x10ffff))) {
      return 0;
    }
    i += extra + 1;
  }
  return 1;
}

static int ascii_text(const uint8_t *text, size_t length) {
  for (size_t i = 0; i < length; i++) {
    if (text[i] >= 0x80) {
      return 0;
    }
  }
  return 1;
}

static int readable(const struct quirc_data *data) {
  size_t length = (size_t)data->payload_len;
  if (!utf8_text(data->payload, length)) {
    return 0;
  }
  if (data->data_type == QUIRC_DATA_TYPE_KANJI ||
      (data->eci != 0 && data->eci != QUIRC_ECI_UTF_8)) {
    return ascii_text(data->payload, length);
  }
  return 1;
}

static int read_codes(struct quirc *reader, const unsigned char *gray, unsigned width,
                      unsigned height, size_t stride, int scale, char *text,
                      size_t capacity, size_t *length) {
  unsigned diagonal = (unsigned)((width + height) * 0.7072) + 1;
  unsigned target_width = scale ? width * (unsigned)scale : diagonal,
           target_height = scale ? height * (unsigned)scale : diagonal;
  if (quirc_resize(reader, (int)target_width, (int)target_height) < 0) {
    return -1;
  }
  uint8_t *image = quirc_begin(reader, NULL, NULL);
  if (scale == 0) {
    double half_out = diagonal / 2.0, cx = width / 2.0, cy = height / 2.0;
    for (unsigned y = 0; y < target_height; y++) {
      for (unsigned x = 0; x < target_width; x++) {
        double dx = x + 0.5 - half_out, dy = y + 0.5 - half_out;
        double sx = (dx - dy) * 0.70710678 + cx - 0.5,
               sy = (dx + dy) * 0.70710678 + cy - 0.5;
        uint8_t value = 255;
        if (sx >= 0 && sy >= 0 && sx < width - 1 && sy < height - 1) {
          unsigned ix = (unsigned)sx, iy = (unsigned)sy;
          double fx = sx - ix, fy = sy - iy;
          const unsigned char *row = gray + (size_t)iy * stride + ix;
          double top = row[0] * (1 - fx) + row[1] * fx;
          double bottom = row[stride] * (1 - fx) + row[stride + 1] * fx;
          value = (uint8_t)(top * (1 - fy) + bottom * fy + 0.5);
        }
        image[(size_t)y * target_width + x] = value;
      }
    }
  } else if (scale == 1) {
    for (unsigned y = 0; y < height; y++) {
      memcpy(image + (size_t)y * width, gray + (size_t)y * stride, width);
    }
  } else {
    for (unsigned y = 0; y < target_height; y++) {
      unsigned top = y / 2, bottom = top + (y & 1 && top + 1 < height);
      for (unsigned x = 0; x < target_width; x++) {
        unsigned left = x / 2, right = left + (x & 1 && left + 1 < width);
        unsigned sum = gray[(size_t)top * stride + left] +
                       gray[(size_t)top * stride + right] +
                       gray[(size_t)bottom * stride + left] +
                       gray[(size_t)bottom * stride + right];
        image[(size_t)y * target_width + x] = (uint8_t)((sum + 2) / 4);
      }
    }
  }
  quirc_end(reader);
  struct quirc_code *code = malloc(sizeof *code);
  struct quirc_data *data = code ? malloc(sizeof *data) : NULL;
  int found = data ? 0 : -1;
  int count = data ? quirc_count(reader) : 0;
  for (int i = 0; i < count; i++) {
    quirc_extract(reader, i, code);
    quirc_decode_error_t error = quirc_decode(code, data);
    if (error == QUIRC_ERROR_DATA_ECC) {
      quirc_flip(code);
      error = quirc_decode(code, data);
    }
    if (error != QUIRC_SUCCESS) {
      continue;
    }
    size_t bytes = (size_t)data->payload_len;
    size_t separator = *length > 0;
    if (bytes > 0 && readable(data) && *length + separator + bytes <= capacity) {
      if (separator) {
        text[(*length)++] = '\n';
      }
      memcpy(text + *length, data->payload, bytes);
      *length += bytes;
      found++;
    }
  }
  memset(image, 0, (size_t)target_width * target_height);
  if (data) {
    memset(data, 0, sizeof *data);
    memset(code, 0, sizeof *code);
  }
  free(data);
  free(code);
  return found;
}

const char *zx_qr_scan_gray(const unsigned char *pixels, unsigned width,
                            unsigned height, size_t stride, char *text, size_t capacity,
                            size_t *length) {
  if (length) {
    *length = 0;
  }
  if (!pixels || !text || !length || width == 0 || height == 0 ||
      width > ZX_QR_SIDE_LIMIT || height > ZX_QR_SIDE_LIMIT || stride < width) {
    return "request";
  }
  if (capacity > ZX_QR_TEXT_LIMIT) {
    capacity = ZX_QR_TEXT_LIMIT;
  }
  struct quirc *reader = quirc_new();
  if (!reader) {
    return "memory";
  }
  int found =
      read_codes(reader, pixels, width, height, stride, 1, text, capacity, length);
  int finders = zx_qr_finder_count(reader);
  if (found == 0 && finders >= 3 && (width + height) * 0.7072 + 1 <= ZX_QR_SIDE_LIMIT) {
    found =
        read_codes(reader, pixels, width, height, stride, 0, text, capacity, length);
  }
  if (found == 0 && finders >= 3 && width * 2 <= ZX_QR_SIDE_LIMIT &&
      height * 2 <= ZX_QR_SIDE_LIMIT) {
    found =
        read_codes(reader, pixels, width, height, stride, 2, text, capacity, length);
  }
  quirc_destroy(reader);
  return found < 0 ? "memory" : found == 0 ? "qr" : NULL;
}
