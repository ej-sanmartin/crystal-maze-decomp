// Fixture group "shellexec" (native-only, not diffed against Wine, which
// would really start programs): ShellExecuteExA opens only documents the
// host allows (C:\App\docs) and refuses web addresses, programs and paths
// that leave the folder. tools/recomp/failcases.py creates docs\page.htm.
// Original code.
#include "../recomp_fixtures/rt.h"

#define IMPORT __declspec(dllimport)
IMPORT DWORD_ WINAPI_ GetLastError(void);

typedef struct {
  DWORD_ size, mask;
  void* hwnd;
  const char *verb, *file, *params, *dir;
  int show;
  uint32_t instance;
  void *id_list, *class_name, *class_key;
  DWORD_ hotkey;
  void *icon, *process;
} ShellInfo;

IMPORT int WINAPI_ ShellExecuteExA(ShellInfo*);

static void execute(uint32_t i, const char* file, const char* params) {
  ShellInfo s = {0};
  s.size = sizeof s;
  s.mask = 0x40;  // SEE_MASK_NOCLOSEPROCESS
  s.file = file;
  s.params = params;
  s.show = 1;
  s.process = &s;
  const int ok = ShellExecuteExA(&s);
  emit("exec_ok", i, ok, 1);
  emit("exec_instance_ok", i, s.instance > 32, 1);
  emit("exec_no_process", i, s.process == 0, 1);
  if (!ok) emit("exec_error", i, GetLastError(), 8);
}

void run_shell_exec(void) {
  execute(0, "iexplore.exe", "C:\\App\\docs/page.htm");
  execute(1, "iexplore.exe", "http://example.invalid/scores?id=1");
  execute(2, "C:\\App\\docs\\page.htm", "");
  execute(3, "notepad.exe", "C:\\App\\docs\\page.htm");
  execute(4, "iexplore.exe", "C:\\App\\docs\\..\\docs\\page.htm");
  execute(5, "iexplore.exe", "C:\\App\\docs\\missing.htm");
  execute(6, "iexplore.exe", "C:\\App\\page.htm");
  execute(7, "iexplore.exe", "file:///C:\\App\\docs/page.htm");
}
