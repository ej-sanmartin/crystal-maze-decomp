// Exports defined strings and the functions that reference them.
// Usage (headless): -postScript ExportStrings.java <output-dir>
// Output: <output-dir>/<program-name>/strings.tsv
//@category CMR

import ghidra.app.script.GhidraScript;
import ghidra.program.model.data.StringDataInstance;
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.DataIterator;
import ghidra.program.model.symbol.Reference;
import java.io.File;
import java.io.PrintWriter;
import java.util.LinkedHashSet;
import java.util.Set;

public class ExportStrings extends GhidraScript {

  /** Escapes control characters so each record stays on one line. */
  private static String escape(String s) {
    StringBuilder sb = new StringBuilder();
    for (char c : s.toCharArray()) {
      if (c == '\t') {
        sb.append("\\t");
      } else if (c == '\n') {
        sb.append("\\n");
      } else if (c == '\r') {
        sb.append("\\r");
      } else if (c < 32) {
        sb.append(String.format("\\x%02x", (int) c));
      } else {
        sb.append(c);
      }
    }
    return sb.toString();
  }

  @Override
  protected void run() throws Exception {
    File dir = new File(getScriptArgs()[0], currentProgram.getName());
    dir.mkdirs();
    try (PrintWriter out = new PrintWriter(new File(dir, "strings.tsv"),
        "UTF-8")) {
      out.println("address\ttype\tlength\treferencing_functions\tvalue");
      DataIterator it = currentProgram.getListing().getDefinedData(true);
      while (it.hasNext()) {
        Data d = it.next();
        if (!d.hasStringValue()) {
          continue;
        }
        StringDataInstance sdi = StringDataInstance.getStringDataInstance(d);
        String value = sdi.getStringValue();
        if (value == null) {
          continue;
        }
        Set<String> funcs = new LinkedHashSet<>();
        for (Reference r : getReferencesTo(d.getAddress())) {
          Function f = getFunctionContaining(r.getFromAddress());
          funcs.add(f != null ? f.getEntryPoint().toString()
              : "data:" + r.getFromAddress());
        }
        out.println(d.getAddress() + "\t" + d.getDataType().getName() + "\t"
            + value.length() + "\t" + String.join(",", funcs) + "\t"
            + escape(value));
      }
    }
  }
}
