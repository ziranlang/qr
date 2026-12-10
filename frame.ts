import { native } from "ziran";
import type { Decoded } from "./qr";

export const decodeImage: (image: { __ziranImage: number }) => Decoded =
  native("qr.decodeImage");
