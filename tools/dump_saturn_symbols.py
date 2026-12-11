#!/usr/bin/env python3
"""
Saturn HULK.EXE Debug Symbol, SN Systems Binary COFF ('R'/'T'), GCC .def Struct,
and Embedded C Source Extractor.

Parses the unstripped tail of Sega Saturn Space Hulk: Vengeance of the Blood Angels
(USA) HULK.EXE (725,444 B / 0xB11C4), which contains:
  1. SN Systems / Psy-Q binary debug symbol records ('R' = 0x52, 'T' = 0x54)
     at ~0x74000..0x78000 and ~0xA8000..0xB11C4 containing EVERY Space Hulk engine
     struct (HulkStd, Common, Terminator, Stealer, Order, NVRAMData, DataTransfer,
     HulkNode, HulkPath, BestMission, enums, etc.) with exact byte offsets & dims!
  2. Hitachi SH GCC assembly output with .def/.scl/.val/.size/.type/.endef
     metadata (~0x78000..0x8A000).
  3. Embedded C source fragments (~0x8C000..0xA8016) including the entire 3D
     corridor renderer (Draw_Hulk, Draw_Main_View, Draw_Monitors, draw_front_wall,
     draw_side_wall, draw_objects, DisplayHulkPart, AdjustBrightness, Calculate_3D,
     SetScannerTrack, etc.).

Outputs:
  - docs/reverse_engineering/05_saturn_symbols_and_structs.md
  - Optional JSON dump for automated cross-referencing against HULKW95.EXE
"""

import argparse
import json
import re
import struct
import sys
from pathlib import Path


# COFF basic type map (low 4 bits of type)
COFF_BASE_TYPES = {
    0: "void",
    1: "void",
    2: "char",
    3: "int16_t",
    4: "int32_t",
    5: "int32_t",
    6: "float",
    7: "double",
    8: "struct",
    9: "union",
    10: "enum",
    11: "enum_member",
    12: "uint8_t",
    13: "uint16_t",
    14: "uint32_t",
    15: "uint32_t",
}


def decode_coff_type_int(val: int, tag: str = "") -> str:
    """Decode COFF 16-bit type value into a readable C type string."""
    base = val & 0xF
    derived = val >> 4
    base_name = COFF_BASE_TYPES.get(base, f"type_{base}")
    if base in (8, 9, 10) and tag:
        base_name = f"{base_name} {tag.lstrip('_')}"
    ptrs = ""
    suffix = ""
    d = derived
    while d:
        mod = d & 0x3
        if mod == 1:
            ptrs += "*"
        elif mod == 2:
            suffix += "()"
        elif mod == 3:
            suffix += "[]"
        d >>= 2
    return f"{base_name}{(' ' + ptrs) if ptrs else ''}{suffix}"


def decode_coff_type(oct_str: str, tag: str = "") -> str:
    val = int(oct_str, 8) if oct_str.startswith("0") else int(oct_str)
    return decode_coff_type_int(val, tag)


def is_valid_ident(b: bytes) -> bool:
    if not b or len(b) > 64:
        return False
    for ch in b:
        if not (32 <= ch < 127):
            return False
    return True


