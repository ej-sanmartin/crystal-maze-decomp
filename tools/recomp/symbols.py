"""The symbol files x86recomp's lifter reads for one PE image."""
import os


def write(directory, functions=(), exports=()):
  """Writes functions.tsv, jumptables.tsv and exports.tsv.

  Args:
    directory: Output directory, created if needed.
    functions: (address, size, name, is_thunk) rows, e.g. from
      census_pe.ghidra_functions(). Empty leaves discovery to the lifter.
    exports: (address, ordinal, name) rows; the lifter takes each as a
      function entry (it does not read the export table itself).
  """
  os.makedirs(directory, exist_ok=True)
  with open(os.path.join(directory, "functions.tsv"), "w") as f:
    f.write("header\n")
    for a, size, name, thunk in functions:
      end = a + max(size, 1) - 1
      f.write(f"{a:08x}\t{a:08x}\t{end:08x}\t1\t{int(thunk)}\t0\t__cdecl\t"
              f"{name}\n")
  with open(os.path.join(directory, "jumptables.tsv"), "w") as f:
    f.write("header\n")
  with open(os.path.join(directory, "exports.tsv"), "w") as f:
    f.write("va\tkind\tordinal\tname\n")
    for va, ordinal, name in exports:
      f.write(f"{va:08X}\tfunc\t{ordinal}\t{name}\n")
