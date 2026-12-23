// Regression fixture executable: runs every group and exits 0.
// Original code. Build with build.py.
#include "rt.h"

void run_core(void);
void run_x87(void);
void run_mmx(void);
void run_seh(void);
void run_xmod(void);
void run_cxx(void);
void run_seh3(void);
void run_lstr(void);
void run_version(void);
void run_loader(void);
void run_dispcall(void);
void run_shlwapi(void);
void run_variant(void);
void run_rect(void);
void run_compare(void);
void run_dialog(void);
void run_api(void);
void run_crt(void);

void reg_start(void) {
  // Group selection by command-line token; no token runs everything.
  const int all = !(has_arg(" core") || has_arg(" x87") || has_arg(" mmx") ||
                    has_arg(" seh") || has_arg(" xmod") ||
                    has_arg(" cxx") || has_arg(" api") ||
                    has_arg(" crt"));
  if (all || has_arg(" core")) run_core();
  if (all || has_arg(" x87")) run_x87();
  if (all || has_arg(" mmx")) run_mmx();
  if (all || has_arg(" seh")) {
    run_seh();
    run_seh3();
  }
  if (all || has_arg(" xmod")) run_xmod();
  if (all || has_arg(" cxx")) run_cxx();
  if (all || has_arg(" api")) {
    run_api();
    run_lstr();
    run_version();
    run_loader();
    run_dispcall();
    run_shlwapi();
    run_variant();
    run_rect();
    run_compare();
    run_dialog();
  }
  if (all || has_arg(" crt")) run_crt();
  ExitProcess(0);
}
