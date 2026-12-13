/// <reference path="./qrcodegen-sources.d.ts" />
import type { Encoded, ErrorCorrection, Failure } from "./encode";

export function qr_encode(text: string, level?: ErrorCorrection): Encoded | Failure;
