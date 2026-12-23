// Fixture group "sync": events, waits, threads and the UI/render-thread
// patterns of a Win32 game: SendMessage from another thread (delivered on
// the window's thread, the sender blocked until it pumps), PostMessage,
// a render thread waiting on an event the UI thread sets from its window
// procedure, and a thread left waiting forever at process exit. Records
// are diffed against Wine's. Original code.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include "../recomp_synth/emit.h"

#define WM_SENDN (WM_USER + 1)
#define WM_POSTN (WM_USER + 2)
#define WM_EVENTN (WM_USER + 3)

static volatile LONG g_delivered, g_posted, g_proc_tid, g_after_send;
static HANDLE g_ui_event, g_render_done, g_posts_done;

static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  switch (m) {
    case WM_SENDN:
      g_proc_tid = (LONG)GetCurrentThreadId();
      InterlockedIncrement(&g_delivered);
      return (LRESULT)(w * 100 + l);
    case WM_POSTN:
      if (InterlockedIncrement(&g_posted) == 3) SetEvent(g_posts_done);
      return 0;
    case WM_EVENTN:
      SetEvent(g_ui_event);
      return 0;
  }
  return DefWindowProcA(h, m, w, l);
}

static HWND g_wnd;
static volatile LONG g_send_result, g_wait_result, g_blocked_done;

// Sends, posts and waits as a render thread does.
static DWORD WINAPI render_thread(void* arg) {
  (void)arg;
  g_send_result = (LONG)SendMessageA(g_wnd, WM_SENDN, 5, 6);
  g_after_send = g_delivered;
  for (int i = 0; i < 3; i++) PostMessageA(g_wnd, WM_POSTN, 0, 0);
  PostMessageA(g_wnd, WM_EVENTN, 0, 0);
  g_wait_result = (LONG)WaitForSingleObject(g_ui_event, 10000);
  SetEvent(g_render_done);
  return 7;
}

// Sends once; the caller has not pumped yet.
static DWORD WINAPI blocked_sender(void* arg) {
  (void)arg;
  SendMessageA(g_wnd, WM_SENDN, 1, 2);
  g_blocked_done = 1;
  return 0;
}

static void pump_until(HANDLE h, DWORD ms) {
  MSG msg;
  for (;;) {
    DWORD r = MsgWaitForMultipleObjects(1, &h, FALSE, ms, QS_ALLINPUT);
    while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE)) DispatchMessageA(&msg);
    if (r != WAIT_OBJECT_0 + 1) return;
  }
}

static volatile LONG g_timed_ok, g_timed_error, g_timed_value;

// Sends with a time limit to a window whose thread is not pumping.
static DWORD WINAPI timed_sender(void* arg) {
  DWORD_PTR out = 0xAAAA;
  SetLastError(0);
  g_timed_ok = SendMessageTimeoutA(g_wnd, WM_SENDN, 1, 2, (UINT)(UINT_PTR)arg,
                                   100, &out) != 0;
  g_timed_error = (LONG)GetLastError();
  g_timed_value = (LONG)out;
  return 0;
}

// A limited send gives up on a busy window, and the message is not delivered
// later; it succeeds when the window pumps.
static void run_send_timeout(void) {
  static const UINT flags[] = {SMTO_NORMAL, SMTO_BLOCK, SMTO_ABORTIFHUNG};
  DWORD tid;
  for (unsigned i = 0; i < 3; i++) {
    g_delivered = 0;
    HANDLE t = CreateThread(0, 0, timed_sender, (void*)(UINT_PTR)flags[i], 0,
                            &tid);
    const DWORD waited = WaitForSingleObject(t, 3000);  // no pumping
    emit("sync_timeout_returned", i, waited, 8);
    emit("sync_timeout_ok", i, g_timed_ok, 8);
    emit("sync_timeout_error", i, g_timed_error, 8);
    MSG msg;
    while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE)) DispatchMessageA(&msg);
    emit("sync_timeout_delivered", i, g_delivered, 8);
    CloseHandle(t);
  }
  HANDLE t = CreateThread(0, 0, timed_sender, 0, 0, &tid);
  pump_until(t, 3000);
  emit("sync_timeout_pumped_ok", 0, g_timed_ok, 8);
  emit("sync_timeout_pumped_value", 0, (uint32_t)g_timed_value, 8);
  CloseHandle(t);
  g_delivered = 0;
}

