// C++ exception fixtures inside a DLL (cross-module throw and catch). The
// DLL has its own copy of the int type descriptor and throw info, so
// matching across modules goes by type name. Original code.
#include "cxx_x86.h"

#define EXPORT __attribute__((dllexport, noinline, used))

volatile int g_ctors, g_dtors;  // written by the assembly below
static const CxxTd td_int = {0, 0, ".H"};
static const CxxCt ct_int = {1, &td_int, 0, -1, 0, 4, 0};
static const CxxCta cta_int = {1, {&ct_int}};
static const CxxTi ti_int = {0, 0, 0, &cta_int};

NOINLINE void dll_throw_int(int v) {
  volatile int t = v;
  _CxxThrowException((void*)&t, &ti_int);
}
void dll_catcher_catch(void);
void dll_thrower_dtor(void);
int dll_catcher(void (*cb)(void));
void dll_thrower(int v);

static const CxxUw uw_thrower[] = {{-1, dll_thrower_dtor}};
const CxxFi FI_dll_thrower = {0x19930520, 1, uw_thrower, 0, 0, 0, 0, 0, 0};
static const CxxHt catcher_h[] = {{0, &td_int, -0x1C, dll_catcher_catch}};
static const CxxTry catcher_t[] = {{0, 0, 1, 1, catcher_h}};
static const CxxUw uw_try[] = {{-1, 0}, {-1, 0}};
const CxxFi FI_dll_catcher = {0x19930520, 2, uw_try, 1, catcher_t, 0, 0, 0, 0};

__asm__(CXX_ASM_MACROS
// Owns an object (counted), then throws its argument.
" CXX_FN _dll_thrower, _dll_thrower_eh\n"
" incl _g_ctors\n movl $0,-4(%ebp)\n"
" push 8(%ebp)\n call _dll_throw_int\n add $4,%esp\n"
" movl $-1,-4(%ebp)\n CXX_RET\n"
"_dll_thrower_dtor:\n incl _g_dtors\n ret\n"
" CXX_EH _dll_thrower_eh, _FI_dll_thrower\n"
// try { cb(); } catch (int e) { result = e + 1000; }
" CXX_FN _dll_catcher, _dll_catcher_eh\n"
" movl $-1,-0x20(%ebp)\n movl $0,-0x1C(%ebp)\n movl $0,-4(%ebp)\n"
" call *8(%ebp)\n movl $-1,-4(%ebp)\n mov -0x20(%ebp),%eax\n CXX_RET\n"
"_dll_catcher_catch:\n mov -0x1C(%ebp),%eax\n add $1000,%eax\n"
" mov %eax,-0x20(%ebp)\n mov $_dll_catcher_cont,%eax\n ret\n"
"_dll_catcher_cont:\n movl $-1,-4(%ebp)\n mov -0x20(%ebp),%eax\n CXX_RET\n"
" CXX_EH _dll_catcher_eh, _FI_dll_catcher\n");

EXPORT int a_cxx_thrower(int v) {
  dll_thrower(v);
  return 0;
}
EXPORT int a_cxx_catcher(void (*cb)(void)) { return dll_catcher(cb); }
EXPORT int a_cxx_dtors(void) { return g_dtors; }
EXPORT int a_cxx_ctors(void) { return g_ctors; }