def parse_sn_rt_stream(data: bytes, start_off: int, end_off: int) -> dict:
    """
    Parse SN Systems binary COFF debug records ('R' = 0x52, 'T' = 0x54) inside
    data[start_off:end_off].

    Record layout (all multi-byte fields Little-Endian):
      'R' (0x52):
        +1  u16  section
        +3  u32  val   (field offset / enum value / symbol value)
        +7  u16  scl   (10=struct, 12=union, 15=enum, 8=member, 11=union_mem,
                        16=enum_mem, 13=typedef, 102=.eos)
        +9  u16  type  (COFF type)
        +11 u32  size  (byte size)
        +15 u8   name_len + name[name_len]

      'T' (0x54):
        +1  u16  section
        +3  u32  val
        +7  u16  scl
        +9  u16  type
        +11 u32  size
        +15 u16  ndims
        +17 u32  dims[ndims]
        +.. u8   tag_len + tag[tag_len]
        +.. u8   name_len + name[name_len]
    """
    VALID_SCLS = {2, 3, 8, 10, 11, 12, 13, 15, 16, 18, 102}
    structs = {}
    enums = {}
    typedefs = {}
    records = []

    pos = start_off
    cur_agg = None
    cur_kind = None

    while pos + 17 <= end_off:
        tag_byte = data[pos]
        if tag_byte == 0x52:  # 'R'
            sec, val, scl, typ, size, nlen = struct.unpack_from("<HIHHIB", data, pos + 1)
            if sec <= 16 and scl in VALID_SCLS and 1 <= nlen <= 64 and pos + 16 + nlen <= end_off:
                nb = data[pos + 16 : pos + 16 + nlen]
                if is_valid_ident(nb):
                    name = nb.decode("ascii")
                    rec = {
                        "off": pos, "kind": "R", "sec": sec, "val": val,
                        "scl": scl, "type": typ, "size": size, "dims": [], "tag": "", "name": name
                    }
                    records.append(rec)
                    pos += 16 + nlen
                    # State machine
                    if scl in (10, 12, 15):
                        cur_kind = {10: "struct", 12: "union", 15: "enum"}[scl]
                        cur_agg = {"name": name, "kind": cur_kind, "size": size, "fields": [], "raw_off": rec["off"]}
                    elif scl == 102 and name == ".eos":
                        if cur_agg is not None:
                            if cur_agg["size"] == 0 and size:
                                cur_agg["size"] = size
                            if cur_kind == "enum":
                                enums[cur_agg["name"]] = cur_agg
                            else:
                                if cur_agg["name"] not in structs or len(cur_agg["fields"]) > len(structs[cur_agg["name"]]["fields"]):
                                    structs[cur_agg["name"]] = cur_agg
                        cur_agg = None
                        cur_kind = None
                    elif scl in (8, 11, 18) and cur_agg is not None:
                        if cur_agg["size"] and val >= cur_agg["size"]:
                            # Sector-overlapped struct without .eos; close previous aggregate cleanly
                            if cur_agg["name"] not in structs or len(cur_agg["fields"]) > len(structs[cur_agg["name"]]["fields"]):
                                structs[cur_agg["name"]] = cur_agg
                            cur_agg = None
                            cur_kind = None
                        elif cur_agg["fields"] and val < cur_agg["fields"][-1]["offset"] and cur_kind == "struct":
                            # Offset wrapped backward (sector overlap); close previous struct
                            if cur_agg["name"] not in structs or len(cur_agg["fields"]) > len(structs[cur_agg["name"]]["fields"]):
                                structs[cur_agg["name"]] = cur_agg
                            cur_agg = None
                            cur_kind = None
                        else:
                            cur_agg["fields"].append({
                                "name": name, "offset": val,
                                "type": decode_coff_type_int(typ),
                                "size": size, "dims": []
                            })
                    elif scl == 16 and cur_agg is not None:
                        sval = struct.unpack("<i", struct.pack("<I", val))[0]
                        cur_agg["fields"].append({"name": name, "value": sval})
                    elif scl == 13:
                        typedefs[name] = {"type": decode_coff_type_int(typ), "size": size, "tag": ""}
                    continue
        elif tag_byte == 0x54:  # 'T'
            sec, val, scl, typ, size, ndims = struct.unpack_from("<HIHHIH", data, pos + 1)
            if sec <= 16 and scl in VALID_SCLS and ndims <= 6 and pos + 17 + ndims * 4 + 2 <= end_off:
                dims = list(struct.unpack_from(f"<{ndims}I", data, pos + 17))
                p2 = pos + 17 + ndims * 4
                tlen = data[p2]
                if tlen <= 64 and p2 + 1 + tlen + 1 <= end_off:
                    tb = data[p2 + 1 : p2 + 1 + tlen]
                    p3 = p2 + 1 + tlen
                    nlen = data[p3]
                    if 1 <= nlen <= 64 and p3 + 1 + nlen <= end_off:
                        nb = data[p3 + 1 : p3 + 1 + nlen]
                        if (tlen == 0 or is_valid_ident(tb)) and is_valid_ident(nb):
                            tag_s = tb.decode("ascii") if tlen else ""
                            name = nb.decode("ascii")
                            rec = {
                                "off": pos, "kind": "T", "sec": sec, "val": val,
                                "scl": scl, "type": typ, "size": size, "dims": dims, "tag": tag_s, "name": name
                            }
                            records.append(rec)
                            pos = p3 + 1 + nlen
                            if scl == 102 and name == ".eos":
                                if cur_agg is not None:
                                    if cur_agg["size"] == 0 and size:
                                        cur_agg["size"] = size
                                    if cur_kind == "enum":
                                        enums[cur_agg["name"]] = cur_agg
                                    else:
                                        if cur_agg["name"] not in structs or len(cur_agg["fields"]) > len(structs[cur_agg["name"]]["fields"]):
                                            structs[cur_agg["name"]] = cur_agg
                                cur_agg = None
                                cur_kind = None
                            elif scl in (8, 11, 18) and cur_agg is not None:
                                cur_agg["fields"].append({
                                    "name": name, "offset": val,
                                    "type": decode_coff_type_int(typ, tag_s),
                                    "size": size, "dims": dims
                                })
                            elif scl == 13:
                                typedefs[name] = {"type": decode_coff_type_int(typ, tag_s), "size": size, "tag": tag_s}
                            continue
        pos += 1

    return {"structs": structs, "enums": enums, "typedefs": typedefs, "record_count": len(records)}


