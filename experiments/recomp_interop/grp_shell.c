// Shell special folders (records diffed against Wine): the two query
// functions, creation, virtual and unknown identifiers, and agreement with
// the file functions. Original code.
//
// Wine may link a profile's document folders to real host folders, so this
// group creates and removes things only below the common application data
// and administrative tools folders.
#include "../recomp_fixtures/rt.h"

#define IMPORT __declspec(dllimport)
IMPORT int WINAPI_ SHGetSpecialFolderPathA(void*, char*, int, int);
IMPORT int32_t WINAPI_ SHGetFolderPathA(void*, int, void*, DWORD_, char*);
IMPORT uint32_t WINAPI_ GetWindowsDirectoryA(char*, uint32_t);
IMPORT DWORD_ WINAPI_ GetFileAttributesA(const char*);
IMPORT int WINAPI_ CreateDirectoryA(const char*, void*);
IMPORT int WINAPI_ RemoveDirectoryA(const char*);
IMPORT void* WINAPI_ CreateFileA(const char*, DWORD_, DWORD_, void*, DWORD_,
                                 DWORD_, void*);
IMPORT int WINAPI_ CloseHandle(void*);
IMPORT int WINAPI_ DeleteFileA(const char*);
IMPORT uint32_t WINAPI_ GetPrivateProfileIntA(const char*, const char*, int,
                                              const char*);
IMPORT uint32_t WINAPI_ GetPrivateProfileSectionNamesA(char*, uint32_t,
                                                       const char*);
IMPORT DWORD_ WINAPI_ GetLastError(void);
IMPORT void WINAPI_ SetLastError(DWORD_);

enum {
  kAdminTools = 0x30, kCommonAppData = 0x23, kProgramFiles = 0x26,
  kWindows = 0x24, kCreate = 0x8000, kDontVerify = 0x4000, kMaxPath = 260,
};

static uint32_t length(const char* s) {
  uint32_t n = 0;
  while (s[n]) n++;
  return n;
}
static void append(char* to, const char* s) {
  char* p = to + length(to);
  while ((*p++ = *s++) != 0) {}
}
static int same_text(const char* a, const char* b) {
  for (; *a || *b; a++, b++)
    if ((*a | 32) != (*b | 32)) return 0;
  return 1;
}
// Fills a result buffer with 'x', so writes can be seen.
static void poison(char* out) {
  for (int i = 0; i < kMaxPath; i++) out[i] = 'x';
  out[kMaxPath - 1] = 0;
}
// A path as the shell returns it: "C:\...", no trailing backslash.
static int well_formed(const char* p) {
  const uint32_t n = length(p);
  return n > 3 && n < kMaxPath && (p[0] | 32) == 'c' && p[1] == ':' &&
         p[2] == '\\' && p[n - 1] != '\\';
}
static int is_dir(const char* p) {
  const DWORD_ a = GetFileAttributesA(p);
  return a != 0xFFFFFFFF && (a & 0x10) != 0;
}

static void queries(void) {
  char a[kMaxPath], b[kMaxPath];
  static const int ids[3] = {kCommonAppData, kProgramFiles, kWindows};
  static const char* const names[3] = {"shell_common_appdata",
                                       "shell_program_files", "shell_windows"};
  for (int i = 0; i < 3; i++) {
    poison(a);
    poison(b);
    const int ok = SHGetSpecialFolderPathA(0, a, ids[i], 0);
    const int32_t hr = SHGetFolderPathA(0, ids[i], 0, 0, b);
    emit(names[i], 0,
         ok == 1 && hr == 0 && well_formed(a) && same_text(a, b) && is_dir(a) &&
             a[length(a) + 1] == 'x',
         1);
  }
  GetWindowsDirectoryA(b, sizeof b);
  SHGetSpecialFolderPathA(0, a, kWindows, 0);
  emit("shell_windows_dir_agrees", 0, same_text(a, b), 1);
  emit("shell_windows_dir_short", 0, GetWindowsDirectoryA(b, 2),
       8);
}

