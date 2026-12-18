// Exports functions, call edges, and all cross-references as TSV files.
// Usage (headless): -postScript ExportFunctions.java <output-dir>
// Output goes to <output-dir>/<program-name>/{functions,calls,xrefs}.tsv
//@category CMR

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;
import ghidra.program.model.listing.FunctionManager;
import ghidra.program.model.symbol.ExternalReference;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceManager;
import ghidra.program.model.symbol.Symbol;
import java.io.File;
import java.io.PrintWriter;

public class ExportFunctions extends GhidraScript {

  /** Opens a TSV file in the per-program output directory. */
  private PrintWriter open(String name) throws Exception {
    File dir = new File(getScriptArgs()[0], currentProgram.getName());
    dir.mkdirs();
    return new PrintWriter(new File(dir, name), "UTF-8");
  }

  /** Returns a readable name for the target of {@code r}, or empty. */
  private String targetName(Reference r) {
    if (r.isExternalReference()) {
      return ((ExternalReference) r).getExternalLocation().toString();
    }
    return symbolAt(r.getToAddress());
  }

  /** Returns the primary symbol name at {@code a}, or empty. */
  private String symbolAt(Address a) {
    Symbol s = currentProgram.getSymbolTable().getPrimarySymbol(a);
    return s == null ? "" : s.getName(true);
  }

  @Override
  protected void run() throws Exception {
    FunctionManager fm = currentProgram.getFunctionManager();
    ReferenceManager rm = currentProgram.getReferenceManager();
    try (PrintWriter fn = open("functions.tsv");
        PrintWriter calls = open("calls.tsv");
        PrintWriter xrefs = open("xrefs.tsv")) {
      fn.println("address\tname\tsize\tconvention\tthunk\tparams\t"
          + "source\tnamespace");
      calls.println("caller\tcall_site\tcallee\tcallee_name\ttype");
      xrefs.println("from\tto\ttype\tfrom_function\tto_symbol");
      FunctionIterator it = fm.getFunctions(true);
      while (it.hasNext() && !monitor.isCancelled()) {
        Function f = it.next();
        fn.println(f.getEntryPoint() + "\t" + f.getName() + "\t"
            + f.getBody().getNumAddresses() + "\t"
            + f.getCallingConventionName() + "\t" + f.isThunk() + "\t"
            + f.getParameterCount() + "\t" + f.getSymbol().getSource()
            + "\t" + f.getParentNamespace().getName(true));
        for (Address site : rm.getReferenceSourceIterator(f.getBody(), true)) {
          for (Reference r : rm.getReferencesFrom(site)) {
            if (!r.getReferenceType().isCall()) {
              continue;
            }
            Function callee = fm.getFunctionAt(r.getToAddress());
            calls.println(f.getEntryPoint() + "\t" + site + "\t"
                + r.getToAddress() + "\t"
                + (callee != null ? callee.getName(true)
                    : targetName(r))
                + "\t" + r.getReferenceType());
          }
        }
      }
      for (Address from : rm.getReferenceSourceIterator(
          currentProgram.getMemory(), true)) {
        Function owner = fm.getFunctionContaining(from);
        for (Reference r : rm.getReferencesFrom(from)) {
          xrefs.println(from + "\t" + r.getToAddress() + "\t"
              + r.getReferenceType() + "\t"
              + (owner != null ? owner.getEntryPoint().toString() : "")
              + "\t" + targetName(r));
        }
      }
    }
  }
}
