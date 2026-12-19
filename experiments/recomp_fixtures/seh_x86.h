// x86 SEH primitives shared by the fixtures and the synthetic app: the
// fs:[0] frame chain, an MSVC-style unwind-and-resume, and the single
// `resume_to` jump the lifter must be told about (manifest `resume`).
// Original code; include once per executable, define resume_to once.
#ifndef SEH_X86_H_
#define SEH_X86_H_
#include "rt.h"

typedef struct {  // EXCEPTION_RECORD
  uint32_t code, flags;
  void* next;
  void* address;
  uint32_t nparams, info[15];
} exrec;
typedef struct frame {  // EXCEPTION_REGISTRATION + saved state
  struct frame* prev;
  void* handler;
  uint32_t ebp, esp;
  void* resume;
} frame;


static inline frame* fs0(void) {
  frame* p;
  __asm__ volatile("movl %%fs:0,%0" : "=r"(p));
  return p;
}
static inline void set_fs0(frame* p) { __asm__ volatile("movl %0,%%fs:0" : : "r"(p) : "memory"); }
// Registers a frame owned by the caller (always inlined: ebp/esp are the
// caller's, as in MSVC's prolog).
static inline __attribute__((always_inline)) void install(frame* f, void* handler, void* resume) {
  f->prev = fs0();
  f->handler = handler;
  f->resume = resume;
  __asm__ volatile("movl %%ebp,%0; movl %%esp,%1" : "=m"(f->ebp), "=m"(f->esp));
  set_fs0(f);
}
// Defined once per executable (see build.py: its address is the manifest's
// `resume` site).
__attribute__((dllexport)) void resume_to(void);

// Unwinds to frame `f` (RtlUnwind, as the CRT's __global_unwind2: TargetIp
// is the address after the call), then continues at f->resume with the
// frame's esp/ebp restored. Does not return.
static inline __attribute__((always_inline)) void seh_unwind_resume(
    exrec* er, frame* f) {
  uint32_t d0, d1, d2;
  __asm__ volatile("pushl $0; pushl %4; pushl $1f; pushl %3; call _RtlUnwind@16; 1:"
                   : "=&a"(d0), "=&c"(d1), "=&d"(d2) : "r"(f), "r"(er) : "memory", "cc");
  __asm__ volatile("movl %%eax,%%esp; movl %%ecx,%%ebp; movl %%edx,%%eax; jmp _resume_to"
                   : : "a"(f->esp), "c"(f->ebp), "d"(f->resume));
}
#endif  // SEH_X86_H_
