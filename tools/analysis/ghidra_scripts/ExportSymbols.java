// Exports program info, memory blocks, imports, exports, class symbols,
// and defined data-type usage.
// Usage (headless): -postScript ExportSymbols.java <output-dir>
// Output: <output-dir>/<program-name>/{program,memory,imports,exports,
//         classes,datatypes}.tsv
//@category CMR

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.DataIterator;
import ghidra.program.model.listing.Function;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.symbol.ExternalLocation;
import ghidra.program.model.symbol.ExternalLocationIterator;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.Symbol;
import ghidra.program.model.symbol.SymbolIterator;
import ghidra.program.model.symbol.SymbolType;
import java.io.File;
import java.io.PrintWriter;
import java.util.LinkedHashSet;
import java.util.Map;
import java.util.Set;
import java.util.TreeMap;

public class ExportSymbols extends GhidraScript {

  private File dir;

  private PrintWriter open(String name) throws Exception {
    return new PrintWriter(new File(dir, name), "UTF-8");
  }

  @Override
  protected void run() throws Exception {
    dir = new File(getScriptArgs()[0], currentProgram.getName());
    dir.mkdirs();
    program();
    memory();
    imports();
    exports();
    classes();
    datatypes();
  }

  /** Writes language, compiler spec, and image base. */
  private void program() throws Exception {
    try (PrintWriter out = open("program.tsv")) {
      out.println("key\tvalue");
      out.println("name\t" + currentProgram.getName());
      out.println("language\t" + currentProgram.getLanguageID());
      out.println("compiler\t"
          + currentProgram.getCompilerSpec().getCompilerSpecID());
      out.println("format\t" + currentProgram.getExecutableFormat());
      out.println("image_base\t" + currentProgram.getImageBase());
      out.println("functions\t"
          + currentProgram.getFunctionManager().getFunctionCount());
      out.println("sha256\t" + currentProgram.getExecutableSHA256());
    }
  }

  /** Writes one row per memory block. */
  private void memory() throws Exception {
    try (PrintWriter out = open("memory.tsv")) {
      out.println("name\tstart\tend\tsize\tperms\tinitialized\toverlay");
      for (MemoryBlock b : currentProgram.getMemory().getBlocks()) {
        out.println(b.getName() + "\t" + b.getStart() + "\t" + b.getEnd()
            + "\t" + b.getSize() + "\t" + (b.isRead() ? "r" : "-")
            + (b.isWrite() ? "w" : "-") + (b.isExecute() ? "x" : "-")
            + "\t" + b.isInitialized() + "\t" + b.isOverlay());
      }
    }
  }

  /** Writes imported symbols, IAT slots, and the functions using them. */
  private void imports() throws Exception {
    try (PrintWriter out = open("imports.tsv")) {
      out.println("library\tname\toriginal\tiat_slot\treference_count\t"
          + "users");
      for (String lib : currentProgram.getExternalManager()
          .getExternalLibraryNames()) {
        ExternalLocationIterator it =
            currentProgram.getExternalManager().getExternalLocations(lib);
        while (it.hasNext()) {
          ExternalLocation loc = it.next();
          Symbol s = loc.getSymbol();
          Set<String> slots = new LinkedHashSet<>();
          Set<String> users = new LinkedHashSet<>();
          int refs = 0;
          for (Reference r : s.getReferences()) {
            Address from = r.getFromAddress();
            if (currentProgram.getListing().getDataAt(from) != null) {
              slots.add(from.toString());
              refs += getReferencesTo(from).length;
              for (Reference u : getReferencesTo(from)) {
                Function f = getFunctionContaining(u.getFromAddress());
                users.add(f != null ? f.getEntryPoint().toString() : "");
              }
            } else {
              refs++;
              Function f = getFunctionContaining(from);
              users.add(f != null ? f.getEntryPoint().toString() : "");
            }
          }
          users.remove("");
          String orig = loc.getOriginalImportedName();
          out.println(lib + "\t" + loc.getLabel() + "\t"
              + (orig == null ? "" : orig) + "\t"
              + String.join(",", slots) + "\t" + refs + "\t"
              + String.join(",", users));
        }
      }
    }
  }

  /** Writes external entry points (exports). */
  private void exports() throws Exception {
    try (PrintWriter out = open("exports.tsv")) {
      out.println("address\tname");
      for (Address a : currentProgram.getSymbolTable()
          .getExternalEntryPointIterator()) {
        Symbol s = currentProgram.getSymbolTable().getPrimarySymbol(a);
        out.println(a + "\t" + (s == null ? "" : s.getName(true)));
      }
    }
  }

  /** Writes class/namespace symbols (e.g. recovered from RTTI). */
  private void classes() throws Exception {
    try (PrintWriter out = open("classes.tsv")) {
      out.println("address\tname\ttype");
      SymbolIterator it = currentProgram.getSymbolTable().getAllSymbols(true);
      while (it.hasNext()) {
        Symbol s = it.next();
        if (s.getSymbolType() == SymbolType.CLASS) {
          out.println(s.getAddress() + "\t" + s.getName(true) + "\tclass");
        }
      }
    }
  }

  /** Writes counts of each data type applied to defined data. */
  private void datatypes() throws Exception {
    Map<String, Integer> counts = new TreeMap<>();
    DataIterator it = currentProgram.getListing().getDefinedData(true);
    while (it.hasNext()) {
      Data d = it.next();
      counts.merge(d.getDataType().getDisplayName(), 1, Integer::sum);
    }
    try (PrintWriter out = open("datatypes.tsv")) {
      out.println("data_type\tcount");
      for (Map.Entry<String, Integer> e : counts.entrySet()) {
        out.println(e.getKey() + "\t" + e.getValue());
      }
    }
  }
}
