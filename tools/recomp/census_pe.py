"""PE metadata and static code metrics for the compatibility census.

Reads files only (no execution). Imports the repository's bounds-checked
PE reader; disassembly uses capstone (local/venv) over the function ranges
of a Ghidra export when one exists.
"""
import collections
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "../.."))
sys.path.insert(0, os.path.join(ROOT, "tools/binary_inspection"))
from pe import parse_pe  # noqa: E402
from pe_tables import read_import_slots  # noqa: E402


def read_exports_full(pe):
  """All exports: [{ordinal, name|None, rva, forward|None}]."""
  if "export" not in pe.data_dirs:
    return []
  lo, size = pe.data_dirs["export"]
  r = pe.reader()
  off = pe.rva_to_offset(lo)
  if off is None:
    return []
  (_, _, _, _, _, base, nfuncs, nnames, aof, aon, aoo) = struct.unpack(
      "<IIHHIIIIIII", r.bytes_at(off, 40))
  names = {}
  for i in range(min(nnames, 50000)):
    nm = r.cstring(pe.rva_to_offset(r.u32(pe.rva_to_offset(aon) + 4 * i)))
    names[r.u16(pe.rva_to_offset(aoo) + 2 * i)] = nm
  out = []
  for i in range(min(nfuncs, 50000)):
    rva = r.u32(pe.rva_to_offset(aof) + 4 * i)
    if not rva:
      continue
    fwd = None
    if lo <= rva < lo + size:
      fwd = r.cstring(pe.rva_to_offset(rva))
    out.append({"ordinal": base + i, "name": names.get(i), "rva": rva,
                "forward": fwd})
  return out


def read_delay_imports(pe):
  """Delay-load imports as [(dll, name|#ord)] (RVA-form descriptors)."""
  if "delay_import" not in pe.data_dirs or not pe.data_dirs["delay_import"][0]:
    return []
  r = pe.reader()
  off = pe.rva_to_offset(pe.data_dirs["delay_import"][0])
  out = []
  while off is not None:
    attrs, name, _, _, int_rva, *_ = struct.unpack("<8I", r.bytes_at(off, 32))
    if not name:
      break
    dll = r.cstring(pe.rva_to_offset(name)).lower()
    t = pe.rva_to_offset(int_rva)
    while t is not None:
      v = r.u32(t)
      if not v:
        break
      if v & 0x80000000:
        out.append((dll, f"#{v & 0xffff}"))
      else:
        o = pe.rva_to_offset(v)
        out.append((dll, r.cstring(o + 2) if o else "?"))
      t += 4
    off += 32
  return out


def ascii_strings(data, minlen=5):
  """Printable ASCII strings (set) of at least `minlen` characters."""
  return set(m.group().decode() for m in
             re.finditer(rb"[\x20-\x7e]{%d,}" % minlen, data))


def load_module(path):
  """PE-level facts for one image."""
  data = open(path, "rb").read()
  pe = parse_pe(data)
  slots = read_import_slots(pe)
  imports = collections.OrderedDict()
  for dll, name, slot in slots:
    imports.setdefault(dll, []).append((name, pe.image_base + slot))
  secs = [{"name": s.name, "va": s.virtual_address, "size": s.virtual_size,
           "flags": s.flags, "entropy": round(s.entropy, 2)}
          for s in pe.sections]
  return pe, {
      "path": path, "bytes": len(data), "dll": pe.is_dll,
      "machine": pe.machine_name, "image_base": pe.image_base,
      "entry_rva": pe.entry_rva, "sections": secs,
      "has_relocs": "basereloc" in pe.data_dirs
      and bool(pe.data_dirs["basereloc"][1]),
      "relocs_stripped": bool(pe.characteristics & 1),
      "has_tls": bool(pe.data_dirs.get("tls", (0, 0))[0]),
      "exports": read_exports_full(pe),
      "delay_imports": read_delay_imports(pe),
  }, imports, data


def ghidra_functions(export_dir):
  """[(addr, size, name, thunk)] from a Ghidra export, or None."""
  p = os.path.join(export_dir, "functions.tsv")
  if not os.path.exists(p):
    return None
  rows = []
  for line in open(p).read().splitlines()[1:]:
    c = line.split("\t")
    rows.append((int(c[0], 16), int(c[2] or 0), c[1], c[4] == "true"))
  return rows


def _families():
  import capstone as cs
  g = {"mmx": cs.x86.X86_GRP_MMX, "3dnow": cs.x86.X86_GRP_3DNOW}
  for n in ("SSE1", "SSE2", "SSE3", "SSSE3", "SSE41", "SSE42", "AVX"):
    if hasattr(cs.x86, "X86_GRP_" + n):
      g[n.lower()] = getattr(cs.x86, "X86_GRP_" + n)
  return g


