// Persistent logging and crash reports. Original code.
#include "app_log.h"

#include <dirent.h>
#include <dlfcn.h>
#include <execinfo.h>
#include <fcntl.h>
#include <mach-o/dyld.h>
#include <pthread.h>
#include <signal.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <exception>
#include <mutex>
#include <thread>
#include <vector>

#include "runtime/diag.h"
#include "runtime/runtime.h"

namespace cmr {
namespace {

const auto g_start = std::chrono::steady_clock::now();
std::string g_dir, g_path;
int g_fd = -1;       // the log, append-only: every writer goes through it
int g_read_fd = -1;  // the same file, read by the mirror
int g_term_fd = -1;  // the terminal the app was started from (or -1)
off_t g_shown = 0;   // bytes of the log already mirrored
std::mutex g_mirror_mu;
CrashInfo g_info;
std::atomic<bool> g_crashing{false};

void MakeDir(const std::string& path) {
  for (size_t i = 1; i <= path.size(); i++)
    if (i == path.size() || path[i] == '/') mkdir(path.substr(0, i).c_str(), 0755);
}

// Deletes all but the newest `keep` "cmr-native-*.log" files of `dir`.
void Prune(const std::string& dir, size_t keep) {
  std::vector<std::string> names;
  if (DIR* d = opendir(dir.c_str())) {
    while (dirent* e = readdir(d)) {
      std::string n = e->d_name;
      if (n.rfind("cmr-native-", 0) == 0 && n.size() > 4 &&
          n.compare(n.size() - 4, 4, ".log") == 0)
        names.push_back(n);
    }
    closedir(d);
  }
  std::sort(names.begin(), names.end());
  for (size_t i = 0; i + keep < names.size(); i++)
    unlink((dir + "/" + names[i]).c_str());
}

// True if fd is /dev/null (a Finder launch): nothing to mirror to.
bool IsDevNull(int fd) {
  struct stat a, b;
  return fstat(fd, &a) == 0 && stat("/dev/null", &b) == 0 && a.st_rdev == b.st_rdev &&
         S_ISCHR(a.st_mode);
}

void MirrorOnce() {
  if (g_term_fd < 0 || g_read_fd < 0) return;
  char buf[8192];
  for (;;) {
    ssize_t n = pread(g_read_fd, buf, sizeof buf, g_shown);
    if (n <= 0) return;
    g_shown += n;
    for (ssize_t off = 0; off < n;) {
      ssize_t w = write(g_term_fd, buf + off, size_t(n - off));
      if (w <= 0) break;
      off += w;
    }
  }
}

void MirrorThread() {
  for (;;) {
    {
      std::lock_guard<std::mutex> l(g_mirror_mu);
      MirrorOnce();
    }
    usleep(40000);
  }
}

// Async-signal-tolerant enough for a dying process: no allocation after
// the first call beyond what dprintf and backtrace do.
void Fatal(int sig) {
  char reason[64];
  std::snprintf(reason, sizeof reason, "signal %d (%s)", sig, strsignal(sig));
  WriteCrashReport("signal", reason);
  LogFlush();
  signal(sig, SIG_DFL);
  raise(sig);
}

void OnTerminate() {
  std::string what = "uncaught C++ exception";
  try {
    if (auto p = std::current_exception()) std::rethrow_exception(p);
  } catch (const std::exception& e) {
    what += std::string(": ") + e.what();
  } catch (...) {
  }
  WriteCrashReport("terminate", what.c_str());
  LogFlush();
  signal(SIGABRT, SIG_DFL);
  abort();
}

void OnRuntimeCrash(const char* what) {
  WriteCrashReport("host-fault", what);
  LogFlush();
}

// Writes the words on the guest stack of `th` that point into a guest
// image to fd: the likely return addresses, innermost first.
void WriteGuestStack(int fd, const recomp::Thread& th) {
  const uint64_t esp = th.ctx.esp;
  if (!recomp::g_proc || esp < th.stack_lo || esp >= th.stack_hi) return;
  const auto in = [](const recomp::PeImage& m, uint32_t va) {
    return va - m.image_base < m.image_size;
  };
  const uint64_t end = std::min<uint64_t>(th.stack_hi, esp + 0x2000);
  dprintf(fd, "guest stack code addresses:");
  int left = 48;
  for (uint64_t at = esp; at + 4 <= end && left > 0; at += 4) {
    const uint32_t va = recomp::Rd32(at);
    bool code = in(recomp::g_proc->img, va);
    for (const recomp::Module& m : recomp::g_proc->modules)
      code = code || in(m.img, va);
    if (code && left--) dprintf(fd, " %08x", va);
  }
  dprintf(fd, "\n");
}

}  // namespace

double Uptime() {
  return std::chrono::duration<double>(std::chrono::steady_clock::now() - g_start).count();
}

const std::string& LogPath() { return g_path; }
const std::string& LogDir() { return g_dir; }

bool LogOpen(const std::string& dir, bool raw) {
  g_dir = dir;
  MakeDir(dir);
  std::time_t t = std::time(nullptr);
  char stamp[32];
  std::strftime(stamp, sizeof stamp, "%Y%m%d-%H%M%S", std::localtime(&t));
  g_path = dir + "/cmr-native-" + stamp + "-" + std::to_string(getpid()) + ".log";
  g_fd = open(g_path.c_str(), O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0644);
  if (g_fd < 0) return false;
  Prune(dir, 20);
  const std::string latest = dir + "/latest.log";
  unlink(latest.c_str());
  (void)!symlink(g_path.c_str(), latest.c_str());
  if (raw) return true;
  g_read_fd = open(g_path.c_str(), O_RDONLY | O_CLOEXEC);
  int term = dup(2);
  if (term >= 0 && !IsDevNull(term)) g_term_fd = term;
  fflush(stdout);
  dup2(g_fd, 1);
  dup2(g_fd, 2);
  if (g_term_fd >= 0) std::thread(MirrorThread).detach();
  return true;
}

void Logf(const char* fmt, ...) {
  if (g_fd < 0) return;
  char msg[1536];
  va_list ap;
  va_start(ap, fmt);
  std::vsnprintf(msg, sizeof msg, fmt, ap);
  va_end(ap);
  char line[1600];
  int n = std::snprintf(line, sizeof line, "[+%.3f] %s\n", Uptime(), msg);
  (void)!write(g_fd, line, size_t(std::min<int>(n, sizeof line - 1)));
}

void LogFlush() {
  if (g_term_fd < 0) return;
  std::unique_lock<std::mutex> l(g_mirror_mu, std::try_to_lock);
  if (l.owns_lock()) MirrorOnce();
}

std::string WriteCrashReport(const char* kind, const char* reason) {
  if (g_crashing.exchange(true)) return {};  // a crash inside the report
  std::string dir = (g_dir.empty() ? std::string("/tmp") : g_dir) + "/crashes";
  MakeDir(dir);
  char name[96];
  std::snprintf(name, sizeof name, "/crash-%ld-%d.txt", long(std::time(nullptr)),
                int(getpid()));
  const std::string path = dir + name;
  int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
  if (fd < 0) return {};
  dprintf(fd, "CMR Native crash report\nkind: %s\nreason: %s\nbuild: %s\n", kind, reason,
          g_info.build.c_str());
  dprintf(fd, "pid: %d\nuptime: %.3f s\nlast stage: %s\nlog: %s\n", int(getpid()),
          Uptime(), g_info.last_stage ? g_info.last_stage() : "?", g_path.c_str());
  if (g_info.failure) {
    const std::string f = g_info.failure();
    if (!f.empty()) dprintf(fd, "failure record:\n%s", f.c_str());
  }
  if (recomp::Thread* th = recomp::CurrentThread()) {
    const recomp::Ctx& c = th->ctx;
    if (recomp::g_proc && recomp::g_proc->x64)
      dprintf(fd, "guest: rax=%016llx rsp=%016llx\n", (unsigned long long)c.rax,
              (unsigned long long)c.rsp);
    else
      dprintf(fd,
              "guest: eax=%08x ecx=%08x edx=%08x ebx=%08x esp=%08x ebp=%08x "
              "esi=%08x edi=%08x\n",
              c.eax, c.ecx, c.edx, c.ebx, c.esp, c.ebp, c.esi, c.edi);
    if (c.fault_eip) dprintf(fd, "guest: last fault eip=%08x (--track-eip)\n", c.fault_eip);
    if (!recomp::g_proc || !recomp::g_proc->x64) WriteGuestStack(fd, *th);
  }
  dprintf(fd, "frames (index address image-base image symbol+offset):\n");
  void* frames[64];
  int n = backtrace(frames, 64);
  for (int i = 0; i < n; i++) {
    Dl_info di{};
    if (dladdr(frames[i], &di) && di.dli_fname)
      dprintf(fd, "  %d 0x%llx 0x%llx %s %s+%lld\n", i, (unsigned long long)frames[i],
              (unsigned long long)di.dli_fbase, di.dli_fname,
              di.dli_sname ? di.dli_sname : "?",
              (long long)((char*)frames[i] - (char*)(di.dli_saddr ? di.dli_saddr : frames[i])));
    else
      dprintf(fd, "  %d 0x%llx\n", i, (unsigned long long)frames[i]);
  }
  dprintf(fd, "images (header address, path):\n");
  for (uint32_t i = 0; i < _dyld_image_count(); i++)
    dprintf(fd, "  0x%llx %s\n", (unsigned long long)_dyld_get_image_header(i),
            _dyld_get_image_name(i));
  close(fd);
  Logf("crash report: %s (%s: %s)", path.c_str(), kind, reason);
  if (g_info.on_crash) g_info.on_crash(reason);
  return path;
}

void InstallCrashHandlers(const CrashInfo& info) {
  g_info = info;
  static char altstack[1 << 16];
  stack_t ss{};
  ss.ss_sp = altstack;
  ss.ss_size = sizeof altstack;
  sigaltstack(&ss, nullptr);
  struct sigaction sa{};
  sa.sa_handler = Fatal;
  sa.sa_flags = SA_ONSTACK | SA_RESETHAND;
  for (int sig : {SIGABRT, SIGILL, SIGFPE, SIGTRAP}) sigaction(sig, &sa, nullptr);
  std::set_terminate(OnTerminate);
  recomp::diag::g_crash_hook = OnRuntimeCrash;
}

}  // namespace cmr
