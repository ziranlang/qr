#include "scan.h"
#include "zx/heap.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static ZxValue failure(ZxRuntime *r, const char *reason) {
  ZxValue names[] = {zx_utf8(r, "ok"), zx_utf8(r, "error")};
  ZxValue values[] = {zx_boolean(0), zx_utf8(r, reason)};
  return zx_object(r, names, values, 2);
}

static unsigned little_endian(const unsigned char *bytes) {
  return bytes[0] | bytes[1] << 8 | bytes[2] << 16 | (unsigned)bytes[3] << 24;
}

static int image_handle(ZxRuntime *r, ZxValue image) {
  ZxValue handle =
      image.type == ZX_OBJECT ? zx_get(r, image, zx_utf8(r, "__ziranImage")) : image;
  return handle.type == ZX_NUMBER && handle.number >= 1 &&
                 handle.number <= 2147483647 && floor(handle.number) == handle.number
             ? (int)handle.number
             : 0;
}

static const char *scan_image(const unsigned char *bytes, size_t length,
                              const char *mime, char *text, size_t *written) {
  int rgba = !strcmp(mime, "image/x-ziran-rgba");
  if (strcmp(mime, "image/x-ziran-gray") && !rgba) {
    return "format";
  }
  if (length < 8) {
    return "format";
  }
  unsigned width = little_endian(bytes), height = little_endian(bytes + 4);
  if (width == 0 || height == 0 || width > ZX_QR_SIDE_LIMIT ||
      height > ZX_QR_SIDE_LIMIT ||
      length - 8 != (size_t)width * height * (rgba ? 4u : 1u)) {
    return "format";
  }
  if (!rgba) {
    return zx_qr_scan_gray(bytes + 8, width, height, width, text, ZX_QR_TEXT_LIMIT,
                           written);
  }
  size_t area = (size_t)width * height;
  unsigned char *gray = malloc(area);
  if (!gray) {
    return "memory";
  }
  for (size_t i = 0; i < area; i++) {
    const unsigned char *pixel = bytes + 8 + i * 4;
    gray[i] = (unsigned char)((pixel[0] * 77 + pixel[1] * 150 + pixel[2] * 29) >> 8);
  }
  const char *problem =
      zx_qr_scan_gray(gray, width, height, width, text, ZX_QR_TEXT_LIMIT, written);
  memset(gray, 0, area);
  free(gray);
  return problem;
}

static ZxValue decode_image(ZxRuntime *r, ZxValue self, const ZxValue *args,
                            size_t count) {
  (void)self;
  int id = count ? image_handle(r, args[0]) : 0;
  const ZxImageProvider *provider = id ? zx_image_provider_for(r, id) : NULL;
  if (!provider) {
    return failure(r, "request");
  }
  const unsigned char *bytes = NULL;
  const char *mime = NULL;
  size_t length = 0;
  int edge = 0;
  if (!provider->load(provider->host, id, &bytes, &length, &mime, &edge) || !bytes ||
      !mime) {
    return failure(r, "unavailable");
  }
  char *text = malloc(ZX_QR_TEXT_LIMIT);
  if (!text) {
    return failure(r, "memory");
  }
  size_t written = 0;
  const char *problem = scan_image(bytes, length, mime, text, &written);
  ZxValue result;
  if (problem) {
    result = failure(r, problem);
  } else {
    ZxValue names[] = {zx_utf8(r, "ok"), zx_utf8(r, "text")};
    ZxValue values[] = {zx_boolean(1), zx_utf8_bytes(r, text, written)};
    result = zx_object(r, names, values, 2);
  }
  memset(text, 0, written);
  free(text);
  return result;
}

void zx_qr_register_frames(ZxRuntime *r) {
  zx_register_native(r, "qr.decodeImage", decode_image);
}
