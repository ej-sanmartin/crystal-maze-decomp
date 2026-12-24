// Fixture group "turn" (native-only; tools/recomp/failcases.py): with
// GameConfig::one_guest_thread guest threads do not run at the same time,
// and a thread that polls memory without calling anything still ends.
// Original code.
#include "../recomp_fixtures/rt.h"

#define IMPORT __declspec(dllimport)
IMPORT void* WINAPI_ CreateThread(void*, DWORD_, DWORD_ (WINAPI_*)(void*),
                                  void*, DWORD_, DWORD_*);
IMPORT DWORD_ WINAPI_ WaitForSingleObject(void*, DWORD_);
IMPORT int WINAPI_ CloseHandle(void*);
IMPORT void WINAPI_ Sleep(DWORD_);

enum { kThreads = 3, kRounds = 300, kSpin = 50000 };

static volatile long g_inside;   // threads between Sleeps
static volatile long g_overlaps;  // rounds that saw another one there
static volatile long g_flag;

static DWORD_ WINAPI_ work(void* unused) {
  (void)unused;
  for (int round = 0; round < kRounds; round++) {
    const long others = __sync_fetch_and_add(&g_inside, 1);
    for (volatile int i = 0; i < kSpin; i++) {}
    if (others) __sync_fetch_and_add(&g_overlaps, 1);
    __sync_fetch_and_sub(&g_inside, 1);
    Sleep(0);
  }
  return 0;
}

static DWORD_ WINAPI_ raise_flag(void* unused) {
  (void)unused;
  g_flag = 1;
  return 0;
}

void run_turn(void) {
  void* threads[kThreads];
  for (int i = 0; i < kThreads; i++)
    threads[i] = CreateThread(0, 0, work, 0, 0, 0);
  for (int i = 0; i < kThreads; i++) {
    WaitForSingleObject(threads[i], 0xFFFFFFFF);
    CloseHandle(threads[i]);
  }
  emit("turn_overlapped", 0, g_overlaps != 0, 1);
  void* setter = CreateThread(0, 0, raise_flag, 0, 0, 0);
  while (!g_flag) {}  // no calls: the soft turn must let the setter run
  emit("turn_polled", 0, 1, 1);
  WaitForSingleObject(setter, 0xFFFFFFFF);
  CloseHandle(setter);
}