def extract_c_blocks(data: bytes) -> tuple:
    """Find contiguous ASCII C/asm blocks in 0x78000..0xA8050."""
    tail = data[0x78000:0xA8100]
    blocks = []
    in_blk = False
    start = 0
    bad_run = 0
    for i, b in enumerate(tail):
        is_ok = (32 <= b < 127) or b in (9, 10, 13)
        if is_ok:
            if not in_blk:
                in_blk = True
                start = i
            bad_run = 0
        else:
            if in_blk:
                bad_run += 1
                if bad_run >= 8:
                    end = i - bad_run + 1
                    if end - start >= 256:
                        blocks.append((0x78000 + start, 0x78000 + end))
                    in_blk = False
    if in_blk and (len(tail) - start >= 256):
        blocks.append((0x78000 + start, 0x78000 + len(tail)))

    c_funcs = []
    sig_pat = re.compile(
        r"^[ \t]*(?:static[ \t]+)?(?:void|int|long|short|char|unsigned[ \t]+\w+|BOOL|bool|int32|uint32|UBYTE|UWORD|ULONG|SBYTE|SWORD|SLONG|Fixed|frac16|CCB\s*\*)\s*\*?\s+([A-Za-z_][A-Za-z0-9_]*)\s*\([^;{}]*\)\s*$",
        re.M,
    )
    c_texts = []
    classified = []
    for s, e in blocks:
        txt = data[s:e].decode("ascii", "ignore")
        kind = "gcc_asm_with_coff_defs" if (".def\t" in txt or "gcc2_compiled" in txt) else "c_source_fragment"
        if kind == "c_source_fragment":
            c_texts.append((s, e, txt))
            for m in sig_pat.finditer(txt):
                c_funcs.append({"offset": s + m.start(), "name": m.group(1), "signature": " ".join(m.group(0).split())})
        prev = txt.strip().splitlines()[0][:80] if txt.strip() else ""
        classified.append({"start": s, "end": e, "size": e - s, "kind": kind, "preview": prev})

    return classified, c_texts, c_funcs


def is_space_hulk_struct(name: str) -> bool:
    """Identify Space Hulk game engine structs vs. Sega Saturn SDK / libc structs."""
    if re.match(r"^\.?\d+fake$", name):
        return False
    sdk_prefixes = (
        "Mth", "Scl", "Spr", "Per", "Snd", "Cdc", "Gfs", "Stm", "Pcm", "Mpg",
        "Dma", "Int", "Tim", "Sys", "Bup", "Cpk", "Scu", "Vdp",
        "reent", "Bigint", "glue", "sbuf", "sFILE", "tm", "atexit", "__", "_s",
    )
    for p in sdk_prefixes:
        if name.startswith(p):
            return False
    return True


