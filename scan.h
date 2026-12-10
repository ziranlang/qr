#ifndef ZIRAN_QR_SCAN_H
#define ZIRAN_QR_SCAN_H

#include <stddef.h>

enum { ZX_QR_SIDE_LIMIT = 4096, ZX_QR_TEXT_LIMIT = 65535 };

const char *zx_qr_scan_gray(const unsigned char *pixels, unsigned width,
                            unsigned height, size_t stride, char *text, size_t capacity,
                            size_t *length);

#endif
