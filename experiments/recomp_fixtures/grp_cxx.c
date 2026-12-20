// Fixture group: 32-bit MSVC C++ exception handling. Each function is
// hand-written assembly shaped like MSVC's output (cxx_x86.h) with
// hand-built FuncInfo/ThrowInfo tables; Wine's msvcrt is the independent
// oracle for the logged event sequences. Original code.
#include "cxx_x86.h"
#include "seh_x86.h"

static char g_log[160];
static int g_n;
static volatile int g_never;
uint32_t g_obj_addr;  // address of the object thrown last (for deltas)

void ev(int ch, int v) {
  static const char d[] = "0123456789abcdef";
  if (g_n > (int)sizeof g_log - 14) return;
  g_log[g_n++] = (char)ch;
  int started = 0;
  for (int i = 28; i >= 0; i -= 4) {
    int nib = ((unsigned)v >> i) & 15;
    if (nib || started || i == 0) g_log[g_n++] = d[nib], started = 1;
  }
  g_log[g_n++] = ' ';
}
static void flush(const char* name) {
  g_log[g_n] = 0;
  emit_str(name, 0, g_log);
  g_n = 0;
}

// ---- type metadata -------------------------------------------------------
#define TD(sym, nm) static const CxxTd sym = {0, 0, nm}
TD(td_int, ".H");
TD(td_char, ".D");
TD(td_short, ".F");
TD(td_base, ".?AVBase@@");
TD(td_base2, ".?AVBase2@@");
TD(td_derived, ".?AVDerived@@");
TD(td_dt, ".?AVDt@@");

typedef struct { int x, y, z; } Derived;  // Base at 0, Base2 at 4
typedef struct { int id; } Dt;            // class with a destructor
static void __attribute__((thiscall)) derived_copy(Derived* d, const Derived* s) {
  ev('Y', s->z);
  *d = *s;
}
static void __attribute__((thiscall)) dt_dtor(Dt* d) { ev('X', d->id); }

static const CxxCt ct_int = {1, &td_int, 0, -1, 0, 4, 0};
static const CxxCt ct_char = {1, &td_char, 0, -1, 0, 1, 0};
static const CxxCt ct_short = {1, &td_short, 0, -1, 0, 2, 0};
static const CxxCt ct_der = {0, &td_derived, 0, -1, 0, 12, derived_copy};
static const CxxCt ct_base = {0, &td_base, 0, -1, 0, 4, 0};
static const CxxCt ct_base2 = {0, &td_base2, 4, -1, 0, 4, 0};
static const CxxCt ct_dt = {0, &td_dt, 0, -1, 0, 4, 0};
static const CxxCta cta_int = {1, {&ct_int}}, cta_char = {1, {&ct_char}},
                    cta_short = {1, {&ct_short}}, cta_dt = {1, {&ct_dt}},
                    cta_der = {3, {&ct_der, &ct_base, &ct_base2}};
static const CxxTi ti_int = {0, 0, 0, &cta_int}, ti_char = {0, 0, 0, &cta_char},
                   ti_short = {0, 0, 0, &cta_short},
                   ti_dt = {0, dt_dtor, 0, &cta_dt},
                   ti_der = {0, 0, 0, &cta_der};

// ---- throwers ------------------------------------------------------------
NOINLINE void throw_int(int v) {
  volatile int t = v;
  _CxxThrowException((void*)&t, &ti_int);
}
NOINLINE void throw_char(int v) {
  volatile char t = (char)v;
  _CxxThrowException((void*)&t, &ti_char);
}
NOINLINE void throw_short(int v) {
  volatile short t = (short)v;
  _CxxThrowException((void*)&t, &ti_short);
}
NOINLINE void throw_kind(int k) {
  if (k == 0) throw_char(0x41);
  if (k == 1) throw_int(0x1234);
  throw_short(7);
}
NOINLINE void throw_derived(void) {
  Derived d = {0x11, 0x22, 0x33};
  g_obj_addr = (uint32_t)(uintptr_t)&d;
  _CxxThrowException(&d, &ti_der);
}
NOINLINE void throw_int9(void) { throw_int(9); }
NOINLINE void throw_char4(void) { throw_char(4); }
NOINLINE void throw_char5(void) { throw_char(5); }
NOINLINE void throw_char6(void) { throw_char(6); }
NOINLINE void throw_dt3(void) {
  Dt d = {3};
  _CxxThrowException(&d, &ti_dt);
}