def write_markdown_report(out_md: Path, exe_size: int, sn_a: dict, sn_b: dict, blocks: list, c_funcs: list, c_files: list):
    # Merge SN binary structs/enums from both 0x74000..0x78000 and 0xA8000..EOF
    all_structs = {}
    all_enums = {}
    all_typedefs = {}
    for src in (sn_a, sn_b):
        for k, v in src["structs"].items():
            if k not in all_structs or len(v["fields"]) > len(all_structs[k]["fields"]):
                all_structs[k] = v
        for k, v in src["enums"].items():
            if k not in all_enums or len(v["fields"]) > len(all_enums[k]["fields"]):
                all_enums[k] = v
        all_typedefs.update(src["typedefs"])

    game_structs = {k: v for k, v in all_structs.items() if is_space_hulk_struct(k)}
    game_enums = {k: v for k, v in all_enums.items() if is_space_hulk_struct(k)}

    lines = []
    lines.append("# 05 – Sega Saturn `HULK.EXE` Debug Symbols, Engine Structs & Embedded C Source")
    lines.append("")
    lines.append("Auto-generated from `SATURN_HULK.EXE` (`725,444 B` / `0xB11C4`, extracted from *Space Hulk: Vengeance of the Blood Angels* USA Sega Saturn Track 1) via [`tools/dump_saturn_symbols.py`](../../tools/dump_saturn_symbols.py).")
    lines.append("")
    lines.append("The unstripped tail of `SATURN_HULK.EXE` preserves **complete SN Systems binary COFF (`'R'`/`'T'`) struct and enum definitions** (`0x74000..0x78000` and `0xA8000..0xB11C4`) plus **106 KB of original C source code** (`0x8C000..0xA8016`, covering the entire 3D corridor renderer, lighting, flames, and scanner). These structs directly corroborate `HULKW95.EXE` globals and `.MIS` layouts.")
    lines.append("")
    lines.append("## 1. File Map of Embedded Debug & Source Regions")
    lines.append("")
    lines.append(f"- **Binary size:** `{exe_size:,d}` bytes (`0x{exe_size:X}`)")
    lines.append(f"- **SN Systems binary COFF records (`0x74000..0x78000`):** `{sn_a['record_count']:,d}` records")
    lines.append(f"- **SN Systems binary COFF records (`0xA8000..0xB11C4`):** `{sn_b['record_count']:,d}` records")
    lines.append(f"- **Recovered Space Hulk engine structs/unions:** `{len(game_structs)}` (plus `{len(all_structs) - len(game_structs)}` Saturn SDK structs)")
    lines.append(f"- **Recovered Space Hulk engine enums:** `{len(game_enums)}` (plus `{len(all_enums) - len(game_enums)}` SDK enums)")
    lines.append(f"- **Embedded C function signatures (`0x8C000..0xA8016`):** `{len(c_funcs)}`")
    lines.append(f"- **Referenced `.c`/`.h` source files:** `{len(c_files)}`")
    lines.append("")
    lines.append("| Raw Offset Range | Size (B) | Classification | Preview |")
    lines.append("|---|---:|---|---|")
    lines.append(f"| `0x74000..0x78000` | 16,384 | `sn_binary_coff_rt` | `{sn_a['record_count']} SN Systems R/T debug records` |")
    for b in blocks:
        prev = b["preview"].replace("|", "\\|").replace("`", "'")
        lines.append(f"| `0x{b['start']:05X}..0x{b['end']:05X}` | {b['size']:,d} | `{b['kind']}` | `{prev[:72]}` |")
    lines.append(f"| `0xA8000..0xB11C4` | 37,316 | `sn_binary_coff_rt` | `{sn_b['record_count']} SN Systems R/T debug records (Space Hulk engine structs!)` |")
    lines.append("")

    lines.append("## 2. Space Hulk Engine Structs & Unions (Exact Compiler-Emitted Offsets)")
    lines.append("")
    for name in sorted(game_structs.keys(), key=str.lower):
        st = game_structs[name]
        sz = st["size"]
        lines.append(f"### `{st['kind']} {name}` – Size: {sz} B (`0x{sz:X}`) *(raw `0x{st['raw_off']:05X}`)*")
        lines.append("")
        if st["fields"]:
            lines.append("| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |")
            lines.append("|---:|---:|---|---|---|")
            for fld in st["fields"]:
                off = fld["offset"]
                dims_s = "".join(f"[{d}]" for d in fld.get("dims", []))
                lines.append(f"| {off} | `0x{off:X}` | `{fld['name']}` | `{fld['type']}` | `{dims_s}` |")
        else:
            lines.append("*(Empty/forward declaration)*")
        lines.append("")

    lines.append("## 3. Space Hulk Engine Enums")
    lines.append("")
    for name in sorted(game_enums.keys(), key=str.lower):
        en = game_enums[name]
        lines.append(f"### `enum {name}` *(raw `0x{en['raw_off']:05X}`)*")
        lines.append("")
        for fld in en["fields"]:
            lines.append(f"- `{fld['name']}` = `{fld['value']}`")
        lines.append("")

    lines.append("## 4. Embedded C Source Functions (`0x8C000..0xA8016`)")
    lines.append("")
    lines.append("| Raw Offset | Function | Signature |")
    lines.append("|---:|---|---|")
    seen = set()
    for fn in c_funcs:
        key = (fn["offset"], fn["name"])
        if key in seen:
            continue
        seen.add(key)
        sig = fn["signature"].replace("|", "\\|")
        lines.append(f"| `0x{fn['offset']:05X}` | `{fn['name']}` | `{sig}` |")
    lines.append("")

    lines.append("## 5. Source & Header Filenames Preserved in Binary")
    lines.append("")
    lines.append(", ".join(f"`{fn}`" for fn in c_files))
    lines.append("")

    out_md.parent.mkdir(parents=True, exist_ok=True)
    out_md.write_text("\n".join(lines), encoding="utf-8")
    return game_structs, game_enums