static DWORD WINAPI exit_waiter(void* arg) {
  WaitForSingleObject((HANDLE)arg, INFINITE);  // never signalled
  return 0;
}

static DWORD WINAPI set_after(void* arg) {
  Sleep(20);
  SetEvent((HANDLE)arg);
  return 0;
}

// A critical section has a DebugInfo block that points back at it, and
// the section works after the block is written to (Wine's DLLs name each
// lock in Spare[0]). What DeleteCriticalSection leaves in the field is not
// specified, so it is not recorded.
static void run_critsect(void) {
  CRITICAL_SECTION cs;
  InitializeCriticalSection(&cs);
  PRTL_CRITICAL_SECTION_DEBUG dbg = cs.DebugInfo;
  emit("sync_cs_debuginfo", 0, dbg != 0, 2);
  emit("sync_cs_debuginfo_backptr", 0, dbg && dbg->CriticalSection == &cs, 2);
  if (dbg) ((DWORD*)dbg)[6] = 0x1234;  // Spare[0], offset 0x18
  EnterCriticalSection(&cs);
  emit("sync_cs_enter_recursion", 0, cs.RecursionCount, 8);
  LeaveCriticalSection(&cs);
  emit("sync_cs_free", 0, cs.LockCount, 8);
  DeleteCriticalSection(&cs);
}

static void run_events(void) {
  HANDLE manual = CreateEventA(0, TRUE, FALSE, 0), autoev = CreateEventA(0, FALSE, TRUE, 0);
  emit("sync_wait_unsignalled", 0, WaitForSingleObject(manual, 0), 8);
  SetEvent(manual);
  emit("sync_wait_manual_1", 0, WaitForSingleObject(manual, 0), 8);
  emit("sync_wait_manual_2", 0, WaitForSingleObject(manual, 0), 8);
  ResetEvent(manual);
  emit("sync_wait_after_reset", 0, WaitForSingleObject(manual, 0), 8);
  emit("sync_auto_first", 0, WaitForSingleObject(autoev, 0), 8);
  emit("sync_auto_second", 0, WaitForSingleObject(autoev, 0), 8);
  HANDLE two[2] = {manual, autoev};
  SetEvent(autoev);
  emit("sync_multi_any", 0, WaitForMultipleObjects(2, two, FALSE, 0), 8);
  emit("sync_multi_all_pending", 0, WaitForMultipleObjects(2, two, TRUE, 0), 8);
  SetEvent(manual);
  SetEvent(autoev);
  emit("sync_multi_all", 0, WaitForMultipleObjects(2, two, TRUE, 0), 8);
  SetEvent(autoev);
  emit("sync_multi_ex", 0, WaitForMultipleObjectsEx(2, two, FALSE, 0, TRUE), 8);
  SetLastError(0);
  emit("sync_multi_none", 0, WaitForMultipleObjects(0, two, FALSE, 0), 8);
  emit("sync_multi_none_error", 0, GetLastError(), 8);
  SetLastError(0);
  emit("sync_multi_over", 0,
       WaitForMultipleObjectsEx(65, two, FALSE, 0, FALSE), 8);
  emit("sync_multi_over_error", 0, GetLastError(), 8);
  emit("sync_wait_bad_handle", 0, WaitForSingleObject((HANDLE)0x7777, 0), 8);
  HANDLE sem = CreateSemaphoreA(0, 1, 2, 0);
  LONG prev = -1;
  emit("sync_sem_release", 0, ReleaseSemaphore(sem, 1, &prev) | (uint64_t)prev << 8, 16);
  emit("sync_sem_overflow", 0, ReleaseSemaphore(sem, 1, &prev), 8);

  HANDLE late = CreateEventA(0, TRUE, FALSE, 0);
  DWORD tid;
  HANDLE th = CreateThread(0, 0, set_after, late, 0, &tid);
  emit("sync_wait_thread_event", 0, WaitForSingleObject(late, 10000), 8);
  emit("sync_thread_join", 0, WaitForSingleObject(th, 10000), 8);
  DWORD code = 0;
  emit("sync_thread_exit_code", 0, GetExitCodeThread(th, &code) | (uint64_t)code << 8, 16);
}

