#ifndef ZIRAN_QR_IMAGE_HOST_H
#define ZIRAN_QR_IMAGE_HOST_H

#include "zx/runtime.h"

/* A byte string carries each byte in one UTF-16 unit, including zero. */
ZxValue zx_qr_host_frame(ZxRuntime *r, ZxValue bytes, const char *mime);
ZxValue zx_qr_host_image(ZxRuntime *r, ZxValue handle);
/* Decode borrowed encoded provider bytes synchronously; never retain them. */
typedef ZxValue (*ZxQrImageDecoder)(ZxRuntime *, const unsigned char *, size_t,
                                    const char *);
ZxValue zx_qr_host_image_with_decoder(ZxRuntime *r, ZxValue handle,
                                      ZxQrImageDecoder decoder);

#endif