SYSTEM = {"int", "int3", "into", "iret", "iretd", "cli", "sti", "hlt", "in",
          "out", "insb", "insw", "insd", "outsb", "outsw", "outsd", "cpuid",
          "rdtsc", "rdmsr", "wrmsr", "lgdt", "sgdt", "lidt", "sidt", "invd",
          "wbinvd", "sysenter", "syscall", "xgetbv", "rdpmc", "lock"}
STRING = {"movs", "cmps", "scas", "lods", "stos", "ins", "outs"}


def analyze_code(pe, data, funcs):
  """Disassembles Ghidra function ranges; returns counters (dict)."""
  import capstone as cs
  md = cs.Cs(cs.CS_ARCH_X86, cs.CS_MODE_32)
  md.detail = True
  fam = _families()
  m = collections.Counter()
  fams = collections.defaultdict(collections.Counter)
  slots = {}
  for dll, name, slot in read_import_slots(pe):
    slots[pe.image_base + slot] = (dll, name)
  iat_calls = collections.Counter()
  covered = 0
  FS = cs.x86.X86_REG_FS
  for addr, size, _, thunk in funcs:
    off = pe.rva_to_offset(addr - pe.image_base)
    if off is None or size <= 0:
      continue
    code = data[off:off + size]
    pos = 0
    while pos < len(code):
      n = 0
      for ins in md.disasm(code[pos:], addr + pos):
        n += ins.size
        _count(ins, m, fams, fam, slots, iat_calls, FS, cs)
      if n == 0 or pos + n >= len(code):
        covered += n
        if n == 0:
          m["undecodable"] += 1
          pos += 1
          continue
        break
      covered += n
      m["undecodable"] += 1
      pos += n + 1
  return m, fams, iat_calls, covered


def _count(ins, m, fams, fam, slots, iat_calls, FS, cs):
  """Classifies one capstone instruction into the counters."""
  mn = ins.mnemonic
  m["instructions"] += 1
  base_mn = mn.split()[-1]  # drop rep/lock prefixes folded by capstone
  fam_name = "integer"
  if base_mn.startswith("f") and base_mn not in ("fs",):
    fam_name = "x87"
  else:
    for k, g in fam.items():
      if ins.group(g):
        fam_name = k
        break
  if base_mn in SYSTEM:
    fam_name = "system"
  elif any(base_mn.startswith(s) for s in STRING) and base_mn[:4] != "stos" \
      or base_mn.startswith("stos"):
    fam_name = "string"
  fams[fam_name][base_mn] += 1
  m["fam_" + fam_name] += 1
  X = cs.x86
  ops = ins.operands
  for o in ops:
    if o.type == X.X86_OP_MEM and o.mem.segment == FS:
      m["fs_access"] += 1
      if o.mem.base == 0 and o.mem.index == 0 and o.mem.disp == 0:
        m["fs0_access"] += 1
  if base_mn in ("div", "idiv"):
    m["divide"] += 1
  if ins.group(cs.CS_GRP_CALL):
    o = ops[0] if ops else None
    if o is None:
      return
    if o.type == X.X86_OP_IMM:
      m["call_direct"] += 1
    elif o.type == X.X86_OP_MEM:
      if o.mem.base == 0 and o.mem.index == 0 and o.mem.disp in slots:
        m["call_iat"] += 1
        iat_calls[o.mem.disp] += 1
      elif o.mem.base == 0 and o.mem.index == 0:
        m["call_indirect_abs"] += 1
      else:
        m["call_indirect_mem"] += 1  # vtable-style [reg+disp]
    else:
      m["call_indirect_reg"] += 1
  elif ins.group(cs.CS_GRP_JUMP):
    o = ops[0] if ops else None
    if base_mn == "jmp" and o is not None:
      if o.type == X.X86_OP_IMM:
        m["jmp_direct"] += 1
      elif o.type == X.X86_OP_MEM:
        if o.mem.base == 0 and o.mem.index == 0 and o.mem.disp in slots:
          m["jmp_iat"] += 1
          iat_calls[o.mem.disp] += 1
        elif o.mem.index != 0:
          m["jmp_table"] += 1
        else:
          m["jmp_indirect_mem"] += 1
      else:
        m["jmp_indirect_reg"] += 1
    else:
      m["jcc"] += 1
  elif ins.group(cs.CS_GRP_RET):
    m["ret"] += 1
