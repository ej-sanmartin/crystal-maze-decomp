"""Markdown summary of a census result (census.py)."""
import collections

SUPPORTED = ("implemented",)
WEAK = ("partial", "stub", "declared", "alias-candidate")
NONE = ("none-name-missing", "none-dll-unmodelled")


def _pct(n, d):
  return f"{100.0 * n / d:.1f}%" if d else "-"


def render(res):
  """Returns the census summary as Markdown (names and counts only)."""
  mods = res["modules"]
  L = ["# Compatibility census", "",
       "Static facts and dynamic observations are separate. A stub, a "
       "partial entry or a declared-only name is never counted as "
       "supported. HLE status comes from a source scan "
       "(`hle_registry.py`), not from behaviour.", ""]
  L += ["## Modules", "",
        "| module | functions (Ghidra / lifter) | instructions | lifter-unimpl. sites | x87 | MMX "
        "| SSE | call direct / IAT / indirect | jump tables | fs:[0] | div "
        "| imports |",
        "|---|---:|---:|---:|---:|---:|---:|---|---:|---:|---:|---:|"]
  for n, m in mods.items():
    c, f = m.get("code"), m.get("families", {})
    lf = m.get("lift", {})
    if not c:
      L.append(f"| {n} | - | - | - | - | - | - | - | - | - | - | "
               f"{m['imports']['total']} |")
      continue
    sse = sum(v["count"] for k, v in f.items() if k.startswith("sse"))
    ind = c.get("call_indirect_mem", 0) + c.get("call_indirect_reg", 0) + \
        c.get("call_indirect_abs", 0)
    L.append(
        f"| {n} | {m['functions']['ghidra']} / {lf.get('functions', '?')} | "
        f"{c['instructions']} | "
        f"{lf.get('unimplemented_sites', '?')} | "
        f"{f.get('x87', {}).get('count', 0)} | {f.get('mmx', {}).get('count', 0)} | "
        f"{sse} | {c.get('call_direct', 0)} / {c.get('call_iat', 0)} / {ind} | "
        f"{c.get('jmp_table', 0)} | {c.get('fs0_access', 0)} | "
        f"{c.get('divide', 0)} | {m['imports']['total']} |")
  L += ["", "Modules without function counts are described from PE tables "
        "only (`meta_only`: shipped runtimes and the protection layer, "
        "which is documented and not analysed).", ""]
  L += ["## Lifter report: potentially unsupported instructions", "",
        "From `recomp_lift` run on each image (generated source discarded; "
        "only counts kept).", "", "| module | unimplemented | warnings |",
        "|---|---|---|"]
  for n, m in mods.items():
    lf = m.get("lift")
    if lf:
      u = ", ".join(f"{k} x{v}" for k, v in lf.get("unimplemented", {}).items())
      L.append(f"| {n} | {u or 'none'} | {lf.get('warnings', '?')} |")
  imps = res["imports"]
  L += ["", "## Imports by dependency", "",
        "Unique names per DLL over all modules. Columns: implemented / "
        "partial / stub / declared / alias-candidate / name missing / DLL "
        "unmodelled / provided by an archive module.", "",
        "| dll | category | names | impl. | part. | stub | decl. | alias | "
        "missing | unmodelled | internal |",
        "|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|"]
  per = collections.defaultdict(dict)
  for r in imps:
    per[r["dll"]].setdefault(r["name"], r["status"])
  cat = {}
  for r in imps:
    cat.setdefault(r["dll"], r["category"] if r["category"] in
                   ("archive module", "graphics", "audio", "com", "input",
                    "network", "crt", "window") else "system")
  for dll in sorted(per, key=lambda d: -len(per[d])):
    c = collections.Counter(per[dll].values())
    L.append(f"| {dll} | {cat[dll]} | {len(per[dll])} | {c['implemented']} | "
             f"{c['partial']} | {c['stub']} | {c['declared']} | "
             f"{c['alias-candidate']} | {c['none-name-missing']} | "
             f"{c['none-dll-unmodelled']} | "
             f"{c['internal'] + c['internal-unresolved']} |")
  L += ["", "## Cross-module dependencies", "",
        "| from | to | imports | unresolved |", "|---|---|---:|---:|"]
  names = {n.lower() for n in mods}
  for e in res["graph"]:
    if e["to"] in names:
      L.append(f"| {e['from']} | {e['to']} | {e['imports']} | "
               f"{e.get('internal-unresolved', 0)} |")
  L += ["", "## Exception handling", "",
        "| module | APIs | fs:[0] accesses | div/idiv | FuncInfo magics |",
        "|---|---|---:|---:|---:|"]
  for n, m in mods.items():
    x = m["exceptions"]
    L.append(f"| {n} | {', '.join(x['apis']) or '-'} | "
             f"{x['fs0_accesses'] if x['fs0_accesses'] is not None else '?'} | "
             f"{x['divides'] if x['divides'] is not None else '?'} | "
             f"{m['msvc_funcinfo_magic']} |")
  L += ["", "## Dependencies by kind (unique names)", "",
        "| category | names | implemented | weak | none |", "|---|---:|---:|---:|---:|"]
  bycat = collections.defaultdict(dict)
  for r in imps:
    bycat[r["category"]].setdefault((r["dll"], r["name"]), r["status"])
  for k, v in sorted(bycat.items(), key=lambda x: -len(x[1])):
    c = collections.Counter(v.values())
    L.append(f"| {k} | {len(v)} | {c['implemented']} | "
             f"{sum(c[s] for s in WEAK)} | {sum(c[s] for s in NONE)} |")
  L += ["", "## Dynamic and unresolved", ""]
  for n, m in mods.items():
    d = m["dynamic"]
    if d["dll_names_in_strings"]:
      L.append(f"- {n}: library names in strings: "
               f"{', '.join(d['dll_names_in_strings'])}"
               f"{' (LoadLibrary/GetProcAddress imported)' if d['loads_libraries'] else ''}")
  ordn = collections.Counter((r["module"], r["dll"]) for r in imps
                             if r["name"].startswith("#"))
  for (mod, dll), n in sorted(ordn.items()):
    L.append(f"- {mod}: {n} ordinal import(s) from {dll}; names are "
             "unknown without that DLL (not in the archive)")
  fw = [(n, m["exports"]["forwarded"]) for n, m in mods.items()
        if m["exports"]["forwarded"]]
  L.append("- forwarded exports: " + (", ".join(f"{n}: {len(f)}" for n, f in fw) or "none"))
  L += ["- Win32 calls (kernel32/user32/msvcrt) cannot be observed: `+relay` "
        "is excluded, so a call that was not seen is **unknown**, not unused."]
  return "\n".join(L) + "\n"
