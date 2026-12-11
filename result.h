#ifndef ZIRAN_QR_RESULT_H
#define ZIRAN_QR_RESULT_H

#include <ziran_value.h>

static zx_value qr_failure(const char *reason) {
  zx_value result = zxv_object();
  zxv_set(result, zxv_string("ok"), zxv_boolean(0));
  zxv_set(result, zxv_string("error"), zxv_string(reason));
  return result;
}

#endif
