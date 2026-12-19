// synth_io.dll: file I/O, line-oriented config persistence with callbacks
// into the host, a software exception source and a tone generator.
// Original code.
#include "rt.h"
#include "synth.h"

#define EXPORT __attribute__((dllexport, noinline, used))
__declspec(dllimport) void* WINAPI_ CreateFileA(const char*, DWORD_, DWORD_, void*, DWORD_, DWORD_, void*);
__declspec(dllimport) int WINAPI_ ReadFile(void*, void*, DWORD_, DWORD_*, void*);
__declspec(dllimport) int WINAPI_ CloseHandle(void*);
__declspec(dllimport) DWORD_ WINAPI_ GetFileSize(void*, DWORD_*);
__declspec(dllimport) int WINAPI_ DeleteFileA(const char*);
#define GENERIC_READ_ 0x80000000u
#define GENERIC_WRITE_ 0x40000000u
#define CREATE_ALWAYS_ 2
#define OPEN_EXISTING_ 3
#define INVALID_ ((void*)-1)

static double dsin(double x) { double r; __asm__("fsin" : "=t"(r) : "0"(x)); return r; }

static char* put_str(char* p, const char* s) { while (*s) *p++ = *s++; return p; }
static char* put_u32(char* p, uint32_t v) {
  char t[10];
  int n = 0;
  do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v);
  while (n) *p++ = t[--n];
  return p;
}

// Writes "key=value" lines for `c`; returns bytes written or -1.
EXPORT int32_t io_save_config(const char* path, const SynthConfig* c) {
  char buf[128], *p = buf;
  p = put_str(p, "width="); p = put_u32(p, c->width); p = put_str(p, "\r\n");
  p = put_str(p, "height="); p = put_u32(p, c->height); p = put_str(p, "\r\n");
  p = put_str(p, "volume="); p = put_u32(p, c->volume); p = put_str(p, "\r\n");
  p = put_str(p, "name="); p = put_str(p, c->name); p = put_str(p, "\r\n");
  void* h = CreateFileA(path, GENERIC_WRITE_, 0, 0, CREATE_ALWAYS_, 0x80, 0);
  if (h == INVALID_) return -1;
  DWORD_ w = 0;
  int ok = WriteFile(h, buf, (DWORD_)(p - buf), &w, 0);
  CloseHandle(h);
  return ok ? (int32_t)w : -1;
}
// Calls cb(line, user) for each line of the file (CR/LF stripped); returns
// the number of lines, or -1 if the file cannot be read.
EXPORT int32_t io_for_each_line(const char* path, line_cb cb, void* user) {
  void* h = CreateFileA(path, GENERIC_READ_, 1, 0, OPEN_EXISTING_, 0x80, 0);
  if (h == INVALID_) return -1;
  char buf[512], line[128];
  DWORD_ n = 0;
  ReadFile(h, buf, sizeof buf, &n, 0);
  CloseHandle(h);
  int lines = 0;
  uint32_t len = 0;
  for (DWORD_ i = 0; i < n; i++) {
    if (buf[i] == '\n') {
      line[len] = 0;
      cb(line, user);
      lines++;
      len = 0;
    } else if (buf[i] != '\r' && len < sizeof line - 1) {
      line[len++] = buf[i];
    }
  }
  return lines;
}
EXPORT int32_t io_file_size(const char* path) {
  void* h = CreateFileA(path, GENERIC_READ_, 1, 0, OPEN_EXISTING_, 0x80, 0);
  if (h == INVALID_) return -1;
  DWORD_ s = GetFileSize(h, 0);
  CloseHandle(h);
  return (int32_t)s;
}
EXPORT int32_t io_delete(const char* path) { return DeleteFileA(path); }
// Raises a continuable software exception with one parameter.
EXPORT void io_raise(uint32_t value) {
  uint32_t args[1] = {value};
  RaiseException(SYNTH_EXC_CODE, 0, 1, args);
}
// 16-bit mono sine, amplitude 8000.
EXPORT void io_gen_tone(int16_t* out, uint32_t n, double freq, double rate) {
  for (uint32_t i = 0; i < n; i++) {
    double v = 8000.0 * dsin(6.283185307179586 * freq * (double)i / rate);
    int32_t q;
    __asm__("fistpl %0" : "=m"(q) : "t"(v) : "st");
    out[i] = (int16_t)q;
  }
}
int WINAPI_ mod_entry(void* h, uint32_t reason, void* r) { (void)h; (void)reason; (void)r; return 1; }
