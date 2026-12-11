#include "result.h"

#include <math.h>

zx_value qr_scan_frame(zx_value bytes, zx_value mime);

static zx_value field(zx_value object, const char *key) {
  if (zxv_equal(object, zxv_null()) || zxv_is_array(object) ||
      !zxv_equal(zxv_typeof(object), zxv_string("object"))) {
    return zxv_undefined();
  }
  return zxv_get(object, zxv_string(key));
}

zx_value qr_decode_image(zx_value image) {
  zx_value handle = zxv_is_number(image) ? image : field(image, "__ziranImage");
  if (!zxv_is_number(handle)) {
    return qr_failure("request");
  }
  double id = zxv_as_number(handle);
  if (!(id >= 1 && id <= 2147483647 && floor(id) == id)) {
    return qr_failure("request");
  }
  zx_value frame = zxv_call1(zxv_value_service("qr"), handle);
  if (zxv_is_string(frame)) {
    return qr_failure(zxv_equal(frame, zxv_string("format")) ? "format"
                                                             : "unavailable");
  }
  if (zxv_equal(frame, zxv_undefined())) {
    return qr_failure("request");
  }
  return qr_scan_frame(field(frame, "bytes"), field(frame, "mime"));
}

zx_value qr_request(zx_value message) {
  if (!zxv_is_string(message)) {
    return zxv_undefined();
  }
  zx_value reply = zxv_call1(zxv_value_service("qr"), message);
  if (zxv_is_string(reply) || zxv_equal(reply, zxv_undefined())) {
    return reply;
  }
  zx_value result = qr_scan_frame(field(reply, "bytes"), field(reply, "mime"));
  zx_value response = zxv_object();
  if (zxv_truth(field(result, "ok"))) {
    zxv_set(response, zxv_string("state"), zxv_string("done"));
    zxv_set(response, zxv_string("value"), field(result, "text"));
  } else {
    zxv_set(response, zxv_string("state"), zxv_string("error"));
    zxv_set(response, zxv_string("reason"), field(result, "error"));
  }
  return zxv_json_stringify(response);
}

zx_value qr_decode_file(zx_value path, zx_value max_bytes) {
  zx_value query = zxv_object();
  zxv_set(query, zxv_string("op"), zxv_string("decode"));
  zxv_set(query, zxv_string("path"), path);
  zxv_set(query, zxv_string("max"), max_bytes);
  zx_value reply = qr_request(zxv_json_stringify(query));
  if (zxv_is_string(reply)) {
    zx_value parsed = zxv_json_parse_safe(reply);
    if (zxv_truth(field(parsed, "ok"))) {
      zx_value value = field(parsed, "value");
      zx_value text = field(value, "value");
      if (zxv_equal(field(value, "state"), zxv_string("done")) && zxv_is_string(text)) {
        zx_value result = zxv_object();
        zxv_set(result, zxv_string("ok"), zxv_boolean(1));
        zxv_set(result, zxv_string("text"), text);
        return result;
      }
      zx_value reason = field(value, "reason");
      if (zxv_is_string(reason)) {
        zx_value result = zxv_object();
        zxv_set(result, zxv_string("ok"), zxv_boolean(0));
        zxv_set(result, zxv_string("error"), reason);
        return result;
      }
    }
  }
  return qr_failure("unavailable");
}