def main():
    ap = argparse.ArgumentParser(description="Extract SN Systems binary structs & C source from Sega Saturn HULK.EXE")
    ap.add_argument(
        "--saturn-exe",
        type=Path,
        default=Path(r"C:\Users\onlyu\tools\ghidra-projects\space-hulk\bin\SATURN_HULK.EXE"),
        help="Path to extracted Sega Saturn HULK.EXE",
    )
    ap.add_argument(
        "--out-md",
        type=Path,
        default=Path("docs/reverse_engineering/05_saturn_symbols_and_structs.md"),
        help="Markdown report destination",
    )
    ap.add_argument("--out-json", type=Path, help="Optional JSON dump path")
    ap.add_argument("--verify", action="store_true", help="Verify expected Space Hulk structs were recovered")
    args = ap.parse_args()

    data = args.saturn_exe.read_bytes()
    sn_a = parse_sn_rt_stream(data, 0x74000, 0x78000)
    sn_b = parse_sn_rt_stream(data, 0xA8000, len(data))
    blocks, c_texts, c_funcs = extract_c_blocks(data)
    c_files = sorted(set(x.decode("ascii", "ignore") for x in re.findall(rb"[A-Za-z0-9_]+\.[ch]\b", data[0x70000:])))

    game_structs, game_enums = write_markdown_report(args.out_md, len(data), sn_a, sn_b, blocks, c_funcs, c_files)

    if args.out_json:
        args.out_json.parent.mkdir(parents=True, exist_ok=True)
        args.out_json.write_text(
            json.dumps(
                {
                    "exe_size": len(data),
                    "game_structs": game_structs,
                    "game_enums": game_enums,
                    "c_functions": c_funcs,
                    "c_files": c_files,
                },
                indent=2,
            ),
            encoding="utf-8",
        )

    print(f"[Saturn Symbols] SN R/T records: {sn_a['record_count']} (0x74000+) + {sn_b['record_count']} (0xA8000+)")
    print(f"[Saturn Symbols] Space Hulk game structs: {len(game_structs)} -> {sorted(game_structs.keys())}")
    print(f"[Saturn Symbols] Space Hulk game enums:   {len(game_enums)} -> {sorted(game_enums.keys())}")
    print(f"[Saturn Symbols] Embedded C functions:    {len(c_funcs)}")
    print(f"[Saturn Symbols] Wrote {args.out_md}")

    if args.verify:
        required = {"HulkStd", "Common", "Terminator", "NVRAMData", "DataTransfer"}
        missing = required - set(game_structs.keys())
        if missing:
            print(f"[FAIL] Missing expected Space Hulk structs: {missing}", file=sys.stderr)
            sys.exit(1)
        print("[OK] All core Space Hulk engine structs verified.")


if __name__ == "__main__":
    main()
