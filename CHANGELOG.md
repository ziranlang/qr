# Changelog

## [Unreleased]

- Open text and QR images from the Windows file picker.

- Read and write service JSON with the raw `ziran/json` host codec instead of
  the runner's JavaScript `JSON`. Malformed requests fail as before; a reply
  value with no JSON form is now a named error rather than silently omitted.

- Pin `host 48b66f11`.

- Decode real PNG and JPEG provider image handles through the Linux frame
  service, sharing the bounded file decoder and retaining handle ownership.
