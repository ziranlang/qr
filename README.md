# QR and text file picker

The `qr` host service reads a regular file selected in the desktop file
picker. It returns UTF-8 text or the contents of every QR symbol found in a
PNG or JPEG. On Linux, GTK 3 supplies the picker and GdkPixbuf loads the image pixels.
The same portable scanner reads files and live frames.
Build the Linux host with the GTK 3 development package.
On Windows the native file dialog runs on a worker thread. Windows Imaging
Component decodes bounded PNG and JPEG frames for the existing scanner.
The provider shares the Linux request and reply helpers. No new third-party
code is required. Run `sh test-windows.sh` with MinGW, ImageMagick, Wine and Xvfb.

Send `available` to probe for the picker, `open` to start, then `poll` or
`cancel` with the returned string ID. A completed request returns `done`
with `value`. It consumes the result when polled. Input is capped below 10 MiB,
image dimensions at 4096 pixels per side, and output at 65,535 UTF-8 bytes.
The selection is local to the desktop capability. Android and web report
`unavailable` for this desktop picker.

`decode` reads a path the caller names, without a dialog, for command-line
tools. Send `{"op":"decode","path":PATH,"max":BYTES}` with a limit from 1 byte
to just under 10 MiB, or call `decodeFile(path, maxBytes)` from
`ziran/qr/qr`. Only a non-empty regular file at most that size is read, and
the reply is the same `done` with `value` or `error` with `reason` (`read`,
`size`, `format`, `qr` or `request`) as the picker gives.

## Decoding live images

`decodeImage(image)` from `ziran/qr/frame` reads the QR codes in a live image
handle `{ __ziranImage: id }` from any image provider, such as a camera
frame's luma from `ziran/camera`. The handle's bytes start with the
little-endian 32-bit width and height, followed by one byte per pixel for
`image/x-ziran-gray` or four for `image/x-ziran-rgba`, row after row. Sides
are limited to 4096 pixels. A result is `{ ok: true, text }` or
`{ ok: false, error }` with `request` (not a live image), `unavailable` (the
provider no longer holds it), `format`, `memory` or `qr` (no readable
symbol). Several symbols are joined with newlines, as `decode` does, and
symbols beyond the 65,535-byte text limit are left out.

On Linux the same call also decodes PNG and JPEG image handles from the
graphics and image-folder providers. Encoded input is capped below 10 MiB
and uses the same bounded decoder as `decodeFile`. Reading a frame does not
release its image handle; the caller retains ownership.

C code can call `zx_qr_scan_gray(pixels, width, height, stride, text,
capacity, &length)` from `scan.h` directly on an 8-bit gray or luma buffer
whose rows start `stride` bytes apart. It returns `NULL` when at least one
symbol was read, or `request`, `memory` or `qr`, and writes no terminator.
Symbols are accepted when their bytes are UTF-8 with ECI 26 or no ECI. Other
character sets and Kanji mode are accepted only as plain ASCII.

Frames are read with the ISC-licensed
[quirc](https://github.com/dlbeer/quirc/tree/92ebeb5430247769c13c7836e6855fd75b75c850)
at commit `92ebeb5430247769c13c7836e6855fd75b75c850`, built through
`decoder.c` with 16-bit region labels so that large and dense symbols resolve.
When a frame shows three finder patterns but no symbol, the reader tries
again on the frame turned by 45 degrees and then at twice the size, which
gives tilted and small symbols new corners to group. Such a frame costs up to
three passes, so callers that read a live camera should decode one frame at a
time at a few frames per second. The vendored
`identify.c` differs from upstream in three places: `perspective_map` returns
(-1, -1) for coordinates that are not finite or do not fit an `int`,
`measure_grid_size` rejects grids whose estimated version is outside 1 to 40,
which `fitness_all` otherwise reads past the version table with, and
`find_alignment_pattern` computes its size estimate in floating point, which
overflowed `int` for degenerate grids.

## Package contents

The published entries carry the encoder and scanner as ZX images with
TypeScript declarations. The service bundle supplies platform file and image
access and the licenses. A program that only imports `ziran/qr/encode` needs
no QR host service. The frame entry requests raw pixels from the host when it
receives a live image handle.

## Encoding

`ziran/qr/encode` exposes `encode(text, ecc?)`. The requested error correction
is `L`, `M`, `Q` or `H` and defaults to `M`. A successful result contains the
side length and a flat row-major array of zeros and ones. Add four white
modules on each side when rendering the symbol.

The C encoder uses QR byte mode and marks non-ASCII input as UTF-8
with ECI 26. The maximum input depends on the correction level. Values over
capacity return `{ ok: false, error: "size" }`.

The encoder includes the unmodified MIT-licensed C implementation from
[Project Nayuki QR Code generator v1.8.0](https://github.com/nayuki/QR-Code-generator/tree/720f62bddb7226106071d4728c292cb1df519ceb/c).
