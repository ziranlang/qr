#include "image-host.h"
#include "services.h"

static ZxValue unavailable(ZxRuntime *runtime, void *host, ZxValue request) {
  (void)host;
  if (request.type == ZX_NUMBER) {
    return zx_qr_host_image(runtime, request);
  }
  return zx_utf8(runtime, "{\"state\":\"unavailable\"}");
}

void zx_qr_prepare(ZxRuntime *runtime, void *platform) {
  (void)platform;
  zx_register_value_service(runtime, "qr", unavailable, NULL, NULL);
}
