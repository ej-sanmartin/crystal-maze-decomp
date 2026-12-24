// Loader/interop fixture executable (Sprint 4 phase 2). Groups, chosen by
// command-line token; no token runs "imp", which is diffed against Wine:
//   imp          static imports between DLLs, DllMain order, an imported
//                data symbol, forwarded exports, GetProcAddress by name and
//                ordinal, missing optional DLLs/functions, a DllMain that
//                refuses to attach, imports that are never called.
//   com          COM activation, BSTR/VARIANT and type libraries (grp_com.c,
//                isrv.dll), diffed against Wine like "imp".
//   dd1          DirectDraw version 1 (grp_dd1.c), diffed against Wine.
//   integ        the whole stack as one program: DLL chain, com, then window,
//                DirectDraw 1, DirectInput, DirectSound, render thread
//                (grp_integ.c).
//   inp          legacy DirectInput (grp_inp.c).
//   focus        focus messages, child hit testing, render-target Blt
//                (grp_winfocus.c), diffed against Wine.
//   hostinput    where host clicks and keys arrive (native-only, TEST_INPUT).
//   acm          ADPCM conversion and DirectSound enumeration (grp_acm.c),
//                diffed against Wine.
//   shellexec    what ShellExecuteExA opens and refuses (grp_shellexec.c,
//                native-only).
//   turn         guest threads taking turns (grp_turn.c, native-only).
//   sync         events, waits, SendMessage between threads (grp_sync.c).
//   fail_unimpl  calls a provided DLL's function that has no handler.
//   fail_dll     calls a function of a DLL the runtime does not provide.
//   fail_data    reads an imported data symbol with no data export.
//   fail_hang_init  idep_a's DllMain never returns (watchdog stage dump).
//   fail_hang_wait  every thread waits forever (watchdog deadlock dump).
//   fail_assert  msvcrt _assert: fatal and named (no abort, no message box).
//   fail_hang_pump, fail_hang_event, fail_hang_typelib, fail_com, fail_ghost
//                start-up and loader failures (grp_fail.c).
//   crt_exit     registers three _onexit functions and calls exit(5); the
//                functions must run newest first (native-only check).
// The fail_* groups end the process on purpose and are checked by
// tools/recomp/failcases.py (they are not Wine records). Original code.
#include "../recomp_fixtures/rt.h"

#define IMPORT __declspec(dllimport)
IMPORT int32_t a_calls_b(int32_t);
IMPORT int32_t a_saw_ready(void);
IMPORT int32_t fwd_val(int32_t);
IMPORT int32_t b_tags[8];
IMPORT int32_t b_ntags;
IMPORT void b_log(int32_t);
IMPORT void* WINAPI_ GetModuleHandleA(const char*);
IMPORT int WINAPI_ FreeLibrary(void*);
IMPORT DWORD_ WINAPI_ GetLastError(void);
IMPORT void WINAPI_ SetLastError(DWORD_);
IMPORT int WINAPI_ GetSystemPowerStatus(void*);
IMPORT void WINAPI_ InitCommonControls(void);
IMPORT void WINAPI_ DragAcceptFiles(void*, int);
IMPORT int32_t NlsMbCodePageTag;
IMPORT void* WINAPI_ CreateThread(void*, DWORD_, DWORD_ (WINAPI_ *)(void*), void*, DWORD_,
                                  DWORD_*);
IMPORT void* WINAPI_ CreateEventA(void*, int, int, const char*);
IMPORT DWORD_ WINAPI_ WaitForSingleObject(void*, DWORD_);
IMPORT void WINAPI_ Sleep(DWORD_);
IMPORT void* WINAPI_ CreateThread(void*, DWORD_, DWORD_ (WINAPI_ *)(void*), void*, DWORD_,
                                  DWORD_*);
IMPORT void* WINAPI_ CreateEventA(void*, int, int, const char*);
IMPORT DWORD_ WINAPI_ WaitForSingleObject(void*, DWORD_);
IMPORT void WINAPI_ Sleep(DWORD_);

