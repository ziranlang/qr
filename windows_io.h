#ifndef ZIRAN_QR_WINDOWS_IO_H
#define ZIRAN_QR_WINDOWS_IO_H
#define COBJMACROS
#include "scan.h"
#include <windows.h>
#include <commdlg.h>
#include <wincodec.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define FILE_LIMIT (10u * 1024u * 1024u)

typedef struct {
  const char *error;
  unsigned char *bytes;
  size_t length;
  UINT width, height;
} Output;

static void clear_output(Output *out) {
  if (out->bytes) {
    SecureZeroMemory(out->bytes, out->length);
    free(out->bytes);
  }
  memset(out, 0, sizeof(*out));
}

static const GUID *image_type(const unsigned char *bytes, size_t n) {
  if (n >= 8 && !memcmp(bytes, "\x89PNG\r\n\x1a\n", 8)) {
    return &GUID_ContainerFormatPng;
  }
  if (n > 3 && bytes[0] == 255 && bytes[1] == 216) {
    return &GUID_ContainerFormatJpeg;
  }
  return NULL;
}

/* Only standard PNG/JPEG decoders. Bound the source dimensions before
   allocating or converting pixels. The caller retains the encoded buffer. */
static void decode_pixels(Output *out, const unsigned char *bytes, size_t n,
                          const GUID *format) {
  out->error = "format";
  if (!format || !n || n >= FILE_LIMIT) {
    return;
  }
  HRESULT init = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
  if (FAILED(init) && init != RPC_E_CHANGED_MODE) {
    return;
  }
  IWICImagingFactory *factory = NULL;
  IWICStream *stream = NULL;
  IWICBitmapDecoder *decoder = NULL;
  IWICBitmapFrameDecode *frame = NULL;
  IWICFormatConverter *converter = NULL;
  UINT w = 0, h = 0;
  if (FAILED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                              &IID_IWICImagingFactory, (void **)&factory)) ||
      FAILED(IWICImagingFactory_CreateStream(factory, &stream)) ||
      FAILED(IWICStream_InitializeFromMemory(stream, (BYTE *)bytes, (DWORD)n)) ||
      FAILED(IWICImagingFactory_CreateDecoder(factory, format, NULL, &decoder)) ||
      FAILED(IWICBitmapDecoder_Initialize(decoder, (IStream *)stream,
                                          WICDecodeMetadataCacheOnDemand)) ||
      FAILED(IWICBitmapDecoder_GetFrame(decoder, 0, &frame)) ||
      FAILED(IWICBitmapFrameDecode_GetSize(frame, &w, &h)) || !w || !h ||
      w > ZX_QR_SIDE_LIMIT || h > ZX_QR_SIDE_LIMIT ||
      FAILED(IWICImagingFactory_CreateFormatConverter(factory, &converter)) ||
      FAILED(IWICFormatConverter_Initialize(
          converter, (IWICBitmapSource *)frame, &GUID_WICPixelFormat32bppRGBA,
          WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom))) {
    goto done;
  }
  out->length = w * h * 4;
  out->bytes = malloc(out->length);
  if (out->bytes && SUCCEEDED(IWICFormatConverter_CopyPixels(
                        converter, NULL, w * 4, (UINT)out->length, out->bytes))) {
    out->width = w;
    out->height = h;
    out->error = NULL;
  }
done:
  if (converter) {
    IWICFormatConverter_Release(converter);
  }
  if (frame) {
    IWICBitmapFrameDecode_Release(frame);
  }
  if (decoder) {
    IWICBitmapDecoder_Release(decoder);
  }
  if (stream) {
    IWICStream_Release(stream);
  }
  if (factory) {
    IWICImagingFactory_Release(factory);
  }
  if (SUCCEEDED(init)) {
    CoUninitialize();
  }
}