// ---- the C++ functions (declarations of the assembly below) --------------
#define FN(n) void n(void)
FN(cx_basic0); FN(cx_basic1); FN(cx_basic2);
FN(cx_callee2); FN(cx_outer2); FN(cx_in2); FN(cx_out2);
FN(cx_hier1); FN(cx_hier2); FN(cx_hier3); FN(cx_hier4);
FN(cx_rin5a); FN(cx_rout5a); FN(cx_rin5b); FN(cx_rout5b);
FN(cx_rin5c); FN(cx_rout5c);
FN(cx_nest_helper); FN(cx_nest6); FN(cx_in6b); FN(cx_out6b);
FN(cx_basic0_catch); FN(cx_basic1_catch); FN(cx_basic2_catch);
FN(cx_callee2_dA); FN(cx_callee2_dB); FN(cx_outer2_dX); FN(cx_outer2_dY);
FN(cx_outer2_catch); FN(cx_in2_dO); FN(cx_in2_catch); FN(cx_out2_catch);
FN(cx_hier1_ref); FN(cx_hier2_ref); FN(cx_hier3_val); FN(cx_hier4_val);
FN(cx_hier4_ref);
FN(cx_rin5a_catch); FN(cx_rout5a_catch); FN(cx_rin5b_catch);
FN(cx_rout5b_catch); FN(cx_rin5c_catch); FN(cx_rout5c_catch);
FN(cx_nest_helper_catch); FN(cx_nest6_catch); FN(cx_in6b_dQ);
FN(cx_in6b_catch); FN(cx_out6b_catch);
void cx_sel(int kind);
void cx_sel_c(void); void cx_sel_i(void); void cx_sel_all(void);
FN(cx_sehb); FN(cx_sehb_catch);
FN(cx_r2a); FN(cx_r2b); FN(cx_r2c); FN(cx_r2a_catch); FN(cx_r2b_catch);
FN(cx_r2c_catch);
#ifndef CXX_NO_XMOD
FN(cx_xmod1); FN(cx_xmod1_catch);
#endif

// ---- metadata of each function -------------------------------------------
#define CATCH1(sym, adj, type, disp, addr, lo, hi, chi) \
  static const CxxHt sym##_h[] = {{adj, type, disp, addr}}; \
  static const CxxTry sym##_t[] = {{lo, hi, chi, 1, sym##_h}}
// State 0 is the try region, state 1 its catch blocks; nothing to destroy.
static const CxxUw uw_try[] = {{-1, 0}, {-1, 0}};

CATCH1(basic0, 0, &td_int, -0x1C, cx_basic0_catch, 0, 0, 1);
CATCH1(basic1, 0, &td_int, -0x1C, cx_basic1_catch, 0, 0, 1);
CATCH1(basic2, 0, &td_int, -0x1C, cx_basic2_catch, 0, 0, 1);
const CxxFi FI_basic0 = {0x19930520, 2, uw_try, 1, basic0_t, 0, 0, 0, 0};
const CxxFi FI_basic1 = {0x19930521, 2, uw_try, 1, basic1_t, 0, 0, 0, 0};
const CxxFi FI_basic2 = {0x19930522, 2, uw_try, 1, basic2_t, 0, 0, 0, 0};

static const CxxUw uw_callee2[] = {{-1, cx_callee2_dA}, {0, cx_callee2_dB}};
const CxxFi FI_callee2 = {0x19930520, 2, uw_callee2, 0, 0, 0, 0, 0, 0};
static const CxxUw uw_outer2[] = {
    {-1, cx_outer2_dX}, {0, 0}, {1, cx_outer2_dY}, {0, 0}};
