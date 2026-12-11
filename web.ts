type ImageHost = {
  rgbaImage?: (id: number) => HTMLCanvasElement | undefined;
};

export function prepare() {
  return {
    callValue(request: unknown, host: ImageHost) {
      if (typeof request === "string") {
        return '{"state":"unavailable"}';
      }
      if (typeof request !== "number") {
        return undefined;
      }
      const canvas = host.rgbaImage?.(request);
      if (!canvas) {
        return undefined;
      }
      const { width, height } = canvas;
      if (width < 1 || height < 1 || width > 4096 || height > 4096) {
        return "format";
      }
      const pixels = canvas.getContext("2d")?.getImageData(0, 0, width, height).data;
      if (!pixels) {
        return "unavailable";
      }
      const chunks = [
        String.fromCharCode(
          width & 255,
          width >> 8,
          0,
          0,
          height & 255,
          height >> 8,
          0,
          0
        )
      ];
      for (let i = 0; i < pixels.length; i += 8192) {
        chunks.push(String.fromCharCode(...pixels.subarray(i, i + 8192)));
      }
      return { bytes: chunks.join(""), mime: "image/x-ziran-rgba" };
    },
    dispose() {}
  };
}
