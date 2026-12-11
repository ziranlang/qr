import "./decoder.c";
import "./scan.c";
import "./frame.c";
import { qr_request, qr_decode_file } from "./client.c";

/** Send the provider's documented wire request to its C implementation. */
export const request = qr_request as (message: string) => string | undefined;

export type Decoded = { ok: true; text: string } | { ok: false; error: string };

/** Read a regular file of at most maxBytes: QR codes from a PNG or JPEG image,
    or the file itself as UTF-8 text. No dialog opens. */
export function decodeFile(path: string, maxBytes: number): Decoded {
  return qr_decode_file(path, maxBytes) as Decoded;
}
