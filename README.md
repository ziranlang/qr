# QR and text file picker

The `qr` host service reads a regular file selected in the desktop GTK file
picker. It returns UTF-8 text or the contents of every QR symbol found in a
PNG or JPEG. It uses GdkPixbuf for pixel decoding and ZBar for QR recognition.
Build the Linux host with the GTK 3 and ZBar development packages.

Send `available` to probe for the picker, `open` to start, then `poll` or
`cancel` with the returned string ID. A completed request returns `done`
with `value`. It consumes the result when polled. Input is capped below 10 MiB,
image dimensions at 4096 pixels per side, and output at 65,535 UTF-8 bytes.
The selection is local to the desktop capability. Android and web report
`unavailable` for this desktop picker.
