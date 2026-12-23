// Fixture group "crt" (part 2): msvcrt start-up data, __getmainargs,
// __dllonexit, operator new/delete and _beginthreadex, resolved with
// GetProcAddress and compared against Wine's msvcrt. Original code.
#include "rt.h"

__declspec(dllimport) DWORD_ WINAPI_ WaitForSingleObject(void*, DWORD_);
__declspec(dllimport) int WINAPI_ GetExitCodeThread(void*, DWORD_*);
__declspec(dllimport) int WINAPI_ CloseHandle(void*);

__declspec(dllimport) extern char* _acmdln;

static void* sym(void* mod, const char* name) { return GetProcAddress(mod, name); }

static int same(const char* a, const char* b) {
  while (*a && *a == *b) a++, b++;
  return *a == *b;
}

static void crt_args(void* m) {
  int (*getmainargs)(int*, char***, char***, int, void*) =
      (int (*)(int*, char***, char***, int, void*))sym(m, "__getmainargs");
  int argc = -1;
  char** argv = 0;
  char** envp = 0;
  int startup[1] = {0};
  emit("crt_getmainargs_ret", 0, (uint32_t)getmainargs(&argc, &argv, &envp, 0, startup),
       8);
  emit("crt_getmainargs_argc", 0, (uint32_t)argc, 8);
  emit("crt_getmainargs_argv_end", 0, argv && argv[argc] == 0, 2);
  emit("crt_getmainargs_argv0", 0, argv && argv[0] && argv[0][0] != 0, 2);
  emit("crt_getmainargs_envp", 0, envp && envp[0] && envp[0][0] != 0, 2);
  char** acmdln = (char**)sym(m, "_acmdln");
  emit("crt_acmdln", 0, acmdln && same(*acmdln, GetCommandLineA()), 2);
  // A static data import is bound at load, as VC6 start-up code uses it.
  emit("crt_acmdln_static", 0, _acmdln && same(_acmdln, GetCommandLineA()), 2);
  int* fdiv = (int*)sym(m, "_adjust_fdiv");
  emit("crt_adjust_fdiv", 0, fdiv ? (uint32_t)*fdiv : 0xDEADu, 8);
}

typedef void (*fn_t)(void);
static void f1(void) {}
static void f2(void) {}

static void crt_dllonexit(void* m) {
  void* (*malloc_)(uint32_t) = (void* (*)(uint32_t))sym(m, "malloc");
  fn_t (*dllonexit)(fn_t, fn_t**, fn_t**) =
      (fn_t (*)(fn_t, fn_t**, fn_t**))sym(m, "__dllonexit");
  fn_t* begin = (fn_t*)malloc_(4);
  fn_t* end = begin;
  emit("crt_dllonexit_1", 0, dllonexit(f1, &begin, &end) == f1, 2);
  emit("crt_dllonexit_1_len", 0, (uint32_t)(end - begin), 8);
  emit("crt_dllonexit_2", 0, dllonexit(f2, &begin, &end) == f2, 2);
  emit("crt_dllonexit_2_len", 0, (uint32_t)(end - begin), 8);
  emit("crt_dllonexit_order", 0, begin[0] == f1 && begin[1] == f2, 2);
  fn_t* nul = 0;
  emit("crt_dllonexit_null_begin", 0, dllonexit(f1, &nul, &end) == 0, 2);
  emit("crt_dllonexit_null_ptr", 0, dllonexit(f1, 0, &end) == 0, 2);
}

static void crt_new(void* m) {
  void* (*new_)(uint32_t) = (void* (*)(uint32_t))sym(m, "??2@YAPAXI@Z");
  void (*delete_)(void*) = (void (*)(void*))sym(m, "??3@YAXPAX@Z");
  unsigned char* a = (unsigned char*)new_(24);
  unsigned char* z = (unsigned char*)new_(0);
  emit("crt_new", 0, a != 0, 2);
  emit("crt_new_zero", 0, z != 0 && z != a, 2);
  for (int i = 0; i < 24; i++) a[i] = (unsigned char)i;
  emit("crt_new_use", 0, fnv(a, 24), 16);
  delete_(a);
  delete_(z);
  delete_(0);
  emit("crt_delete_ok", 0, 1, 2);
}

static unsigned __attribute__((stdcall)) thread_main(void* arg) {
  return (unsigned)(uintptr_t)arg + 1;
}

typedef unsigned (__attribute__((stdcall)) *thr_fn)(void*);

static void crt_thread(void* m) {
  void* (*begin)(void*, unsigned, thr_fn, void*, unsigned, unsigned*) =
      (void* (*)(void*, unsigned, thr_fn, void*, unsigned, unsigned*))sym(
          m, "_beginthreadex");
  unsigned tid = 0;
  void* h = begin(0, 0, thread_main, (void*)41, 0, &tid);
  emit("crt_beginthreadex_handle", 0, h != 0, 2);
  emit("crt_beginthreadex_tid", 0, tid != 0, 2);
  emit("crt_beginthreadex_wait", 0, WaitForSingleObject(h, 10000), 8);
  DWORD_ code = 0;
  GetExitCodeThread(h, &code);
  emit("crt_beginthreadex_exit_code", 0, code, 8);
  CloseHandle(h);
}

void run_crt_init(void) {
  void* m = LoadLibraryA("msvcrt.dll");
  if (!m) return;
  crt_args(m);
  crt_dllonexit(m);
  crt_new(m);
  crt_thread(m);
}
