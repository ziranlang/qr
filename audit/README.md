# QR source review

Reviewed `51e714aa7367a40204b0ed125fcbfba988e8a018` on 2026-12-10. The encoder checks the request type and correction level, limits the UTF-8 input to 2,953 bytes before passing it to the C library, and allocates a row-major matrix of at most 31,329 modules. The two library buffers cover the maximum QR version. The Nayuki C files match the v1.8.0 upstream files byte-for-byte.

QR symbols expose their payload to anyone who can scan them. The encoder also keeps temporary copies in ordinary C memory. For pairing, callers control how long the code is displayed and the pairing protocol controls when it expires.

The existing Linux picker takes local user-selected files and checks the file type, file length, image dimensions, and decoded byte limit. Only one request can be active. Cancellation discards the result and teardown waits for the worker before freeing the picker. GdkPixbuf and ZBar provide the image and symbol decoders.

Local Linux and private Chromium runs matched all 177 fixtures byte-for-byte. ZBar decoded 170 matrices to the original bytes, including the legacy pairing payloads. Both Android ARM builds were packaged in an unsigned fixture. Strict C99 compilation, the existing picker entry check, `make check`, `npm run format:check`, and package staging succeeded.

[Project Nayuki QR Code generator](https://www.nayuki.io/page/qr-code-generator-library)

The manifest follow-up at `f8beae7294e8` verified the description edit.
All other manifest fields and reviewed source fingerprints matched.
