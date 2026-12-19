"""PE import/export/debug/Rich-header/resource-tree readers."""

from __future__ import annotations

import struct
from typing import Dict, List, Tuple

from binreader import BinaryReader, BinaryReadError
from pe import PE

RT_NAMES = {1: "CURSOR", 2: "BITMAP", 3: "ICON", 4: "MENU", 5: "DIALOG",
            6: "STRING", 9: "ACCELERATOR", 10: "RCDATA", 12: "GROUP_CURSOR",
            14: "GROUP_ICON", 16: "VERSION", 24: "MANIFEST"}


def read_import_slots(pe: PE) -> List[Tuple[str, str, int]]:
  """Returns [(dll, function or '#ordinal', iat_slot_rva)] in table order."""
  out: List[Tuple[str, str, int]] = []
  if "import" not in pe.data_dirs:
    return out
  r = pe.reader()
  off = pe.rva_to_offset(pe.data_dirs["import"][0])
  if off is None:
    return out
  width = 8 if pe.is_pe32_plus else 4
  while True:
    ilt, _, _, name_rva, iat = struct.unpack("<5I", r.bytes_at(off, 20))
    if not name_rva:
      break
    name_off = pe.rva_to_offset(name_rva)
    if name_off is None:
      break
    dll = r.cstring(name_off).lower()
    thunk = pe.rva_to_offset(ilt or iat)
    slot = iat
    while thunk is not None:
      val = int.from_bytes(r.bytes_at(thunk, width), "little")
      if val == 0:
        break
      ordinal_flag = 1 << (width * 8 - 1)
      if val & ordinal_flag:
        name = f"#{val & 0xffff}"
      else:
        hint_off = pe.rva_to_offset(val & 0x7fffffff)
        name = r.cstring(hint_off + 2) if hint_off else "?"
      out.append((dll, name, slot))
      thunk += width
      slot += width
    off += 20
  return out


def read_imports(pe: PE) -> Dict[str, List[str]]:
  """Returns {dll: [function or '#ordinal', ...]} from the import table."""
  out: Dict[str, List[str]] = {}
  for dll, name, _ in read_import_slots(pe):
    out.setdefault(dll, []).append(name)
  return out


def read_exports(pe: PE) -> List[Tuple[int, str, int]]:
  """Returns [(ordinal, name, rva)] for named exports."""
  if "export" not in pe.data_dirs:
    return []
  r = pe.reader()
  off = pe.rva_to_offset(pe.data_dirs["export"][0])
  if off is None:
    return []
  (_, _, _, _, _, base, nfuncs, nnames, aof, aon, aoo) = struct.unpack(
      "<IIHHIIIIIII", r.bytes_at(off, 40))
  funcs = pe.rva_to_offset(aof)
  names = pe.rva_to_offset(aon)
  ords = pe.rva_to_offset(aoo)
  result = []
  for i in range(min(nnames, 20000)):
    name = r.cstring(pe.rva_to_offset(r.u32(names + 4 * i)))
    idx = r.u16(ords + 2 * i)
    if idx >= nfuncs:
      continue
    result.append((base + idx, name, r.u32(funcs + 4 * idx)))
  return result


def read_debug(pe: PE) -> List[str]:
  """Returns CodeView PDB paths from the debug directory, if any."""
  found: List[str] = []
  if "debug" not in pe.data_dirs:
    return found
  r = pe.reader()
  off = pe.rva_to_offset(pe.data_dirs["debug"][0])
  if off is None:
    return found
  for i in range(pe.data_dirs["debug"][1] // 28):
    e = struct.unpack("<IIHHIIII", r.bytes_at(off + 28 * i, 28))
    if e[4] == 2 and e[6]:  # CodeView
      blob = r.bytes_at(e[6], min(e[5], 300))
      if blob[:4] == b"RSDS":
        found.append(blob[24:].split(b"\0")[0].decode("latin-1"))
  return found


def read_rich(pe: PE) -> List[Tuple[int, int, int]]:
  """Decodes the Rich header into [(product_id, build, count)].

  The Rich header is linker-emitted metadata naming the MSVC tools used.
  Returns an empty list if absent or malformed.
  """
  head = pe.data[:pe.e_lfanew]
  end = head.find(b"Rich")
  if end < 0 or end + 8 > len(head):
    return []
  key = struct.unpack_from("<I", head, end + 4)[0]
  dec = [struct.unpack_from("<I", head, i)[0] ^ key
         for i in range(0x80, end, 4)]
  try:
    start = dec.index(0x536e6144)  # "DanS"
  except ValueError:
    return []
  vals = dec[start + 4:]
  return [(vals[i] >> 16, vals[i] & 0xffff, vals[i + 1])
          for i in range(0, len(vals) - 1, 2)]


def read_resource_types(pe: PE) -> List[Tuple[str, int]]:
  """Returns [(resource type name, entry count)] from the top-level tree."""
  if "resource" not in pe.data_dirs:
    return []
  r = pe.reader()
  base = pe.rva_to_offset(pe.data_dirs["resource"][0])
  if base is None:
    return []
  try:
    named, ids = struct.unpack("<HH", r.bytes_at(base + 12, 4))
    out = []
    for i in range(named + ids):
      key, ptr = struct.unpack("<II", r.bytes_at(base + 16 + 8 * i, 8))
      count = 1
      if ptr & 0x80000000:
        sub = base + (ptr & 0x7fffffff)
        n1, n2 = struct.unpack("<HH", r.bytes_at(sub + 12, 4))
        count = n1 + n2
      label = (f"named:{key & 0x7fffffff:x}" if key & 0x80000000
               else RT_NAMES.get(key, f"type{key}"))
      out.append((label, count))
    return out
  except (BinaryReadError, struct.error):
    return []
