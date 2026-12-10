import { parseJson, service } from "ziran";

/** Send the provider's documented wire request to its C implementation. */
export const request: (message: string) => string | undefined = service("qr");

export type Decoded = { ok: true; text: string } | { ok: false; error: string };

/** Read a regular file of at most maxBytes: QR codes from a PNG or JPEG image,
    or the file itself as UTF-8 text. No dialog opens. */
export function decodeFile(path: string, maxBytes: number): Decoded {
  const reply = request(JSON.stringify({ op: "decode", path, max: maxBytes }));
  const parsed = reply === undefined ? undefined : parseJson(reply);
  if (parsed !== undefined && parsed.ok) {
    const value = parsed.value as Record<string, unknown>;
    if (value !== null && typeof value === "object") {
      if (value.state === "done" && typeof value.value === "string") {
        return { ok: true, text: value.value };
      }
      return {
        ok: false,
        error: typeof value.reason === "string" ? value.reason : "unavailable"
      };
    }
  }
  return { ok: false, error: "unavailable" };
}