CATCH1(outer2, 0, &td_int, -0x1C, cx_outer2_catch, 1, 2, 3);
const CxxFi FI_outer2 = {0x19930520, 4, uw_outer2, 1, outer2_t, 0, 0, 0, 0};

static const CxxHt sel_h[] = {{0, &td_char, -0x1C, cx_sel_c},
                              {0, &td_int, -0x1C, cx_sel_i},
                              {0, 0, 0, cx_sel_all}};
static const CxxTry sel_t[] = {{0, 0, 1, 3, sel_h}};
const CxxFi FI_sel = {0x19930520, 2, uw_try, 1, sel_t, 0, 0, 0, 0};

static const CxxUw uw_in2[] = {{-1, cx_in2_dO}, {0, 0}, {0, 0}};
CATCH1(in2, 0, &td_char, -0x1C, cx_in2_catch, 1, 1, 2);
const CxxFi FI_in2 = {0x19930520, 3, uw_in2, 1, in2_t, 0, 0, 0, 0};
CATCH1(out2, 0, &td_int, -0x1C, cx_out2_catch, 0, 0, 1);
const CxxFi FI_out2 = {0x19930520, 2, uw_try, 1, out2_t, 0, 0, 0, 0};

CATCH1(hier1, 8, &td_base, -0x1C, cx_hier1_ref, 0, 0, 1);
CATCH1(hier2, 8, &td_base2, -0x1C, cx_hier2_ref, 0, 0, 1);
CATCH1(hier3, 0, &td_derived, -0x30, cx_hier3_val, 0, 0, 1);
static const CxxHt hier4_h[] = {{0, &td_short, -0x30, cx_hier4_val},
                                {8, &td_base, -0x1C, cx_hier4_ref}};
static const CxxTry hier4_t[] = {{0, 0, 1, 2, hier4_h}};
const CxxFi FI_hier1 = {0x19930520, 2, uw_try, 1, hier1_t, 0, 0, 0, 0};
const CxxFi FI_hier2 = {0x19930520, 2, uw_try, 1, hier2_t, 0, 0, 0, 0};
const CxxFi FI_hier3 = {0x19930520, 2, uw_try, 1, hier3_t, 0, 0, 0, 0};
const CxxFi FI_hier4 = {0x19930520, 2, uw_try, 1, hier4_t, 0, 0, 0, 0};

CATCH1(rin5a, 0, &td_int, 0, cx_rin5a_catch, 0, 0, 1);
CATCH1(rout5a, 0, &td_int, 0, cx_rout5a_catch, 0, 0, 1);
CATCH1(rin5b, 8, &td_dt, -0x1C, cx_rin5b_catch, 0, 0, 1);
CATCH1(rout5b, 8, &td_dt, -0x1C, cx_rout5b_catch, 0, 0, 1);
CATCH1(rin5c, 0, 0, 0, cx_rin5c_catch, 0, 0, 1);
CATCH1(rout5c, 0, &td_char, -0x1C, cx_rout5c_catch, 0, 0, 1);
#define FI1(sym) const CxxFi FI_##sym = {0x19930520, 2, uw_try, 1, sym##_t, 0, 0, 0, 0}
FI1(rin5a); FI1(rout5a); FI1(rin5b); FI1(rout5b); FI1(rin5c); FI1(rout5c);

