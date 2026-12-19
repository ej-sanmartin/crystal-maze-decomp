// Probes whether this process can map memory at the fixed addresses that
// the original 32-bit PE images were linked for. Prints one line per
// address. Original code; no game data.
//
// Build (macOS arm64 default, 4 GiB __PAGEZERO):
//   clang -O1 lowmap_probe.c -o lowmap_default
// Build with a small __PAGEZERO:
//   clang -O1 lowmap_probe.c -Wl,-pagezero_size,0x1000 -o lowmap_small
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>

#ifdef _WIN32
#include <windows.h>
static void *map_fixed(uintptr_t addr, size_t len) {
  return VirtualAlloc((void *)addr, len, MEM_RESERVE | MEM_COMMIT,
                      PAGE_READWRITE);
}
static void unmap(void *p, size_t len) { (void)len; VirtualFree(p, 0, MEM_RELEASE); }
#else
#include <sys/mman.h>
// Uses the address as a hint (no MAP_FIXED) so an occupied range, such as
// this program's own image, is reported instead of being overwritten.
static void *map_fixed(uintptr_t addr, size_t len) {
  void *p = mmap((void *)addr, len, PROT_READ | PROT_WRITE,
                 MAP_ANON | MAP_PRIVATE, -1, 0);
  if (p == MAP_FAILED) return NULL;
  if ((uintptr_t)p != addr) {
    munmap(p, len);
    errno = EEXIST;
    return NULL;
  }
  return p;
}
static void unmap(void *p, size_t len) { munmap(p, len); }
#endif

int main(void) {
  // image bases from docs/NATIVE_FEASIBILITY.md
  static const struct { const char *name; uintptr_t base; size_t size; } t[] = {
    {"Maze.exe", 0x00400000u, 0x96000u},
    {"Sound.dll", 0x65400000u, 0x14000u},
    {"ObjectBundle.dll", 0x65a00000u, 0x2a000u},
    {"wdengine.dll", 0x66200000u, 0xb4000u},
    {"dx5drv.dll", 0x66a00000u, 0x9000u},
    {"dx7drv.dll", 0x66b00000u, 0x10000u},
    {"actorobject.dll", 0x66d00000u, 0x20000u},
    {"webdriver.dll", 0x67000000u, 0xb4000u},
    {"low 64 KiB (null page)", 0x00010000u, 0x1000u},
    {"first page", 0x00001000u, 0x1000u},
  };
  enum { N = sizeof t / sizeof t[0] };
  void *got[N];
  int err[N];
  // Map everything first and hold it, so libc's own allocations (stdio
  // buffers) cannot take the target ranges before the probe runs.
  for (size_t i = 0; i < N; i++) {
    errno = 0;
    got[i] = map_fixed(t[i].base, t[i].size);
    err[i] = errno;
  }
  int ok = 0;
  for (size_t i = 0; i < N; i++) {
    int good = got[i] && (uintptr_t)got[i] == t[i].base;
    if (good) { memset(got[i], 0xAB, t[i].size); ok++; }
    printf("%-24s 0x%08lx %-5s%s%s\n", t[i].name, (unsigned long)t[i].base,
           good ? "OK" : "FAIL", good ? "" : " errno=",
           good ? "" : strerror(err[i]));
  }
  printf("%d/%zu mapped\n", ok, (size_t)N);
  return 0;
}
