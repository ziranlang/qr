#include "windows_io.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
  Output out = {0};
  read_file(&out, L"valid.txt", 16);
  assert(!out.error && out.length == 5 && !memcmp(out.bytes, "hello", 5));
  clear_output(&out);
  read_file(&out, L"valid.txt", 4);
  assert(!strcmp(out.error, "size"));
  read_file(&out, L"invalid.txt", 16);
  assert(!strcmp(out.error, "format"));
  read_file(&out, L"missing.txt", 16);
  assert(!strcmp(out.error, "read"));
  const WCHAR *images[] = {L"test.png", L"test.jpg"};
  for (int i = 0; i < 2; i++) {
    read_file(&out, images[i], FILE_LIMIT - 1);
    assert(!out.error && out.width == 16 && out.height == 12 &&
           out.length == 16 * 12 * 4 && out.bytes[0] > 240 && out.bytes[1] < 10 &&
           out.bytes[3] == 255);
    clear_output(&out);
  }
  Picker p = {0};
  p.thread = CreateThread(NULL, 0, choose_file, &p, 0, NULL);
  assert(p.thread);
  for (int i = 0; i < 500 && !InterlockedCompareExchangePointer(&p.dialog, NULL, NULL);
       i++) {
    Sleep(10);
  }
  assert(p.dialog);
  cancel_picker(&p);
  assert(WaitForSingleObject(p.thread, 5000) == WAIT_OBJECT_0 && !p.dialog &&
         !p.output.bytes);
  CloseHandle(p.thread);
  puts("Windows QR picker passed");
  return 0;
}