CATCH1(nesth, 0, &td_char, -0x1C, cx_nest_helper_catch, 0, 0, 1);
CATCH1(nest6, 0, &td_int, -0x1C, cx_nest6_catch, 0, 0, 1);
FI1(nesth); FI1(nest6);
static const CxxUw uw_in6b[] = {{-1, cx_in6b_dQ}, {0, 0}, {0, 0}};
CATCH1(in6b, 8, &td_dt, -0x1C, cx_in6b_catch, 1, 1, 2);
const CxxFi FI_in6b = {0x19930520, 3, uw_in6b, 1, in6b_t, 0, 0, 0, 0};
CATCH1(out6b, 0, &td_char, -0x1C, cx_out6b_catch, 0, 0, 1);
CATCH1(sehb, 0, &td_int, -0x1C, cx_sehb_catch, 0, 0, 1);
CATCH1(r2a, 8, &td_dt, -0x1C, cx_r2a_catch, 0, 0, 1);
CATCH1(r2b, 8, &td_dt, -0x1C, cx_r2b_catch, 0, 0, 1);
CATCH1(r2c, 8, &td_dt, -0x1C, cx_r2c_catch, 0, 0, 1);
FI1(out6b); FI1(sehb); FI1(r2a); FI1(r2b); FI1(r2c);

