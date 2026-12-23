// Visual C++ 6 exception frames handled by msvcrt's _except_handler3:
// filters that execute, continue or decline, __finally blocks and the
// unwinding of a callee's frame. Records are compared with Wine's msvcrt.
// Frames and scope tables are written by hand in the compiler's layout:
//   [ebp-4] try level    [ebp-8] scope table  [ebp-0Ch] handler
//   [ebp-10h] previous   [ebp-14h] exception pointers  [ebp-18h] ESP
// Original code.
#include "rt.h"

typedef struct {
  const uint32_t* record;  // EXCEPTION_RECORD; its code comes first
  void* context;
} Pointers;

static char g_log[32];
static unsigned g_n;

__attribute__((used)) void s3_ev(int ch) {
  if (g_n < sizeof g_log - 1) g_log[g_n++] = (char)ch;
}

// A filter: logs its tag and the exception code's low digit.
__attribute__((used)) int s3_filter(const Pointers* p, int tag, int verdict) {
  s3_ev(tag);
  s3_ev('0' + (p->record[0] & 7));
  return verdict;
}

__asm__(
".macro S3_ENTER table\n"
" push %ebp\n mov %esp,%ebp\n push $-1\n push $\\table\n"
" push $__except_handler3\n mov %fs:0,%eax\n push %eax\n"
" mov %esp,%fs:0\n sub $8,%esp\n push %ebx\n push %esi\n push %edi\n"
" mov %esp,-0x18(%ebp)\n"
".endm\n"
".macro S3_LEAVE\n"
" mov -0x10(%ebp),%eax\n mov %eax,%fs:0\n pop %edi\n pop %esi\n pop %ebx\n"
" mov %ebp,%esp\n pop %ebp\n ret\n"
".endm\n"
".macro S3_EV ch\n"
" push $\\ch\n call _s3_ev\n add $4,%esp\n"
".endm\n"
".macro S3_RAISE code\n"
" push $0\n push $0\n push $0\n push $\\code\n call _RaiseException@16\n"
".endm\n"
".macro S3_FILTER tag, verdict\n"
" push $\\verdict\n push $\\tag\n push -0x14(%ebp)\n call _s3_filter\n"
" add $12,%esp\n ret\n"
".endm\n"

".text\n"
// Three nested levels: the innermost declines, a __finally lies between it
// and the outer block that takes the exception.
"_s3_nest:\n S3_ENTER s3_nest_table\n"
" movl $0,-4(%ebp)\n S3_EV 97\n movl $1,-4(%ebp)\n S3_EV 98\n"
" movl $2,-4(%ebp)\n S3_EV 99\n S3_RAISE 0xE0000001\n S3_EV 88\n"
" movl $-1,-4(%ebp)\n S3_LEAVE\n"
"s3_nest_inner_filter:\n S3_FILTER 115, 0\n"
"s3_nest_inner:\n mov -0x18(%ebp),%esp\n S3_EV 89\n S3_LEAVE\n"
"s3_nest_finally:\n S3_EV 102\n ret\n"
"s3_nest_outer_filter:\n S3_FILTER 111, 1\n"
"s3_nest_outer:\n mov -0x18(%ebp),%esp\n S3_EV 72\n S3_LEAVE\n"

// A filter that continues execution (the thread-naming idiom).
"_s3_continue:\n S3_ENTER s3_continue_table\n"
" movl $0,-4(%ebp)\n S3_EV 97\n S3_RAISE 0xE0000002\n S3_EV 114\n"
" movl $-1,-4(%ebp)\n S3_LEAVE\n"
"s3_continue_filter:\n S3_FILTER 107, -1\n"
"s3_continue_block:\n mov -0x18(%ebp),%esp\n S3_EV 90\n S3_LEAVE\n"

// The callee has a __finally; its caller takes the exception.
"s3_callee:\n S3_ENTER s3_callee_table\n"
" movl $0,-4(%ebp)\n S3_EV 113\n S3_RAISE 0xE0000003\n S3_EV 87\n"
" movl $-1,-4(%ebp)\n S3_LEAVE\n"
"s3_callee_finally:\n S3_EV 70\n ret\n"
"_s3_caller:\n S3_ENTER s3_caller_table\n"
" movl $0,-4(%ebp)\n call s3_callee\n S3_EV 86\n"
" movl $-1,-4(%ebp)\n S3_LEAVE\n"
"s3_caller_filter:\n S3_FILTER 111, 1\n"
// The try level on entry to the block is the enclosing one (-1: '1').
"s3_caller_block:\n mov -0x18(%ebp),%esp\n S3_EV 72\n"
" mov -4(%ebp),%eax\n add $0x32,%eax\n push %eax\n"
" call _s3_ev\n add $4,%esp\n S3_LEAVE\n"

".section .rdata,\"dr\"\n .balign 4\n"
"s3_nest_table:\n"
" .long -1, s3_nest_outer_filter, s3_nest_outer\n"
" .long 0, 0, s3_nest_finally\n"
" .long 1, s3_nest_inner_filter, s3_nest_inner\n"
"s3_continue_table:\n"
" .long -1, s3_continue_filter, s3_continue_block\n"
"s3_callee_table:\n .long -1, 0, s3_callee_finally\n"
"s3_caller_table:\n .long -1, s3_caller_filter, s3_caller_block\n"
".text\n");

void s3_nest(void);
void s3_continue(void);
void s3_caller(void);

static uint32_t chain_head(void) {
  uint32_t head;
  __asm__ volatile("movl %%fs:0,%0" : "=r"(head));
  return head;
}

static void run(const char* name, const char* chain, void (*fn)(void)) {
  const uint32_t before = chain_head();
  g_n = 0;
  fn();
  g_log[g_n] = 0;
  emit_str(name, 0, g_log);
  emit(chain, 0, chain_head() == before, 1);
}

__declspec(dllimport) int __cdecl _setjmp3(uint32_t*, int, ...);

// The jmp_buf _setjmp3 fills, inside a frame of the compiler's shape whose
// try level is 7.
static void setjmp_probe(uint32_t id, int count) {
  uint32_t frame[4] = {0, 0, 0, 7};  // previous, handler, scopes, level
  uint32_t buf[16] = {0};
  frame[0] = chain_head();
  __asm__ volatile("movl %0,%%fs:0" ::"r"(frame) : "memory");
  const int result = _setjmp3(buf, count, 0x1234, 9, 0x55);
  __asm__ volatile("movl %0,%%fs:0" ::"r"(frame[0]) : "memory");
  emit("seh3_setjmp", id, (uint32_t)result, 8);
  emit("seh3_setjmp_ebp", id,
       buf[0] == (uint32_t)__builtin_frame_address(0), 1);
  emit("seh3_setjmp_stack", id, buf[4] != 0 && buf[4] < buf[0], 1);
  emit("seh3_setjmp_eip", id, buf[5] != 0, 1);
  emit("seh3_setjmp_frame", id, buf[6] == (uint32_t)frame, 1);
  emit("seh3_setjmp_level", id, buf[7], 8);
  emit("seh3_setjmp_cookie", id, buf[8], 8);
  emit("seh3_setjmp_unwind", id, buf[9], 8);
  emit("seh3_setjmp_data", id, buf[10], 8);
}

void run_seh3(void) {
  setjmp_probe(0, 0);
  setjmp_probe(1, 1);
  setjmp_probe(2, 3);
  run("seh3_nest", "seh3_nest_chain", s3_nest);
  run("seh3_continue", "seh3_continue_chain", s3_continue);
  run("seh3_unwind", "seh3_unwind_chain", s3_caller);
}
