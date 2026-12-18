// Registers the type library embedded in a DLL (or a .tlb) with COM.
//
// This is the standard installer step that `DllRegisterServer` would
// perform for a library that registers its type library. It reads the file
// and writes only registry keys; it never modifies the file.
//
// Usage: regtlb.exe <path-to-dll-or-tlb>
// Exit codes: 0 ok, 1 usage, 2 load failed, 3 register failed.
//
// Build (32-bit so the keys land in the 32-bit registry view):
//   zig cc -target x86-windows-gnu regtlb.c -o regtlb.exe \
//       -lole32 -loleaut32 -luuid

#define COBJMACROS
#include <windows.h>
#include <oleauto.h>
#include <stdlib.h>
#include <stdio.h>

// Converts a UTF-8 path to a newly allocated wide string; NULL on failure.
static wchar_t* ToWide(const char* s) {
  int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
  if (n <= 0) return NULL;
  wchar_t* w = (wchar_t*)malloc(n * sizeof(wchar_t));
  if (w && !MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n)) {
    free(w);
    return NULL;
  }
  return w;
}

// Entry point; see the usage comment at the top of the file.
int main(int argc, char** argv) {
  if (argc != 2) {
    fprintf(stderr, "usage: regtlb <dll-or-tlb>\n");
    return 1;
  }
  wchar_t* path = ToWide(argv[1]);
  if (!path) return 1;
  ITypeLib* lib = NULL;
  HRESULT hr = LoadTypeLibEx(path, REGKIND_NONE, &lib);
  if (FAILED(hr)) {
    fprintf(stderr, "LoadTypeLibEx failed: 0x%08lx\n", (unsigned long)hr);
    return 2;
  }
  hr = RegisterTypeLib(lib, path, NULL);
  ITypeLib_Release(lib);
  free(path);
  if (FAILED(hr)) {
    fprintf(stderr, "RegisterTypeLib failed: 0x%08lx\n", (unsigned long)hr);
    return 3;
  }
  printf("registered\n");
  return 0;
}
