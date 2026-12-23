// Fixture group: version.dll on files named by path (the fixture's own EXE, a
// DLL without resources and a missing file). Sizes are not recorded: they are
// the implementation's own. Every result is a record compared against
// Wine's. Original code.
#include "rt.h"

__declspec(dllimport) DWORD_ WINAPI_ GetModuleFileNameA(void*, char*, DWORD_);
__declspec(dllimport) DWORD_ WINAPI_ GetLastError(void);
__declspec(dllimport) void WINAPI_ SetLastError(DWORD_);
__declspec(dllimport) DWORD_ WINAPI_ GetFileVersionInfoSizeA(const char*,
                                                             DWORD_*);
__declspec(dllimport) int WINAPI_ GetFileVersionInfoA(const char*, DWORD_,
                                                      DWORD_, void*);
__declspec(dllimport) int WINAPI_ VerQueryValueA(const void*, const char*,
                                                 void**, unsigned*);

static uint8_t g_info[8192];

// Records whether `path` has version information, and the error if not.
static void probe(uint32_t id, const char* path) {
  DWORD_ unused = 99;
  SetLastError(0);
  const DWORD_ size = GetFileVersionInfoSizeA(path, &unused);
  emit("ver_probe", id, size != 0, 1);
  emit("ver_probe_handle", id, unused, 8);
  if (!size) emit("ver_probe_error", id, GetLastError(), 8);
}

static void query(void) {
  void* value = 0;
  unsigned len = 0;
  if (VerQueryValueA(g_info, "\\", &value, &len) && len >= 16) {
    const uint32_t* fixed = (const uint32_t*)value;
    emit("ver_fixed_sig", 0, fixed[0], 8);
    emit("ver_fixed_file_ms", 0, fixed[2], 8);
    emit("ver_fixed_file_ls", 0, fixed[3], 8);
  }
  if (VerQueryValueA(g_info, "\\VarFileInfo\\Translation", &value, &len))
    emit("ver_translation", len, *(const uint32_t*)value, 8);
  static const char* const keys[] = {
      "\\StringFileInfo\\040904E4\\FileVersion",
      "\\StringFileInfo\\040904e4\\productname",
      "\\StringFileInfo\\040904E4\\Missing"};
  for (unsigned i = 0; i < 3; ++i) {
    len = 0;
    const int ok = VerQueryValueA(g_info, keys[i], &value, &len);
    emit("ver_string_ok", i, ok != 0, 1);
    if (ok) {
      emit("ver_string_len", i, len, 8);
      emit_str("ver_string", i, (const char*)value);
    }
  }
}

void run_version(void) {
  char self[260];
  if (!GetModuleFileNameA(0, self, sizeof self)) return;
  // The directory part must use backslashes, as the loader reports it.
  unsigned slashes = 0;
  for (const char* p = self; *p; ++p) slashes += *p == '/';
  emit("ver_self_path_slashes", 0, slashes, 1);
  probe(0, self);
  probe(1, "regdll_a.dll");
  probe(2, "no_such_file.dll");
  emit("ver_load", 0, GetFileVersionInfoA(self, 0, sizeof g_info, g_info) != 0,
       1);
  query();
}
