#!/usr/bin/env python3
"""Pack only the two allowed flash intervals of a Macropad v3 Doom trial ELF."""

import argparse
from pathlib import Path
import struct

PAGE = 256
SECTOR = 4096
APP, APP_LIMIT = 0x10000000, 0x100AC000  # 0xB0000 minus 16 KiB reserve.
GAME, GAME_LIMIT = 0x103BE000, 0x10400000  # After the last background erase sector.
ELF_HEADER = struct.Struct("<16sHHIIIIIHHHHHH")
PROGRAM_HEADER = struct.Struct("<8I")
UF2_HEADER = struct.Struct("<8I")
UF2_TRAILER = bytes(512 - UF2_HEADER.size - PAGE - 4) + struct.pack("<I", 0x0AB16F30)


def load_segments(image):
    if len(image) < ELF_HEADER.size:
        raise ValueError("truncated ELF header")
    ident, kind, machine, version, entry, offset, _, _, ehsize, phsize, count, *_ = ELF_HEADER.unpack_from(image)
    if (ident[:7], kind, machine, version) != (b"\x7fELF\x01\x01\x01", 2, 40, 1):
        raise ValueError("expected a little-endian ARM ELF32 executable")
    if not (entry & 1 and APP <= (entry & ~1) < APP_LIMIT):
        raise ValueError("expected the Thumb entry point in the QMK application")
    if ehsize != ELF_HEADER.size or phsize != PROGRAM_HEADER.size or not ehsize <= offset <= len(image) - count * phsize:
        raise ValueError("invalid ELF program header table")
    for i in range(count):
        kind, data_offset, vaddr, lma, filesz, memsz, flags, _ = PROGRAM_HEADER.unpack_from(image, offset + i * phsize)
        if kind != 1 or not filesz:  # Skip non-PT_LOAD and uninitialized RAM.
            continue
        if filesz > memsz or data_offset + filesz > len(image):
            raise ValueError(f"invalid ELF load segment at {lma:#010x}")
        yield lma, vaddr, flags, image[data_offset:data_offset + filesz]


def pack(image):
    bounds = ((APP, APP_LIMIT), (GAME, GAME_LIMIT))
    # Initialized RAM (.data and any time-critical code) uses its flash LMA.
    regions = {start: bytearray() for start, _ in bounds}
    for lma, vaddr, flags, data in sorted(load_segments(image)):
        end = lma + len(data)
        for start, limit in bounds:
            if start <= lma < end <= limit:
                break
        else:
            raise ValueError(f"load segment {lma:#010x}..{end:#010x} violates flash bounds")
        if start == GAME and (vaddr != lma or flags & 2):
            raise ValueError("Doom must be read-only and execute directly from flash")
        region = regions[start]
        if (not region and lma != start) or lma < start + len(region):
            raise ValueError(f"missing region start or overlapping load segment at {lma:#010x}")
        region.extend(bytes(lma - start - len(region)))
        region.extend(data)
    if not all(regions.values()):
        raise ValueError("expected both the QMK application and the Doom XIP region")

    # The RP2040 BOOTSEL ROM tracks erase completion by block_no // 16, not by
    # the target address. Fill each touched interval to a whole sector, never
    # the address gap between the intervals (which contains persistent data).
    for region in regions.values():
        region.extend(bytes(-len(region) % SECTOR))
    total = sum(len(region) // PAGE for region in regions.values())
    number = 0
    blocks = []
    for start, region in regions.items():
        for offset in range(0, len(region), PAGE):
            header = UF2_HEADER.pack(0x0A324655, 0x9E5D5157, 0x2000, start + offset, PAGE, number, total, 0xE48BFF56)
            blocks.append(header + region[offset:offset + PAGE] + UF2_TRAILER)
            number += 1
    return b"".join(blocks), tuple((start, start + len(region)) for start, region in regions.items())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("elf", type=Path)
    parser.add_argument("uf2", type=Path)
    args = parser.parse_args()
    try:
        uf2, intervals = pack(args.elf.read_bytes())
        args.uf2.write_bytes(uf2)
    except (OSError, ValueError) as error:
        parser.exit(1, f"{parser.prog}: {error}\n")
    print("RP2040 erase intervals:", ", ".join(f"[{start:#010x}, {end:#010x})" for start, end in intervals))


if __name__ == "__main__":
    main()