// The multimedia timer's limits, as an engine asks before using it.
static void timer_caps(void) {
  TIMECAPS caps = {0xAAAA, 0xAAAA};
  emit("sync_timecaps", 0, timeGetDevCaps(&caps, sizeof caps), 8);
  emit("sync_timecaps_min", 0, caps.wPeriodMin, 8);
  emit("sync_timecaps_max", 0, caps.wPeriodMax, 8);
  emit("sync_timecaps_short", 0, timeGetDevCaps(&caps, sizeof caps - 1), 8);
  emit("sync_timecaps_null", 0, timeGetDevCaps(0, sizeof caps), 8);
  emit("sync_timecaps_begin", 0, timeBeginPeriod(caps.wPeriodMin), 8);
  emit("sync_timecaps_end", 0, timeEndPeriod(caps.wPeriodMin), 8);
}

void run_sync(void) {
  timer_caps();
  run_critsect();
  run_events();

  WNDCLASSA wc;
  for (unsigned i = 0; i < sizeof wc; i++) ((char*)&wc)[i] = 0;
  wc.lpfnWndProc = WndProc;
  wc.hInstance = GetModuleHandleA(0);
  wc.lpszClassName = "SyncWnd";
  RegisterClassA(&wc);
  g_wnd = CreateWindowExA(0, "SyncWnd", "sync", WS_OVERLAPPEDWINDOW, 0, 0, 200, 150, 0, 0,
                          wc.hInstance, 0);
  g_ui_event = CreateEventA(0, FALSE, FALSE, 0);
  g_render_done = CreateEventA(0, TRUE, FALSE, 0);
  g_posts_done = CreateEventA(0, TRUE, FALSE, 0);
  const LONG ui_tid = (LONG)GetCurrentThreadId();

  emit("sync_send_same_thread", 0, (uint64_t)SendMessageA(g_wnd, WM_SENDN, 2, 3), 8);
  emit("sync_send_same_thread_tid", 0, g_proc_tid == ui_tid, 1);
  g_delivered = 0;

  // A sender blocks until the window's thread pumps messages.
  DWORD tid;
  HANDLE bs = CreateThread(0, 0, blocked_sender, 0, 0, &tid);
  Sleep(200);
  emit("sync_send_blocks", 0, g_blocked_done == 0 && g_delivered == 0, 1);
  pump_until(bs, 10000);
  emit("sync_send_delivered", 0, g_blocked_done == 1 && g_delivered == 1, 1);
  emit("sync_send_on_ui_thread", 0, g_proc_tid == ui_tid, 1);
  g_delivered = 0;
  run_send_timeout();

  HANDLE rt = CreateThread(0, 0, render_thread, 0, 0, &tid);
  pump_until(g_render_done, 10000);
  emit("sync_render_wait", 0, WaitForSingleObject(g_render_done, 0), 8);
  emit("sync_render_send_result", 0, (uint32_t)g_send_result, 8);
  emit("sync_render_send_delivered_first", 0, g_after_send == 1, 1);
  emit("sync_render_send_on_ui_thread", 0, g_proc_tid == ui_tid, 1);
  emit("sync_render_posts", 0, g_posted, 8);
  emit("sync_render_event_wait", 0, (uint32_t)g_wait_result, 8);
  emit("sync_render_thread_end", 0, WaitForSingleObject(rt, 10000), 8);

  DestroyWindow(g_wnd);
  emit("sync_send_to_destroyed", 0, (uint32_t)SendMessageA(g_wnd, WM_SENDN, 1, 1), 8);
  // A thread waiting forever must not keep the process from exiting
  // (interop_start ends with ExitProcess).
  CreateThread(0, 0, exit_waiter, CreateEventA(0, TRUE, FALSE, 0), 0, &tid);
  Sleep(50);
  emit("sync_exit_with_waiter", 0, 1, 1);
}
