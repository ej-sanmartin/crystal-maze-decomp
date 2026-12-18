// Decompiles selected functions to text files (local use only). Creates
// a function at an address that has none (in memory only).
// Usage: -postScript ExportDecompile.java <output-dir> <addr> [<addr>...]
// Output: <output-dir>/<program-name>/decomp/<addr>.c
// Pseudocode is an imperfect reconstruction; never commit the output.
//@category CMR

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import java.io.File;
import java.io.PrintWriter;

public class ExportDecompile extends GhidraScript {

  @Override
  protected void run() throws Exception {
    String[] args = getScriptArgs();
    File dir = new File(args[0], currentProgram.getName() + "/decomp");
    dir.mkdirs();
    DecompInterface di = new DecompInterface();
    di.openProgram(currentProgram);
    for (int i = 1; i < args.length; i++) {
      Function f = getFunctionContaining(toAddr(args[i]));
      if (f == null) {
        // Vtable-only methods are often missed by auto-analysis. The
        // headless project is read-only, so this change is not persisted.
        disassemble(toAddr(args[i]));
        f = createFunction(toAddr(args[i]), null);
      }
      if (f == null) {
        println("no function at " + args[i]);
        continue;
      }
      DecompileResults r = di.decompileFunction(f, 60, monitor);
      String text = r.decompileCompleted()
          ? r.getDecompiledFunction().getC() : "// failed: "
              + r.getErrorMessage();
      try (PrintWriter out = new PrintWriter(new File(dir,
          f.getEntryPoint() + ".c"), "UTF-8")) {
        out.println(text);
      }
    }
    di.dispose();
  }
}
