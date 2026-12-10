#define QUIRC_MAX_REGIONS 65534

#include "vendor/quirc/decode.c"
#include "vendor/quirc/identify.c"
#include "vendor/quirc/quirc.c"
#include "vendor/quirc/version_db.c"

int zx_qr_finder_count(const struct quirc *reader) {
  return reader->num_capstones;
}
