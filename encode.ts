import { native } from "ziran";

export type ErrorCorrection = "L" | "M" | "Q" | "H";
export type Encoded = { ok: true; size: number; modules: number[] };
export type Failure = { ok: false; error: string };

export const encode: (text: string, ecc?: ErrorCorrection) => Encoded | Failure =
  native("qr.encode");