// ---- the code ------------------------------------------------------------
// ev codes: C ctor 67, D dtor 68, K catch 75, R continuation 82, S state 83,
// O outer 79, A after 65, c 99, i 105, . 46, n 110, p 112, v 118, z 122.
__asm__(CXX_ASM_MACROS
// try { throw 7 } catch (int e) {}: three FuncInfo magics.
".macro BASIC fn, fi\n"
" CXX_FN \\fn, \\fn\\()_eh\n"
" movl $0,-4(%ebp)\n push $7\n call _throw_int\n add $4,%esp\n"
" movl $-1,-4(%ebp)\n CXX_RET\n"
"\\fn\\()_catch:\n"
" CXX_EV 83, -4(%ebp)\n CXX_EV 75, -0x1C(%ebp)\n"
" mov $\\fn\\()_cont,%eax\n ret\n"
"\\fn\\()_cont:\n"
" CXX_EV 82, $0\n movl $-1,-4(%ebp)\n CXX_RET\n"
" CXX_EH \\fn\\()_eh, \\fi\n"
".endm\n"
// try { callee } catch: logs `tag` and `valop`, continues.
".macro TC fn, fi, callee, tag, valop\n"
" CXX_FN \\fn, \\fn\\()_eh\n"
" movl $0,-0x1C(%ebp)\n movl $0,-4(%ebp)\n call \\callee\n"
" movl $-1,-4(%ebp)\n CXX_RET\n"
"\\fn\\()_catch:\n"
" CXX_EV \\tag, \\valop\n mov $\\fn\\()_cont,%eax\n ret\n"
"\\fn\\()_cont:\n"
" CXX_EV 82, $0\n movl $-1,-4(%ebp)\n CXX_RET\n"
" CXX_EH \\fn\\()_eh, \\fi\n"
".endm\n"
// Catching Derived as Base/Base2/Derived; logs delta and value or fields.
".macro HIER fn, fi, thrower\n"
" CXX_FN \\fn, \\fn\\()_eh\n"
" movl $0,-4(%ebp)\n call \\thrower\n movl $-1,-4(%ebp)\n CXX_RET\n"
"\\fn\\()_ref:\n"
" mov -0x1C(%ebp),%eax\n sub _g_obj_addr,%eax\n push %eax\n push $112\n"
" call _ev\n add $8,%esp\n"
" mov -0x1C(%ebp),%eax\n CXX_EV 118, (%eax)\n"
" mov $\\fn\\()_cont,%eax\n ret\n"
"\\fn\\()_val:\n"
" CXX_EV 122, -0x30(%ebp)\n CXX_EV 122, -0x2C(%ebp)\n"
" CXX_EV 122, -0x28(%ebp)\n mov $\\fn\\()_cont,%eax\n ret\n"
"\\fn\\()_cont:\n"
" CXX_EV 82, $0\n movl $-1,-4(%ebp)\n CXX_RET\n"
" CXX_EH \\fn\\()_eh, \\fi\n"
".endm\n"
// A function whose catch rethrows.
".macro RIN fn, fi, thrower\n"
" CXX_FN \\fn, \\fn\\()_eh\n"
" movl $0,-4(%ebp)\n call \\thrower\n movl $-1,-4(%ebp)\n CXX_RET\n"
"\\fn\\()_catch:\n"
" CXX_EV 75, $0\n push $0\n push $0\n call __CxxThrowException@8\n"
" mov $\\fn\\()_cont,%eax\n ret\n"
"\\fn\\()_cont:\n movl $-1,-4(%ebp)\n CXX_RET\n"
" CXX_EH \\fn\\()_eh, \\fi\n"
".endm\n"

" BASIC _cx_basic0, _FI_basic0\n"
" BASIC _cx_basic1, _FI_basic1\n"
" BASIC _cx_basic2, _FI_basic2\n"
" HIER _cx_hier1, _FI_hier1, _throw_derived\n"
" HIER _cx_hier2, _FI_hier2, _throw_derived\n"
" HIER _cx_hier3, _FI_hier3, _throw_derived\n"
" HIER _cx_hier4, _FI_hier4, _throw_derived\n"
" RIN _cx_rin5a, _FI_rin5a, _throw_int9\n"
" TC _cx_rout5a, _FI_rout5a, _cx_rin5a, 79, $0\n"
" RIN _cx_rin5b, _FI_rin5b, _throw_dt3\n"
" TC _cx_rout5b, _FI_rout5b, _cx_rin5b, 79, $0\n"
" RIN _cx_rin5c, _FI_rin5c, _throw_char6\n"
" TC _cx_rout5c, _FI_rout5c, _cx_rin5c, 79, -0x1C(%ebp)\n"
" TC _cx_nest_helper, _FI_nesth, _throw_char5, 110, -0x1C(%ebp)\n"
" TC _cx_out6b, _FI_out6b, _cx_in6b, 99, -0x1C(%ebp)\n"
" TC _cx_out2, _FI_out2, _cx_in2, 105, -0x1C(%ebp)\n"
" RIN _cx_r2c, _FI_r2c, _throw_dt3\n"
" RIN _cx_r2b, _FI_r2b, _cx_r2c\n"
" TC _cx_r2a, _FI_r2a, _cx_r2b, 79, $0\n"
" TC _cx_sehb, _FI_sehb, _seh_between, 105, -0x1C(%ebp)\n"
#ifndef CXX_NO_XMOD
" TC _cx_xmod1, _FI_xmod1, _call_dll_thrower, 105, -0x1C(%ebp)\n"
#endif

// Two objects, then a throw: destroyed in reverse order while unwinding.
" CXX_FN _cx_callee2, _cx_callee2_eh\n"
" CXX_EV 67, $1\n movl $1,-0x14(%ebp)\n movl $0,-4(%ebp)\n"
" CXX_EV 67, $2\n movl $2,-0x18(%ebp)\n movl $1,-4(%ebp)\n"
" push $5\n call _throw_int\n add $4,%esp\n CXX_RET\n"
" CXX_DTOR _cx_callee2_dA, -0x14\n CXX_DTOR _cx_callee2_dB, -0x18\n"
" CXX_EH _cx_callee2_eh, _FI_callee2\n"
// An object before the try, one inside it; the catch is in this frame.
" CXX_FN _cx_outer2, _cx_outer2_eh\n"
" movl $0,-0x1C(%ebp)\n"
" CXX_EV 67, $9\n movl $9,-0x14(%ebp)\n movl $0,-4(%ebp)\n"
" movl $1,-4(%ebp)\n"
" CXX_EV 67, $8\n movl $8,-0x18(%ebp)\n movl $2,-4(%ebp)\n"
" call _cx_callee2\n movl $0,-4(%ebp)\n CXX_RET\n"
"_cx_outer2_catch:\n"
" CXX_EV 83, -4(%ebp)\n CXX_EV 75, -0x1C(%ebp)\n"
" mov $_cx_outer2_cont,%eax\n ret\n"
"_cx_outer2_cont:\n"
" CXX_EV 82, $0\n movl $0,-4(%ebp)\n CXX_EV 68, -0x14(%ebp)\n"
" movl $-1,-4(%ebp)\n CXX_RET\n"
" CXX_DTOR _cx_outer2_dX, -0x14\n CXX_DTOR _cx_outer2_dY, -0x18\n"
" CXX_EH _cx_outer2_eh, _FI_outer2\n"

// Type selection: catch(char), catch(int), catch(...).
" CXX_FN _cx_sel, _cx_sel_eh\n"
" movl $0,-0x1C(%ebp)\n movl $0,-4(%ebp)\n"
" push 8(%ebp)\n call _throw_kind\n add $4,%esp\n"
" movl $-1,-4(%ebp)\n CXX_RET\n"
"_cx_sel_c:\n movsbl -0x1C(%ebp),%eax\n CXX_EV 99, %eax\n"
" mov $_cx_sel_cont,%eax\n ret\n"
"_cx_sel_i:\n CXX_EV 105, -0x1C(%ebp)\n mov $_cx_sel_cont,%eax\n ret\n"
"_cx_sel_all:\n CXX_EV 46, $0\n mov $_cx_sel_cont,%eax\n ret\n"
"_cx_sel_cont:\n CXX_EV 82, $0\n movl $-1,-4(%ebp)\n CXX_RET\n"
" CXX_EH _cx_sel_eh, _FI_sel\n"
// Inner frame catches only char (and owns an object); outer catches int.
" CXX_FN _cx_in2, _cx_in2_eh\n"
" movl $0,-0x1C(%ebp)\n CXX_EV 67, $4\n movl $4,-0x14(%ebp)\n"
" movl $0,-4(%ebp)\n movl $1,-4(%ebp)\n push $1\n call _throw_kind\n"
" add $4,%esp\n CXX_RET\n"
"_cx_in2_catch:\n CXX_EV 99, -0x1C(%ebp)\n mov $_cx_in2_cont,%eax\n ret\n"
"_cx_in2_cont:\n movl $-1,-4(%ebp)\n CXX_RET\n"
" CXX_DTOR _cx_in2_dO, -0x14\n"
" CXX_EH _cx_in2_eh, _FI_in2\n"

// Exceptions inside a catch handler: a nested try in a called function.
" CXX_FN _cx_nest6, _cx_nest6_eh\n"
" movl $0,-4(%ebp)\n push $1\n call _throw_int\n add $4,%esp\n"
" movl $-1,-4(%ebp)\n CXX_RET\n"
"_cx_nest6_catch:\n CXX_EV 75, -0x1C(%ebp)\n call _cx_nest_helper\n"
" CXX_EV 65, $0\n mov $_cx_nest6_cont,%eax\n ret\n"
"_cx_nest6_cont:\n CXX_EV 82, $0\n movl $-1,-4(%ebp)\n CXX_RET\n"
" CXX_EH _cx_nest6_eh, _FI_nest6\n"
// A catch handler that throws something else out: the first exception
// object is destroyed (guard) before this frame's own objects.
" CXX_FN _cx_in6b, _cx_in6b_eh\n"
" CXX_EV 67, $6\n movl $6,-0x14(%ebp)\n movl $0,-4(%ebp)\n"
" movl $1,-4(%ebp)\n call _throw_dt3\n movl $0,-4(%ebp)\n CXX_RET\n"
"_cx_in6b_catch:\n call _throw_char4\n"
" mov $_cx_in6b_cont,%eax\n ret\n"
"_cx_in6b_cont:\n movl $-1,-4(%ebp)\n CXX_RET\n"
" CXX_DTOR _cx_in6b_dQ, -0x14\n"
" CXX_EH _cx_in6b_eh, _FI_in6b\n");

