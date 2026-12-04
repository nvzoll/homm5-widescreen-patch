# /// script
# requires-python = ">=3.12"
# dependencies = ["pefile", "capstone"]
# ///
import collections
import struct
import sys
from pathlib import Path

import capstone
import pefile

FMUL_M32_MODRM, FDIV_M32_MODRM = 0x0D, 0x35
EXPECTED_CLUSTER_REFS = (12, 12, 5, 5)


def laid_out_minimap(this_to_rect: int) -> dict[str, bytes]:
    x, y = -this_to_rect, -this_to_rect + 4
    return {
        "x": b"\xD9\x86" + struct.pack("<i", x),
        "y": b"\xD9\x86" + struct.pack("<i", y),
        "base": b"\x8D\x86" + struct.pack("<i", x - 0x88),
    }


BUILDS = {
    "hof21": {
        "timestamp": 0x46E7DECC,
        "cluster": (0xB04310, 0xB04915),
        "virtual": (0xF24178, 0xF2417C),
        "reciprocals": (0xDC6804, 0xDC6800),
        "designs": (0xE2B33C, 0xE2B340),
        "font_branch": 0x8C171D,
        "minimap_db": "8B 86 4C FF FF FF",
        "minimap_this_to_rect": 0x14C,
        "minimap_loads": [0x5940BF, 0x5940E7, 0x59411E, 0x594146, 0x594192, 0x5941B7],
        "minimap_db_loads": [0x593628, 0x593733],
    },
    "base16": {
        "timestamp": 0x4706F9E4,
        "cluster": (0x410BA0, 0x4111A5),
        "virtual": (0xF07D4C, 0xF07D50),
        "reciprocals": (0xDE4EFC, 0xDE4F00),
        "designs": (0xDE4F04, 0xDE4F08),
        "font_branch": 0x9C155D,
        "minimap_db": "8B 86 54 FF FF FF",
        "minimap_this_to_rect": 0x140,
        "minimap_loads": [0x57CF5E, 0x57CF8A, 0x57CFC5, 0x57CFED, 0x57D039, 0x57D061],
        "minimap_db_loads": [0x57BBB8, 0x57BCC3],
    },
}


def as_c(data: bytes) -> str:
    return "{" + ", ".join(f"0x{x:02X}" for x in data) + "}"


def read(pe: pefile.PE, va: int, size: int) -> bytes:
    return pe.get_data(va - pe.OPTIONAL_HEADER.ImageBase, size)


def cluster_edits(pe: pefile.PE, build: dict) -> list[tuple[int, bytes, bytes, int]]:
    virtual_w, virtual_h = build["virtual"]
    reciprocal = dict(zip(build["reciprocals"], (virtual_w, virtual_h)))
    design = dict(zip(build["designs"], (virtual_w, virtual_h)))
    start, end = build["cluster"]
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    edits, refs = [], collections.Counter()
    for ins in md.disasm(read(pe, start, end - start), start):
        old = bytes(ins.bytes)
        if len(old) != 6 or old[0] not in (0xD8, 0xD9):
            continue
        target = struct.unpack_from("<I", old, 2)[0]
        if target in reciprocal:
            if old[:2] != bytes((0xD8, FMUL_M32_MODRM)):
                raise RuntimeError(f"{ins.address:#x}: reciprocal used by {ins.mnemonic}, expected fmul")
            new = bytes((0xD8, FDIV_M32_MODRM)) + struct.pack("<I", reciprocal[target])
        elif target in design:
            new = old[:2] + struct.pack("<I", design[target])
        else:
            continue
        refs[target] += 1
        edits.append((ins.address, old, new, 2))
    counts = tuple(refs[a] for a in (*build["reciprocals"], *build["designs"]))
    if counts != EXPECTED_CLUSTER_REFS:
        raise RuntimeError(f"cluster references {counts}, expected {EXPECTED_CLUSTER_REFS}")
    return edits


def fixed_edit(pe: pefile.PE, va: int, old: bytes, new: bytes) -> tuple[int, bytes, bytes, int]:
    actual = read(pe, va, len(old))
    if actual != old or len(new) != len(old):
        raise RuntimeError(f"{va:#x}: expected {old.hex()}, found {actual.hex()}")
    return va, old, new, -1


def minimap_edits(pe: pefile.PE, build: dict) -> list[tuple[int, bytes, bytes, int]]:
    laid_out = laid_out_minimap(build["minimap_this_to_rect"])
    db_x, db_y = bytes.fromhex("D9 80 88 00 00 00"), bytes.fromhex("D9 80 8C 00 00 00")
    edits = []
    for va in build["minimap_loads"]:
        old = read(pe, va, 6)
        new = laid_out["x"] if old == db_x else laid_out["y"] if old == db_y else None
        if new is None:
            raise RuntimeError(f"{va:#x}: expected a DB position load, found {old.hex()}")
        edits.append(fixed_edit(pe, va, old, new))
    for va in build["minimap_db_loads"]:
        edits.append(fixed_edit(pe, va, bytes.fromhex(build["minimap_db"]), laid_out["base"]))
    return edits


def main(build_name: str, exe_path: str, out_path: str) -> None:
    build = BUILDS[build_name]
    pe = pefile.PE(exe_path)
    if pe.FILE_HEADER.TimeDateStamp != build["timestamp"]:
        raise RuntimeError(f"unexpected exe timestamp {pe.FILE_HEADER.TimeDateStamp:#x}")

    font = fixed_edit(pe, build["font_branch"], bytes.fromhex("74 08"), bytes.fromhex("66 90"))
    groups = (
        ("WIDESCREEN_EDITS", cluster_edits(pe, build) + [font]),
        ("MINIMAP_EDITS", minimap_edits(pe, build)),
    )
    lines = []
    for name, edits in groups:
        lines.append(f"constexpr ByteEdit {name}[] = {{")
        for va, old, new, abs_at in edits:
            lines.append(f"    {{0x{va:X}, {len(old)}, {as_c(old)}, {as_c(new)}, {abs_at}}},")
        lines.append("};")
        lines.append("")
        print(f"{build_name} {name}: {len(edits)} edits")
    Path(out_path).write_text("\n".join(lines), encoding="utf-8")


if __name__ == "__main__":
    if len(sys.argv) != 4 or sys.argv[1] not in BUILDS:
        sys.exit(f"usage: gen_exe2007_edits.py <{'|'.join(BUILDS)}> <2007 H5_Game.exe> <out .inc>")
    main(*sys.argv[1:])
