// Finds the lowest free address ranges a POSIX process can map with
// MAP_FIXED, in 1 MiB steps up to 1 GiB. Original code; no game data.
//
// Build (x86_64 under Rosetta, small __PAGEZERO):
//   clang -arch x86_64 -O1 lowmap_scan.c -Wl,-pagezero_size,0x1000 -o scan
// Prints whether 0x400000 (the Maze.exe image base) is mappable and the
// first free runs.
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>

int main(void) {
  uintptr_t run = 0;
  int in_run = 0, shown = 0;
  for (uintptr_t a = 0x100000; a <= 0x40000000 && shown < 8; a += 0x100000) {
    errno = 0;
    void* p = mmap((void*)a, 0x100000, PROT_READ | PROT_WRITE,
                   MAP_ANON | MAP_PRIVATE | MAP_FIXED, -1, 0);
    int ok = p != MAP_FAILED && (uintptr_t)p == a;
    if (a == 0x400000) {
      printf("probe 0x400000: %s%s%s\n", ok ? "ok" : "fail",
             ok ? "" : " ", ok ? "" : strerror(errno));
    }
    if (ok && !in_run) {
      run = a;
      in_run = 1;
    }
    if (!ok && in_run) {
      printf("free 0x%lx-0x%lx\n", (unsigned long)run, (unsigned long)a);
      in_run = 0;
      shown++;
    }
  }
  if (in_run) printf("free 0x%lx-...\n", (unsigned long)run);
  return 0;
}
