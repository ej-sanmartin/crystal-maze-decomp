// msvcp60 fixture: std::string, string streams, ownership across modules and
// C++ exceptions of the MSVC 6 ABI. Records are diffed against the same
// msvcp60.dll under Wine (regress.py msvcp60). Original code.
#include "../recomp_fixtures/cxx_x86.h"
#include "abi.h"

static P60 g_p;
static char g_what[64];

// catch (const exception& e): std::exception is "exception" in MSVC 6.
static const CxxTd td_exception = {0, 0, ".?AVexception@@"};

// int try_at(void* at_fn, Str* s, uint32_t pos): 1 if at() threw, after
// copying what() into g_what; 0 if it returned.
int try_at(void* at_fn, Str* s, uint32_t pos);
void note_what(const char* text) {
  unsigned i = 0;
  for (; i < sizeof g_what - 1 && text[i]; i++) g_what[i] = text[i];
  g_what[i] = 0;
}

__asm__(CXX_ASM_MACROS
        "CXX_FN _try_at, _try_at_eh\n"
        " movl $0,-4(%ebp)\n"
        " mov 12(%ebp),%ecx\n pushl 16(%ebp)\n call *8(%ebp)\n"
        " movl $-1,-4(%ebp)\n xor %eax,%eax\n CXX_RET\n"
        "_try_at_catch:\n"
        " mov -0x1C(%ebp),%ecx\n mov (%ecx),%eax\n call *4(%eax)\n"  // what()
        " push %eax\n call _note_what\n add $4,%esp\n"
        " mov $_try_at_cont,%eax\n ret\n"
        "_try_at_cont:\n"
        " movl $-1,-4(%ebp)\n mov $1,%eax\n CXX_RET\n"
        " CXX_EH _try_at_eh, _FI_try_at\n");

extern void try_at_catch(void) __asm__("_try_at_catch");
static const CxxHt ht_at = {8, &td_exception, -0x1C, try_at_catch};  // by ref
static const CxxUw uw_at[2] = {{-1, 0}, {-1, 0}};
static const CxxTry tb_at = {0, 0, 1, 1, &ht_at};
const CxxFi FI_try_at __asm__("_FI_try_at") = {0x19930520, 2, uw_at, 1,
                                               &tb_at,     0, 0,     0, 0};

static void out_str(const char* name, const Str* s) {
  emit_str(name, s->len, s->ptr ? s->ptr : "");
}

static void strings(void) {
  Str a, b, c;
  make(&g_p, &a, "the quick brown fox");
  out_str("p60_ctor", &a);
  TC(g_p.append_ptr, &a, (uint32_t)" jumps", 6);
  out_str("p60_append", &a);
  emit("p60_find", 0, TC(g_p.find, &a, (uint32_t)"brown", 0, 5), 8);
  emit("p60_find_miss", 0, TC(g_p.find, &a, (uint32_t)"cat", 0, 3), 8);
  TC(g_p.substr, &a, (uint32_t)&b, 4, 5);
  out_str("p60_substr", &b);
  emit("p60_compare_eq", 0, TC(g_p.compare, &b, 0, 5, (uint32_t)"quick", 5), 8);
  emit("p60_compare_lt", 0, TC(g_p.compare, &b, 0, 5, (uint32_t)"zebra", 5), 8);
  TC(g_p.copy, &c, (uint32_t)&a);
  emit("p60_copy_shares", 0, c.ptr == a.ptr, 1);
  TC(g_p.erase, &c, 0, 4);
  out_str("p60_erase_copy", &c);
  out_str("p60_source_after_erase", &a);
  TC(g_p.assign, &b, (uint32_t)"assigned", 8);
  out_str("p60_assign", &b);
  Str d;  // operator+ is cdecl and returns through a hidden pointer
  ((void (*)(Str*, const Str*, const char*))g_p.plus)(&d, &b, "!");
  out_str("p60_concat", &d);
  emit("p60_c_str", 0, TC0(g_p.c_str, &d) == (uint32_t)d.ptr, 1);
  TC0(g_p.dtor, &a);
  TC0(g_p.dtor, &b);
  TC0(g_p.dtor, &c);
  TC0(g_p.dtor, &d);
  emit("p60_dtor", 0, a.ptr == 0 && a.len == 0, 1);
}

static void reallocation(void) {
  Str s;
  make(&g_p, &s, "");
  uint32_t moves = 0;
  const char* last = 0;
  for (int i = 0; i < 300; i++) {
    TC(g_p.append_fill, &s, 1, (uint32_t)('a' + i % 26));
    moves += s.ptr != last;
    last = s.ptr;
  }
  emit("p60_grow_len", 0, s.len, 8);
  emit("p60_grow_res_ge_len", 0, s.res >= s.len, 1);
  emit("p60_grow_moved", 0, moves > 1 && moves < 30, 1);
  emit("p60_grow_hash", 0, fnv(s.ptr, s.len), 16);
  TC0(g_p.dtor, &s);
}

static void cross_module(void) {
  void* m = LoadLibraryA("p60mod.dll");
  int (*mod_load)(void) = (int (*)(void))GetProcAddress(m, "mod_load");
  void (*mod_make)(Str*, const char*) =
      (void (*)(Str*, const char*))GetProcAddress(m, "mod_make");
  void (*mod_grow)(Str*, uint32_t, char) =
      (void (*)(Str*, uint32_t, char))GetProcAddress(m, "mod_grow");
  void (*mod_destroy)(Str*) = (void (*)(Str*))GetProcAddress(m, "mod_destroy");
  emit("p60_mod_load", 0, m && mod_load(), 1);
  Str made, grown, shared;
  mod_make(&made, "made in the dll");
  out_str("p60_dll_made", &made);
  TC0(g_p.dtor, &made);  // destroyed by the exe
  make(&g_p, &grown, "exe");
  TC(g_p.copy, &shared, (uint32_t)&grown);
  mod_grow(&grown, 100, '+');  // reallocated by the dll
  emit("p60_dll_grow_len", 0, grown.len, 8);
  out_str("p60_shared_after_dll_grow", &shared);
  mod_destroy(&grown);
  mod_destroy(&shared);
  emit("p60_dll_destroyed", 0, grown.ptr == 0 && shared.ptr == 0, 1);
}

static void exceptions(void) {
  Str s;
  make(&g_p, &s, "short");
  emit("p60_at_in_range", 0, try_at(g_p.at, &s, 1), 1);
  emit("p60_at_throws", 0, try_at(g_p.at, &s, 100), 1);
  emit_str("p60_what", 0, g_what);
  out_str("p60_after_throw", &s);
  TC0(g_p.dtor, &s);
}

static void streams(void) {
  static uint32_t stream[64];
  TC(g_p.oss_ctor, stream, 2 /* ios::out */, 1 /* construct ios */);
  uint32_t os = TC(g_p.oss_int, stream, 42);
  TC(g_p.oss_int, (void*)os, (uint32_t)-7);
  Str s;
  TC(g_p.oss_str, stream, (uint32_t)&s);
  out_str("p60_stream_str", &s);
  TC0(g_p.dtor, &s);
  TC0(g_p.oss_dtor, stream);
  emit("p60_stream_destroyed", 0, 1, 1);
}

void p60_start(void) {
  emit("p60_syms", 0, load(&g_p), 1);
  strings();
  reallocation();
  cross_module();
  exceptions();
  streams();
  ExitProcess(0);
}
