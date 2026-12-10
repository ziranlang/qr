# QR source review

Reviewed `51e714aa7367a40204b0ed125fcbfba988e8a018` on 2026-12-10. The encoder checks the request type and correction level, limits the UTF-8 input to 2,953 bytes before passing it to the C library, and allocates a row-major matrix of at most 31,329 modules. The two library buffers cover the maximum QR version. The Nayuki C files match the v1.8.0 upstream files byte-for-byte.

QR symbols expose their payload to anyone who can scan them. The encoder also keeps temporary copies in ordinary C memory. For pairing, callers control how long the code is displayed and the pairing protocol controls when it expires.

The existing Linux picker takes local user-selected files and checks the file type, file length, image dimensions, and decoded byte limit. Only one request can be active. Cancellation discards the result and teardown waits for the worker before freeing the picker. GdkPixbuf and ZBar provide the image and symbol decoders.

Local Linux and private Chromium runs matched all 177 fixtures byte-for-byte. ZBar decoded 170 matrices to the original bytes, including the legacy pairing payloads. Both Android ARM builds were packaged in an unsigned fixture. Strict C99 compilation, the existing picker entry check, `make check`, `npm run format:check`, and package staging succeeded.

[Project Nayuki QR Code generator](https://www.nayuki.io/page/qr-code-generator-library)

The manifest follow-up at `f8beae7294e8` verified the description edit.
All other manifest fields and reviewed source fingerprints matched.

## Path decode follow-up

Follow-up at `24cf487`. Added the decode request and decodeFile. They read a
caller-named path through the picker's existing reader: O_NONBLOCK open, regular
non-empty files only, a caller limit from 1 byte to just under 10 MiB checked
before allocation and again when the file grows, GdkPixbuf with the 4096-pixel
side bound, ZBar QR symbols only, and 65,535 UTF-8 output bytes, with the
buffers cleared. Local checks under AddressSanitizer and
UndefinedBehaviorSanitizer on a private display decoded the exact otpauth link
from PNG and JPEG fixtures made with this module's encoder, accepted a limit
equal to the file size and refused one byte less, returned text files as text,
and returned qr for an image without a code, format for random bytes, read for
an empty file, a directory, a FIFO and a missing path, and request for limits of
0 and 10 MiB.

### QR-2 decode reads any path the caller names

Low severity. `linux.c`, `qr.ts`.

Unlike the picker, the decode request opens a path supplied by the calling
program, including symbolic links to any regular file the process can read.

Hosts pass only paths the user named, such as a command-line argument, never
paths from a guest or a document.

## Live image follow-up

Reviewed `a19d1ad087d7042a2f20e307f9ef1dd94323d5f6` on 2026-12-10. The
frame entry resolves a live image from the host, accepts only the raw gray and
RGBA formats, and checks dimensions and byte count before reading pixels.
Decoding is synchronous. The host must keep the image bytes valid until the
call returns. The scanner checks UTF-8, rejects embedded NULs, and bounds the
combined output to 65,535 bytes. Callers supply the storage for direct C
scan requests and keep it valid for the declared stride and height.

Compared the bundled quirc source to [the pinned upstream revision](https://github.com/dlbeer/quirc/tree/92ebeb5430247769c13c7836e6855fd75b75c850).
Five files and the license matched exactly. The three changes in `identify.c`
check projective coordinates before narrowing, estimate alignment area using
floating point, and reject a grid version estimate before indexing the table.
The host wrapper compiles with 16-bit region labels. This review covered the
adapter boundaries and those vendor changes.

The scanner now reads the decoded payload length after the decoder succeeds.
The previous order could read an uninitialized length because quirc can reject
the grid before filling its result. Local C checks under AddressSanitizer and
UndefinedBehaviorSanitizer passed for standard and mirrored QR symbols, UTF-8,
padded input, a small output buffer, blank images and an invalid stride. The
scanner linked with both Android ARM NDK compilers. These checks cover the
decoder and adapter contract. The Camera2 provider needs a separate review.

### QR-3 Live frame work can delay the UI

Low severity. The scanner can make up to three synchronous passes over a large
image. Rotation or upscale retries can increase work even when no symbol is
read. Camera callers should bound input size and schedule one decode at a time
at a controlled rate.

### QR-4 Host owns untrusted decoded content

Low severity. A readable QR payload is untrusted text. A frame can include
multiple symbols, and the return value joins them with line feeds. Pairing hosts
must validate the complete expected protocol and reject ambiguous input before
acting on it.
