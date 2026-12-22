"""List candidate US Disc 1 finale film references from a private import.

Scan aligned words, including data. Hits require inspection and absence
does not exclude computed targets, indirect calls or other overlays.
"""
import argparse
from pathlib import Path
import struct

TARGETS = {
    0x80090934: "event dispatcher",
    0x800909E8: "kind 2 handler",
    0x80093844: "film runner",
    0x800936D0: "film loader",
}


def references(data, base):
    if len(data) % 4:
        raise ValueError("unaligned input")
    for i, (word,) in enumerate(struct.iter_unpack("<I", data)):
        pc = base + 4*i
        op = word >> 26
        if word in TARGETS:
            yield pc, "pointer", word
        elif op in (2, 3):
            target = ((pc+4) & 0xf0000000) | ((word & 0x3ffffff) << 2)
            if target in TARGETS:
                yield pc, "jal" if op == 3 else "j", target
        elif op in (4, 5, 6, 7) or (op == 1 and (word >> 16 & 31) in (0, 1, 16, 17)):
            offset = ((word & 0xffff) ^ 0x8000) - 0x8000
            target = pc + 4 + offset*4
            if target in TARGETS:
                yield pc, "branch", target


def selectors(data, base):
    if len(data) < 0x800A6DDC - base:
        raise ValueError("truncated finale module")
    calls = {pc for pc, kind, target in references(data, base)
             if kind == "jal" and target == 0x80093844}
    if calls != {0x800A6C78, 0x800A6DD4}:
        raise ValueError("unexpected finale film calls, review selectors")
    # Three paths converge at the first call. The second uses its delay slot.
    for pc in (0x800A6C58, 0x800A6C6C, 0x800A6C74, 0x800A6DD8):
        word, = struct.unpack_from("<I", data, pc-base)
        if word >> 16 != 0x2404:  # addiu a0, zero, immediate
            raise ValueError(f"unexpected selector instruction at {pc:08X}")
        yield pc, word & 0xffff


def audit(root):
    folder = root / "unpacked/GG/COM/FDAT"
    exe = (root / "disc/SLUS_010.30").read_bytes()
    if exe[:8] != b"PS-X EXE":
        raise ValueError("expected US Disc 1 executable")
    load, size = struct.unpack_from("<II", exe, 24)
    if not size or size > len(exe)-2048:
        raise ValueError("invalid executable size")
    mission = (folder / "095.bin").read_bytes()
    base = 0x800A0DD0
    for name, start, data in (
        ("SLUS", load, exe[2048:2048+size]),
        ("FDAT 207", 0x80050DD8, (folder / "207.bin").read_bytes()),
        ("FDAT 095", base, mission),
    ):
        print(name)
        for pc, kind, target in references(data, start):
            print(f"  {pc:08X} {kind} {target:08X} {TARGETS[target]}")
    for pc, arg in selectors(mission, base):
        print(f"  {pc:08X} argument {arg:04X} film {arg & 255}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    audit(parser.parse_args().root)
