import type { ImageHandle } from "ziran";
import type { Decoded } from "./qr";

export function qr_request(message: string): string | undefined;

export function qr_decode_file(path: string, maxBytes: number): Decoded;

export function qr_decode_image(image: ImageHandle | number): Decoded;
