import "./decoder.c";
import "./scan.c";
import "./frame.c";
import { qr_decode_image } from "./client.c";
import type { Decoded } from "./qr";

export const decodeImage = qr_decode_image as (image: {
  __ziranImage: number;
}) => Decoded;
