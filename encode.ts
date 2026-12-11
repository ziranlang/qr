import "./vendor/qrcodegen.c";
import { qr_encode } from "./encode.c";

export type ErrorCorrection = "L" | "M" | "Q" | "H";
export type Encoded = { ok: true; size: number; modules: number[] };
export type Failure = { ok: false; error: string };

export const encode = qr_encode as (
  text: string,
  ecc?: ErrorCorrection
) => Encoded | Failure;
