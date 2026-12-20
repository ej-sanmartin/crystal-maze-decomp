// Fixture group "crt" (part 1): msvcrt memory ownership, character
// classes, rand, strtok, qsort and file streams, resolved with
// GetProcAddress and compared against Wine's msvcrt. Original code.
#include "rt.h"

void run_crt_init(void);  // grp_crt_init.c
void run_crt_math(void);  // grp_crt_math.c
void run_crt_stdio(void);  // grp_crt_stdio.c
void run_crt_misc(void);  // grp_crt_misc.c

__declspec(dllimport) DWORD_ WINAPI_ GetTempPathA(DWORD_, char*);
__declspec(dllimport) int WINAPI_ DeleteFileA(const char*);

typedef void* (*alloc_fn)(uint32_t);
typedef void* (*calloc_fn)(uint32_t, uint32_t);
typedef void* (*realloc_fn)(void*, uint32_t);
typedef void (*free_fn)(void*);
typedef int (*int1_fn)(int);
typedef int (*vcmp_fn)(const void*, const void*);

static void* sym(void* mod, const char* name) { return GetProcAddress(mod, name); }

static void scopy(char* d, const char* s) {
  while ((*d++ = *s++)) {}
}

static uint32_t off(const char* base, const char* p) {
  return p ? (uint32_t)(p - base) : 0xFFFFFFFFu;
}

// ---- memory ownership --------------------------------------------------------

static void crt_memory(void* m) {
  alloc_fn malloc_ = (alloc_fn)sym(m, "malloc");
  calloc_fn calloc_ = (calloc_fn)sym(m, "calloc");
  realloc_fn realloc_ = (realloc_fn)sym(m, "realloc");
  free_fn free_ = (free_fn)sym(m, "free");
  unsigned char* p = (unsigned char*)malloc_(16);
  emit("crt_malloc", 0, p != 0, 2);
  for (int i = 0; i < 16; i++) p[i] = (unsigned char)(i * 3);
  emit("crt_malloc_use", 0, fnv(p, 16), 16);
  void* z = malloc_(0);
  emit("crt_malloc_zero", 0, z != 0, 2);
  free_(z);
  unsigned char* c = (unsigned char*)calloc_(4, 4);
  emit("crt_calloc_zeroed", 0, fnv(c, 16), 16);
  emit("crt_calloc_huge", 0, calloc_(0x80000000u, 4) == 0, 2);
  unsigned char* r = (unsigned char*)realloc_(p, 64);
  emit("crt_realloc_grow_keeps", 0, fnv(r, 16), 16);
  emit("crt_realloc_null", 0, realloc_(0, 8) != 0, 2);
  emit("crt_realloc_zero_frees", 0, realloc_(r, 0) == 0, 2);
  free_(0);
  free_(c);
  emit("crt_free_null_ok", 0, 1, 2);
}

// ---- character classes, rand, strtok ----------------------------------------

static void crt_chars(void* m) {
  int1_fn isspace_ = (int1_fn)sym(m, "isspace");
  int1_fn isdigit_ = (int1_fn)sym(m, "isdigit");
  int1_fn toupper_ = (int1_fn)sym(m, "toupper");
  emit("crt_isspace", 0,
       (isspace_(' ') != 0) | (isspace_('\t') != 0) << 1 | (isspace_('\n') != 0) << 2 |
           (isspace_('a') != 0) << 3 | (isspace_(0xA0) != 0) << 4 | (isspace_(0) != 0) << 5,
       8);
  emit("crt_isdigit", 0,
       (isdigit_('0') != 0) | (isdigit_('9') != 0) << 1 | (isdigit_('a') != 0) << 2 |
           (isdigit_(0xB2) != 0) << 3,
       8);
  emit("crt_toupper_a", 0, (uint32_t)toupper_('a'), 8);
  emit("crt_toupper_Z", 0, (uint32_t)toupper_('Z'), 8);
  emit("crt_toupper_digit", 0, (uint32_t)toupper_('1'), 8);
  emit("crt_toupper_e_acute", 0, (uint32_t)toupper_(0xE9), 8);

  int (*rand_)(void) = (int (*)(void))sym(m, "rand");
  void (*srand_)(unsigned) = (void (*)(unsigned))sym(m, "srand");
  uint32_t first = (uint32_t)rand_();
  emit("crt_rand_first", 0, first, 8);
  emit("crt_rand_second", 0, (uint32_t)rand_(), 8);
  srand_(1);
  emit("crt_srand_1_repeats", 0, (uint32_t)rand_() == first, 2);
  srand_(12345);
  emit("crt_srand_12345", 0, (uint32_t)rand_() | (uint64_t)(uint32_t)rand_() << 32, 16);
  srand_(0xFFFFFFFFu);
  emit("crt_srand_max", 0, (uint32_t)rand_(), 8);

  char* (*strtok_)(char*, const char*) = (char* (*)(char*, const char*))sym(m, "strtok");
  char buf[32];
  scopy(buf, "a,b;;ccc");
  emit("crt_strtok_1", 0, off(buf, strtok_(buf, ",;")), 8);
  emit("crt_strtok_2", 0, off(buf, strtok_(0, ",;")), 8);
  emit("crt_strtok_3", 0, off(buf, strtok_(0, ",;")), 8);
  emit("crt_strtok_end", 0, off(buf, strtok_(0, ",;")), 8);
  emit_str("crt_strtok_after", 0, buf);
  scopy(buf, ",,");
  emit("crt_strtok_only_delims", 0, off(buf, strtok_(buf, ",")), 8);

  int* (*errno_)(void) = (int* (*)(void))sym(m, "_errno");
  *errno_() = 77;
  emit("crt_errno_rw", 0, (uint32_t)*errno_(), 8);
}

