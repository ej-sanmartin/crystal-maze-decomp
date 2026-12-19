// Regression fixture executable: runs every group and exits 0.
// Original code. Build with build.py.
#include "rt.h"

void run_core(void);
void run_x87(void);
void run_mmx(void);
void run_seh(void);
void run_xmod(void);

void reg_start(void) {
  // Group selection by command-line token; no token runs everything.
  const int all = !(has_arg(" core") || has_arg(" x87") || has_arg(" mmx") ||
                    has_arg(" seh") || has_arg(" xmod"));
  if (all || has_arg(" core")) run_core();
  if (all || has_arg(" x87")) run_x87();
  if (all || has_arg(" mmx")) run_mmx();
  if (all || has_arg(" seh")) run_seh();
  if (all || has_arg(" xmod")) run_xmod();
  ExitProcess(0);
}