// ---- SEH interplay -------------------------------------------------------
static NOINLINE int __attribute__((cdecl)) h_cxx_seh(exrec* er, frame* f,
                                                     void* ctx, void* disp) {
  (void)ctx; (void)disp;
  if (er->flags & 6) return 1;
  if (er->code == 0xE06D7363u) {
    ev('S', (int)er->nparams);
    seh_unwind_resume(er, f);
  }
  return 1;
}
static NOINLINE int __attribute__((cdecl)) h_pass(exrec* er, frame* f,
                                                  void* ctx, void* disp) {
  (void)f; (void)ctx; (void)disp;
  ev(er->flags & 6 ? 'u' : 's', 0);
  return 1;
}
// __except-style frame around C++ frames with objects: the SEH handler
// takes the C++ exception, the C++ frames' objects are destroyed.
static NOINLINE void seh_catches_cxx(void) {
  frame f;
  // The handler resumes here with arbitrary callee-saved registers:
  // make the compiler save and restore them for the caller.
  __asm__ volatile("" ::: "ebx", "esi", "edi", "memory");
  install(&f, h_cxx_seh, &&recovered);
  if (g_never) goto *f.resume;
  cx_callee2();
  set_fs0(f.prev);
  return;
recovered:
  set_fs0(f.prev);
}
// A plain SEH frame between the throw and the C++ catch.
NOINLINE void seh_between(void) {
  frame f;
  install(&f, h_pass, 0);
  throw_int(0x77);
  set_fs0(f.prev);
}