// ---- qsort -------------------------------------------------------------------

typedef struct {
  int key, id;
} Item;

static int cmp_key(const void* a, const void* b) {
  return ((const Item*)a)->key - ((const Item*)b)->key;
}

static int cmp_int(const void* a, const void* b) {
  int x = *(const int*)a, y = *(const int*)b;
  return x < y ? -1 : x > y;
}

static void crt_qsort(void* m) {
  void (*qsort_)(void*, uint32_t, uint32_t, vcmp_fn) =
      (void (*)(void*, uint32_t, uint32_t, vcmp_fn))sym(m, "qsort");
  int v[7] = {5, 3, 9, 1, 7, 3, 0};
  qsort_(v, 7, 4, cmp_int);
  emit("crt_qsort_ints", 0, fnv(v, sizeof v), 16);
  Item it[24];
  uint32_t s = 7;
  for (int i = 0; i < 24; i++) {
    it[i].key = (int)(lcg(&s) % 5);
    it[i].id = i;
  }
  qsort_(it, 24, sizeof(Item), cmp_key);
  int sorted = 1;
  for (int i = 1; i < 24; i++) sorted &= it[i - 1].key <= it[i].key;
  emit("crt_qsort_sorted", 0, sorted, 2);
  // The order of equal keys is the algorithm's, not the specification's.
  emit("crt_qsort_ties", 0, fnv(it, sizeof it), 16);
  qsort_(it, 0, sizeof(Item), cmp_key);
  qsort_(it, 1, sizeof(Item), cmp_key);
  emit("crt_qsort_trivial_ok", 0, 1, 2);
}

// ---- file streams ------------------------------------------------------------

typedef void* (*fopen_fn)(const char*, const char*);
typedef int (*fclose_fn)(void*);
typedef uint32_t (*frw_fn)(void*, uint32_t, uint32_t, void*);
typedef int (*fseek_fn)(void*, int, int);
typedef int (*ftell_fn)(void*);
typedef int (*fputs_fn)(const char*, void*);

static void crt_files(void* m) {
  fopen_fn fopen_ = (fopen_fn)sym(m, "fopen");
  fclose_fn fclose_ = (fclose_fn)sym(m, "fclose");
  frw_fn fread_ = (frw_fn)sym(m, "fread");
  frw_fn fwrite_ = (frw_fn)sym(m, "fwrite");
  fseek_fn fseek_ = (fseek_fn)sym(m, "fseek");
  ftell_fn ftell_ = (ftell_fn)sym(m, "ftell");
  fputs_fn fputs_ = (fputs_fn)sym(m, "fputs");
  int* (*errno_)(void) = (int* (*)(void))sym(m, "_errno");

  char path[300];
  uint32_t n = (uint32_t)GetTempPathA(260, path);
  scopy(path + n, "cmr_crt_test.bin");
  void* f = fopen_(path, "wb");
  emit("crt_fopen_wb", 0, f != 0, 2);
  emit("crt_fwrite_bin", 0, fwrite_("0123456789", 1, 10, f), 8);
  emit("crt_fclose_wb", 0, (uint32_t)fclose_(f), 8);
  f = fopen_(path, "rb");
  emit("crt_fseek_end", 0, (uint32_t)fseek_(f, 0, 2), 8);
  emit("crt_ftell_end", 0, (uint32_t)ftell_(f), 8);
  emit("crt_fseek_set", 0, (uint32_t)fseek_(f, 3, 0), 8);
  char b[16] = {0};
  emit("crt_fread_items", 0, fread_(b, 2, 3, f), 8);
  emit_str("crt_fread_data", 0, b);
  emit("crt_ftell_after_read", 0, (uint32_t)ftell_(f), 8);
  emit("crt_fread_eof_short", 0, fread_(b, 1, 100, f), 8);
  fclose_(f);

  f = fopen_(path, "w");  // text mode: \n becomes \r\n on disk
  emit("crt_fputs", 0, fputs_("a\nb\n", f) >= 0, 2);
  fclose_(f);
  f = fopen_(path, "rb");
  emit("crt_text_write_size", 0, fread_(b, 1, 16, f), 8);
  emit("crt_text_write_bytes", 0, fnv(b, 6), 16);
  fclose_(f);
  f = fopen_(path, "r");
  for (int i = 0; i < 16; i++) b[i] = 0;
  emit("crt_text_read_size", 0, fread_(b, 1, 16, f), 8);
  emit_str("crt_text_read_data", 0, b);
  fclose_(f);

  DeleteFileA(path);
  *errno_() = 0;
  emit("crt_fopen_missing", 0, fopen_(path, "rb") == 0, 2);
  emit("crt_fopen_missing_errno", 0, (uint32_t)*errno_(), 8);
}

void run_crt(void) {
  void* m = LoadLibraryA("msvcrt.dll");
  emit("crt2_loaded", 0, m != 0, 2);
  if (!m) return;
  crt_memory(m);
  crt_chars(m);
  crt_qsort(m);
  crt_files(m);
  run_crt_init();
  run_crt_math();
  run_crt_stdio();
  run_crt_misc();
}
