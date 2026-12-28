"""Lay out the 64 banks in the order expected by the SM83 player.

The linker supplies bank 0. Art uses the switchable window at $4000.
Music packets may end at $7ff7 but never straddle a bank boundary.
"""

import hashlib
import sys
from pathlib import Path

BANK = 16384
PACKET = 23
GROUP = (BANK // PACKET) * PACKET
NATIVE = Path("native")


def read(name, size):
    data = (NATIVE / (name + ".bin")).read_bytes()
    if len(data) != size:
        raise ValueError(f"{name}: expected {size} bytes, found {len(data)}")
    return data


def pad(data):
    if len(data) > BANK:
        raise ValueError(f"Bank overflow by {len(data) - BANK} bytes")
    return data.ljust(BANK, b"\xff")


def pictures():
    """Lengths include each tile's attribute where the renderer expects one."""
    yield read("cards-8", 14280)  # 1
    yield read("cards-15", 12036)  # 2
    yield read("cards-24", 15147)  # 3
    yield read("portraits", 8902)  # 4. Closing tableau, menu face and fonts.
    yield read("words-es", BANK)  # 5
    yield read("words-es-tail", 14272)  # 6. Includes inverted type and glove.
    yield read("songs", 1920) + read("celebration", 11599)  # 7
    yield read("words-en", BANK)  # 8
    yield read("words-en-tail", 3200)  # 9
    yield read("balloons-en", 6720)  # 10. Spanish balloons share bank 7.
    yield read("covers", 2 * 0x1300)
    yield read("guide-es", 3 * 0x1300)
    yield read("guide-en", 3 * 0x1300)
    yield read("specials-hud", 2 * 0x9C0)
    yield read("opening", 14848)  # 15. Also holds the in-game button strips.


def music(name, blocks):
    """16 wave bytes, flags and six bytes driving the other channels.

    An end marker occupies one more record. Keep the alignment in sync
    with next_block() in audio.h. The ISR skips the eight unused bytes.
    """
    stream = read(name, (blocks + 1) * PACKET)
    for i, flags in enumerate(stream[16::PACKET]):
        if bool(flags & 0x80) != (i == blocks):
            raise ValueError(f"Invalid end marker in {name}, packet {i}")
    for offset in range(0, len(stream), GROUP):
        yield stream[offset : offset + GROUP]


def build(program):
    if len(program) != 2 * BANK or set(program[BANK:]) - {0, 255}:
        raise ValueError("The fixed program has spilled into the card banks")
    rom = bytearray(program[:BANK])
    for bank in pictures():
        rom.extend(pad(bank))
    for name, first, blocks in [("pcm-ending", 16, 15232), ("pcm-title", 38, 14997)]:
        if len(rom) != first * BANK:
            raise ValueError(f"Wrong first bank for {name}")
        for bank in music(name, blocks):
            rom.extend(pad(bank))
    if len(rom) != 60 * BANK:
        raise ValueError("Effects must begin at bank 60")
    # Effects stream wave RAM only. Each interrupt consumes exactly 16 bytes.
    rom.extend(read("effects", 3912 * 16).ljust(4 * BANK, b"\xff"))
    if len(rom) != 64 * BANK or rom[0x143] != 0x80 or rom[0x147] != 0x19:
        raise ValueError("Expected a dual-mode 1 MiB MBC5 cartridge")
    rom[0x148] = 5
    rom[0x14D] = (-sum(rom[0x134:0x14D]) - 25) & 255
    rom[0x14E:0x150] = b"\0\0"
    rom[0x14E:0x150] = (sum(rom) & 65535).to_bytes(2, "big")
    return rom


if __name__ == "__main__":
    src, dst = map(Path, sys.argv[1:])
    cartridge = build(src.read_bytes())
    dst.write_bytes(cartridge)
    print(hashlib.sha256(cartridge).hexdigest(), dst)