typedef int32_t (*fn1)(int32_t);
void run_com(void);
void run_fail(void);
void run_win(void);
void run_shell(void);
void run_dd1(void);
void run_dd_child(void);
void run_sync(void);
void run_inp(void);
void run_integ_init(void);
void run_integ(void);
void run_focus(void);
void run_acm(void);
void run_shell_exec(void);
void run_turn(void);
void run_host_input(void);

// The first four DllMain tags, 16 bits each (the order they ran in).
static uint64_t tags4(void) {
  uint64_t v = 0;
  for (int i = 0; i < 4; i++) v = v << 16 | (b_ntags > i ? b_tags[i] & 0xffff : 0);
  return v;
}

static void run_imp(void) {
  volatile int never = 0;
  if (never) GetSystemPowerStatus(0);  // imported, never called
  emit("imp_never_called", 0, 1, 1);
  void* oa = LoadLibraryA("oleaut32.dll");
  emit("imp_load_oleaut32", 0,
       oa && GetProcAddress(oa, "SysAllocString") != 0, 1);

  emit("imp_init_order", 0, tags4(), 16);  // B1 then A1
  emit("imp_data_import", 0, (uint32_t)a_saw_ready(), 8);
  emit("imp_cross_call", 5, (uint32_t)a_calls_b(5), 8);
  emit("imp_forward_static", 7, (uint32_t)fwd_val(7), 8);

  void* fw = LoadLibraryA("fwd.dll");
  fn1 by_name = (fn1)GetProcAddress(fw, "fwd_val");
  fn1 by_ord = (fn1)GetProcAddress(fw, (const char*)5);
  void* ib = GetModuleHandleA("idep_b.dll");
  emit("imp_forward_gpa", 7, by_name ? (uint32_t)by_name(7) : 0xdead, 8);
  emit("imp_forward_ord", 7, by_ord ? (uint32_t)by_ord(7) : 0xdead, 8);
  emit("imp_forward_target", 0, by_name == (fn1)GetProcAddress(ib, "b_val"), 1);
  emit("imp_gpa_ord_missing", 0, GetProcAddress(fw, (const char*)77) == 0, 1);

  void* a1 = LoadLibraryA("idep_a.dll");
  void* a2 = LoadLibraryA("idep_a.dll");
  emit("imp_load_same", 0, a1 && a1 == a2 && a1 == GetModuleHandleA("idep_a.dll"), 1);
  emit("imp_free_loaded", 0, FreeLibrary(a2) && FreeLibrary(a1), 1);

  SetLastError(0);
  void* none = LoadLibraryA("nofeature_interop_xyz.dll");
  emit("imp_missing_dll", 0, none ? 0xdead : GetLastError(), 8);  // 126
  SetLastError(0);
  void* k32 = GetModuleHandleA("kernel32.dll");
  void* nof = GetProcAddress(k32, "NoSuchApiForInterop");
  emit("imp_missing_proc", 0, nof ? 0xdead : GetLastError(), 8);  // 127
  emit("imp_optional_present", 0, GetProcAddress(k32, "GetTickCount") != 0, 1);

  const int before = b_ntags;
  SetLastError(0);
  void* bad = LoadLibraryA("ifail.dll");
  emit("imp_init_fail", 0, bad ? 0xdead : GetLastError(), 8);  // 1114
  uint64_t t = 0;
  for (int i = before; i < b_ntags && i < 8; i++) t = t << 16 | (b_tags[i] & 0xffff);
  emit("imp_init_fail_tags", 0, t, 16);  // F1 then F0 (detach after refusal)
}

static DWORD_ WINAPI_ wait_forever(void* ev) {
  WaitForSingleObject(ev, 0xFFFFFFFFu);
  return 0;
}

