#include "image-host.h"
#include "scan.h"
#include "zx/heap.h"

#include <math.h>
#include <string.h>

ZxValue zx_qr_host_frame(ZxRuntime *r, ZxValue bytes, const char *mime) {
  ZxValue keys[] = {zx_utf8(r, "bytes"), zx_utf8(r, "mime")};
  ZxValue values[] = {bytes, zx_utf8(r, mime)};
  return zx_object(r, keys, values, 2);
}

ZxValue zx_qr_host_image_with_decoder(ZxRuntime *r, ZxValue handle,
                                      ZxQrImageDecoder decoder) {
  if (handle.type != ZX_NUMBER ||
      !(handle.number >= 1 && handle.number <= 2147483647) ||
      floor(handle.number) != handle.number) {
    return zx_void();
  }
  int id = (int)handle.number;
  const ZxImageProvider *provider = zx_image_provider_for(r, id);
  if (!provider) {
    return zx_void();
  }
  const unsigned char *bytes = NULL;
  const char *mime = NULL;
  size_t length = 0;
  int edge = 0;
  if (!provider->load(provider->host, id, &bytes, &length, &mime, &edge) || !bytes ||
      !mime) {
    return zx_utf8(r, "unavailable");
  }
  int rgba = !strcmp(mime, "image/x-ziran-rgba");
  if (!rgba && strcmp(mime, "image/x-ziran-gray")) {
    return decoder ? decoder(r, bytes, length, mime) : zx_utf8(r, "format");
  }
  size_t limit = 8 + (size_t)ZX_QR_SIDE_LIMIT * ZX_QR_SIDE_LIMIT * (rgba ? 4 : 1);
  if (length > limit) {
    return zx_utf8(r, "format");
  }
  ZxValue payload = zx_heap_value(r, ZX_STRING, length);
  for (size_t i = 0; i < length; i++) {
    payload.heap->text[i] = bytes[i];
  }
  return zx_qr_host_frame(r, payload, mime);
}

ZxValue zx_qr_host_image(ZxRuntime *r, ZxValue handle) {
  return zx_qr_host_image_with_decoder(r, handle, NULL);
}