static void read_file(Output *out, const WCHAR *path, DWORD limit) {
  out->error = "read";
  HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                            FILE_FLAG_OPEN_REPARSE_POINT, NULL);
  if (file == INVALID_HANDLE_VALUE) {
    return;
  }
  BY_HANDLE_FILE_INFORMATION info;
  if (GetFileType(file) != FILE_TYPE_DISK || !GetFileInformationByHandle(file, &info) ||
      (info.dwFileAttributes &
       (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) {
    CloseHandle(file);
    return;
  }
  DWORD n = info.nFileSizeLow;
  if (info.nFileSizeHigh || n > limit || n >= FILE_LIMIT || !n) {
    CloseHandle(file);
    out->error = n || info.nFileSizeHigh ? "size" : "read";
    return;
  }
  unsigned char *bytes = malloc(n);
  DWORD got = 0;
  int ok = bytes && ReadFile(file, bytes, n, &got, NULL) && got == n;
  CloseHandle(file);
  if (ok) {
    const GUID *type = image_type(bytes, n);
    if (type) {
      decode_pixels(out, bytes, n, type);
    } else if (n > ZX_QR_TEXT_LIMIT) {
      out->error = "size";
    } else if (memchr(bytes, 0, n) ||
               !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (char *)bytes, n,
                                    NULL, 0)) {
      out->error = "format";
    } else {
      out->bytes = bytes;
      out->length = n;
      out->error = NULL;
      return;
    }
  }
  if (bytes) {
    SecureZeroMemory(bytes, n);
    free(bytes);
  }
}

typedef struct {
  HANDLE thread;
  PVOID volatile dialog;
  volatile LONG cancelled;
  unsigned next, id;
  Output output;
} Picker;

static UINT_PTR CALLBACK dialog_hook(HWND child, UINT message, WPARAM w, LPARAM l) {
  (void)w;
  if (message == WM_INITDIALOG) {
    Picker *p = (Picker *)((OPENFILENAMEW *)l)->lCustData;
    HWND window = GetParent(child);
    InterlockedExchangePointer(&p->dialog, window);
    if (InterlockedCompareExchange(&p->cancelled, 0, 0)) {
      PostMessageW(window, WM_CLOSE, 0, 0);
    }
  }
  return 0;
}

static DWORD WINAPI choose_file(void *data) {
  Picker *p = data;
  WCHAR path[32768] = {0};
  OPENFILENAMEW request = {0};
  request.lStructSize = sizeof(request);
  request.lpstrTitle = L"Import text or a QR image";
  request.lpstrFilter =
      L"Text, JSON and QR images\0*.txt;*.json;*.png;*.jpg;*.jpeg\0All files\0*.*\0";
  request.lpstrFile = path;
  request.nMaxFile = ARRAYSIZE(path);
  request.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR |
                  OFN_DONTADDTORECENT | OFN_EXPLORER | OFN_ENABLEHOOK |
                  OFN_HIDEREADONLY;
  request.lpfnHook = dialog_hook;
  request.lCustData = (LPARAM)p;
  HRESULT init = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
  BOOL chosen = GetOpenFileNameW(&request);
  DWORD error = chosen ? 0 : CommDlgExtendedError();
  InterlockedExchangePointer(&p->dialog, NULL);
  if (!chosen && !error) {
    InterlockedExchange(&p->cancelled, 1);
  } else if (!chosen) {
    p->output.error = "read";
  } else if (!InterlockedCompareExchange(&p->cancelled, 0, 0)) {
    read_file(&p->output, path, FILE_LIMIT - 1);
  }
  SecureZeroMemory(path, sizeof(path));
  if (SUCCEEDED(init)) {
    CoUninitialize();
  }
  return 0;
}

static void cancel_picker(Picker *p) {
  InterlockedExchange(&p->cancelled, 1);
  HWND dialog = InterlockedCompareExchangePointer(&p->dialog, NULL, NULL);
  if (dialog && GetWindowThreadProcessId(dialog, NULL) == GetThreadId(p->thread)) {
    PostMessageW(dialog, WM_CLOSE, 0, 0);
  }
  p->id = 0;
}
#endif