// ---- driver ----------------------------------------------------------------
#define RUN(name, call)                       \
  do {                                        \
    frame* f0_ = fs0();                       \
    __asm__ volatile("" ::: "memory");        \
    call;                                     \
    __asm__ volatile("" ::: "memory");        \
    ev('F', fs0() == f0_);                    \
    flush("cxx_" name);                       \
  } while (0)

#ifndef CXX_NO_XMOD
CATCH1(xmod1, 0, &td_int, -0x1C, cx_xmod1_catch, 0, 0, 1);
FI1(xmod1);
// ---- cross-module (cxx_mod.c in regdll_a.dll) ------------------------------
typedef int (*dll_thrower_fn)(int);
typedef int (*dll_catcher_fn)(void (*)(void));
typedef int (*dll_count_fn)(void);
static dll_thrower_fn g_dll_thrower;
NOINLINE void call_dll_thrower(void) { g_dll_thrower(0x15); }

static void run_cxx_xmod(void) {
  void* a = LoadLibraryA("regdll_a.dll");
  g_dll_thrower = (dll_thrower_fn)GetProcAddress(a, "a_cxx_thrower");
  dll_catcher_fn catcher = (dll_catcher_fn)GetProcAddress(a, "a_cxx_catcher");
  dll_count_fn dtors = (dll_count_fn)GetProcAddress(a, "a_cxx_dtors");
  RUN("xmod_exe_catches_dll", { cx_xmod1(); ev('d', dtors()); });
  RUN("xmod_dll_catches_exe", ev('r', catcher(throw_int9)));
}
#else
static void run_cxx_xmod(void) {}  // needs regdll_a.dll
#endif

void run_cxx(void) {
  RUN("basic_magic20", cx_basic0());
  RUN("basic_magic21", cx_basic1());
  RUN("basic_magic22", cx_basic2());
  RUN("unwind_dtors", cx_outer2());
  RUN("select_char", cx_sel(0));
  RUN("select_int", cx_sel(1));
  RUN("select_catch_all", cx_sel(2));
  RUN("select_outer", cx_out2());
  RUN("hier_base_ref", cx_hier1());
  RUN("hier_base2_ref", cx_hier2());
  RUN("hier_derived_value", cx_hier3());
  RUN("hier_handler_order", cx_hier4());
  RUN("rethrow_int", cx_rout5a());
  RUN("rethrow_object", cx_rout5b());
  RUN("rethrow_catch_all", cx_rout5c());
  RUN("rethrow_two_levels", cx_r2a());
  RUN("nested_in_handler", cx_nest6());
  RUN("throw_out_of_handler", cx_out6b());
  RUN("seh_catches_cxx", seh_catches_cxx());
  RUN("seh_between", cx_sehb());
  run_cxx_xmod();
}
