// Building blocks for hand-written 32-bit MSVC C++ exception handling
// fixtures: the EH metadata structures and assembler macros for functions
// shaped like MSVC's output (frame {prev, handler, state, saved ebp} with
// EBP = frame + 0xC, ESP saved at frame - 4). Original code; included by
// grp_cxx.c (exe) and cxx_mod.c (DLL).
#ifndef CXX_X86_H_
#define CXX_X86_H_
#include "rt.h"

typedef struct { const void* vt; const void* spare; char name[16]; } CxxTd;
typedef struct {  // CatchableType
  uint32_t props;
  const CxxTd* type;
  int32_t mdisp, pdisp, vdisp;
  uint32_t size;
  const void* copy;
} CxxCt;
typedef struct { uint32_t n; const CxxCt* ct[3]; } CxxCta;
typedef struct {  // ThrowInfo
  uint32_t attrs;
  const void* dtor;
  const void* fwd;
  const CxxCta* cta;
} CxxTi;
typedef struct {  // HandlerType
  uint32_t adj;
  const CxxTd* type;
  int32_t disp;
  const void* addr;
} CxxHt;
typedef struct { int32_t lo, hi, chi; uint32_t n; const CxxHt* h; } CxxTry;
typedef struct { int32_t to; const void* action; } CxxUw;
typedef struct {  // FuncInfo (magic 0x19930520, 21 and 22 layouts)
  uint32_t magic, max;
  const CxxUw* uw;
  uint32_t ntry;
  const CxxTry* tr;
  uint32_t nip;
  const void* ip;
  const void* es;
  uint32_t flags;
} CxxFi;

void __attribute__((stdcall)) _CxxThrowException(void*, const void*);
void ev(int ch, int v);  // appends "<ch><hex v> " to the event log

// Assembler macros (GNU as syntax, AT&T operand order).
//   CXX_FN name, handler : prologue (saves ebx/esi/edi like MSVC's);
//                          locals live at ebp-0x14 and below
//   CXX_RET              : epilogue (unregisters the frame)
//   CXX_EV ch, value     : ev(ch, value)
//   CXX_DTOR name, slot  : unwind funclet logging 'D' and the slot's value
//   CXX_EH name, fi      : the __ehhandler stub of a function
#define CXX_ASM_MACROS                                          \
  ".macro CXX_FN name, handler\n"                               \
  "\\name:\n"                                                   \
  " push %ebp\n mov %esp,%ebp\n push $-1\n push $\\handler\n"   \
  " mov %fs:0,%eax\n push %eax\n mov %esp,%fs:0\n"              \
  " sub $0x40,%esp\n push %ebx\n push %esi\n push %edi\n"          \
  " mov %esp,-0x10(%ebp)\n"                                      \
  ".endm\n"                                                     \
  ".macro CXX_RET\n"                                            \
  " mov -0x10(%ebp),%esp\n pop %edi\n pop %esi\n pop %ebx\n"    \
  " mov -0xC(%ebp),%ecx\n mov %ecx,%fs:0\n mov %ebp,%esp\n"     \
  " pop %ebp\n ret\n"                                           \
  ".endm\n"                                                     \
  ".macro CXX_EV ch, value\n"                                   \
  " push \\value\n push $\\ch\n call _ev\n add $8,%esp\n"       \
  ".endm\n"                                                     \
  ".macro CXX_DTOR name, slot\n"                                \
  "\\name:\n CXX_EV 68, \\slot(%ebp)\n ret\n"                   \
  ".endm\n"                                                     \
  ".macro CXX_EH name, fi\n"                                    \
  "\\name:\n mov $\\fi,%eax\n jmp *__imp____CxxFrameHandler\n"  \
  ".endm\n"

#endif  // CXX_X86_H_