// Identifiers with no file system path: results and what the buffer holds.
static void refusals(void) {
  static const int ids[5] = {0x11, 0x12, 0x0A, 0x7F, 0xEE};
  static const char* const names[5] = {"shell_drives", "shell_network",
                                       "shell_recycle", "shell_unknown_7f",
                                       "shell_unknown_ee"};
  char out[kMaxPath];
  for (int i = 0; i < 5; i++) {
    poison(out);
    const int ok = SHGetSpecialFolderPathA(0, out, ids[i], 1);
    emit(names[i], 0, (uint32_t)ok << 8 | (uint8_t)out[0], 4);
    poison(out);
    emit(names[i], 1, (uint32_t)SHGetFolderPathA(0, ids[i], 0, 0, out), 8);
    emit(names[i], 2, (uint8_t)out[0], 2);
  }
}

// A folder that is missing is reported, and created only when asked.
static void creation(void) {
  char path[kMaxPath], out[kMaxPath];
  SHGetSpecialFolderPathA(0, path, kAdminTools, 1);
  emit("shell_admin_removed", 0, RemoveDirectoryA(path) != 0, 1);
  poison(out);
  emit("shell_missing_special", 0,
       SHGetSpecialFolderPathA(0, out, kAdminTools, 0), 8);
  emit("shell_missing_special", 1, (uint8_t)out[0], 2);
  poison(out);
  emit("shell_missing_folder", 0,
       (uint32_t)SHGetFolderPathA(0, kAdminTools, 0, 0, out), 8);
  poison(out);
  emit("shell_dont_verify", 0,
       (uint32_t)SHGetFolderPathA(0, kAdminTools | kDontVerify, 0, 0, out), 8);
  emit("shell_dont_verify", 1, same_text(out, path) && !is_dir(path), 1);
  emit("shell_create_flag", 0,
       (uint32_t)SHGetFolderPathA(0, kAdminTools | kCreate, 0, 0, out), 8);
  emit("shell_create_flag", 1, is_dir(path), 1);
  RemoveDirectoryA(path);
  emit("shell_create_special", 0,
       SHGetSpecialFolderPathA(0, out, kAdminTools, 1) == 1 && is_dir(path), 1);
}

// The section names of a profile file, NULs shown as '|'.
static void show_names(const char* name, uint32_t size, const char* file) {
  char out[64], text[65];
  for (int i = 0; i < 64; i++) out[i] = 'x';
  const uint32_t n = GetPrivateProfileSectionNamesA(out, size, file);
  // Bytes after the list's terminator are unspecified.
  uint32_t used = size < n + 1 ? size : n + 1;
  for (uint32_t i = 0; i < used; i++) text[i] = out[i] ? out[i] : '|';
  text[used] = 0;
  emit(name, size, n, 8);
  emit_str(name, size, used ? text : "-");
}

static void section_names(const char* file) {
  static const uint32_t sizes[6] = {64, 20, 10, 8, 2, 1};
  for (int i = 0; i < 6; i++) show_names("shell_ini_names", sizes[i], file);
  show_names("shell_ini_missing", 64, "C:\\CmrNoSuchFile.ini");
}

// What the game does with the folder: two directory levels and a file.
static void files(void) {
  char dir[kMaxPath], sub[kMaxPath], file[kMaxPath];
  SHGetSpecialFolderPathA(0, dir, kCommonAppData, 1);
  append(dir, "\\CmrShellTest");
  sub[0] = file[0] = 0;
  append(sub, dir);
  append(sub, "\\Config");
  append(file, sub);
  append(file, "\\a.ini");
  emit("shell_mkdir", 0,
       !is_dir(dir) && CreateDirectoryA(dir, 0) && CreateDirectoryA(sub, 0), 1);
  SetLastError(0);
  emit("shell_mkdir_again", 0, CreateDirectoryA(sub, 0), 1);
  emit("shell_mkdir_again_error", 0, GetLastError(), 8);
  void* f = CreateFileA(file, 0x40000000u, 0, 0, 1 /* CREATE_NEW */, 0x80, 0);
  emit("shell_file", 0, f != (void*)-1, 1);
  static const char ini[] =
      "; note\r\n[First]\r\nk=1\r\n [ second ] \r\nk=2\r\n[]\r\n[Third]\r\n";
  DWORD_ written = 0;
  WriteFile(f, ini, sizeof ini - 1, &written, 0);
  CloseHandle(f);
  section_names(file);
  emit("shell_ini_padded_section", 0,
       GetPrivateProfileIntA("second", "k", 9, file), 8);
  emit("shell_clean", 0,
       DeleteFileA(file) && RemoveDirectoryA(sub) && RemoveDirectoryA(dir), 1);
}

void run_shell(void) {
  queries();
  refusals();
  creation();
  files();
}