// Both threads wait on events nobody will set.
static void hang_wait(void) {
  emit("fail_hang_wait_before", 0, 1, 1);
  DWORD_ tid;
  CreateThread(0, 0, wait_forever, CreateEventA(0, 1, 0, 0), 0, &tid);
  Sleep(100);
  WaitForSingleObject(CreateEventA(0, 1, 0, 0), 0xFFFFFFFFu);
}

__declspec(dllimport) void* fopen(const char*, const char*);
__declspec(dllimport) unsigned fwrite(const void*, unsigned, unsigned, void*);

static void exit_a(void) { emit("crt_exit_a", 0, 1, 1); }
static void exit_b(void) { emit("crt_exit_b", 0, 1, 1); }
static void exit_c(void) { emit("crt_exit_c", 0, 1, 1); }

// msvcrt's exit: the _onexit functions run newest first, then the process
// ends with the code.
static void crt_exit(void) {
  void* m = LoadLibraryA("msvcrt.dll");
  void* (*onexit)(void (*)(void)) = (void* (*)(void (*)(void)))GetProcAddress(m, "_onexit");
  void (*exit_)(int) = (void (*)(int))GetProcAddress(m, "exit");
  // Written and never closed, as Crystal Maze saves: exit must flush it.
  void* file = fopen("crt_exit.txt", "wb");
  if (file) fwrite("kept", 1, 4, file);
  emit("crt_exit_before", 0, onexit(exit_a) == (void*)exit_a, 2);
  onexit(exit_b);
  onexit(exit_c);
  exit_(5);
  emit("crt_exit_after", 0, 1, 1);  // never reached
}

// msvcrt's _assert: the runtime reports it as a fatal, named error.
static void fail_assert(void) {
  emit("fail_assert_before", 0, 1, 1);
  void* m = LoadLibraryA("msvcrt.dll");
  void (*assert_)(const char*, const char*, unsigned) =
      (void (*)(const char*, const char*, unsigned))GetProcAddress(m, "_assert");
  assert_("x > 0", "file.c", 12);
}

void interop_start(void) {
  run_fail();
  if (has_arg(" fail_hang_wait")) hang_wait();
  if (has_arg(" fail_assert")) fail_assert();
  if (has_arg(" crt_exit")) crt_exit();
  const int fu = has_arg(" fail_unimpl"), fd = has_arg(" fail_dll"),
            fv = has_arg(" fail_data");
  if (fu) {
    emit("fail_unimpl_before", 0, 1, 1);
    GetSystemPowerStatus(0);
  }
  if (fd) {
    emit("fail_dll_before", 0, 1, 1);
    InitCommonControls();
    DragAcceptFiles(0, 0);
  }
  if (fv) {
    emit("fail_data_before", 0, 1, 1);
    emit("fail_data_value", 0, (uint32_t)NlsMbCodePageTag, 8);
  }
  const int com = has_arg(" com"), imp = has_arg(" imp");
  const int dd1 = has_arg(" dd1"), sync = has_arg(" sync"), inp = has_arg(" inp"),
            integ = has_arg(" integ");
  if (integ) run_integ_init();
  if (com || integ) run_com();
  if (dd1) {
    run_dd_child();  // before any other DirectDraw use creates the device
    run_dd1();
  }
  const int win = has_arg(" focus") || has_arg(" hostinput") ||
                  has_arg(" acm") || has_arg(" shellexec") ||
                  has_arg(" turn");
  if (imp || !(fu || fd || fv || com || dd1 || sync || inp || integ || win)) {
    run_imp();
    run_win();
    run_shell();
  }
  if (has_arg(" focus")) run_focus();
  if (has_arg(" acm")) run_acm();
  if (has_arg(" shellexec")) run_shell_exec();
  if (has_arg(" turn")) run_turn();
  if (has_arg(" hostinput")) run_host_input();
  if (inp) run_inp();
  if (integ) run_integ();
  if (sync) run_sync();  // last: leaves a waiting thread behind
  ExitProcess(0);
}
