"""Place graphics, rules and register events in sixteen banks."""

import hashlib
import sys
from pathlib import Path

import decks
import pictures

BANK = 16384
NATIVE = Path("native")


def read(name, size):
    data = (NATIVE / (name + ".bin")).read_bytes()
    if len(data) != size:
        raise ValueError(f"{name}: expected {size} bytes, found {len(data)}")
    return data


def pad(data, size=BANK):
    """Fail at the first overwritten slot, even if the whole bank fits."""
    if len(data) > size:
        raise ValueError(f"Slot of {size} bytes overflows by {len(data) - size} bytes")
    return data.ljust(size, b"\xff")


def graphics_banks(rules):
    """Lengths include each tile's attribute where the renderer expects one."""
    yield read("cards-8", 14280)  # 1
    yield read("cards-15", 12036)  # 2
    yield read("cards-24", 15147)  # 3
    yield read("portraits", 8902) + Path("build/score.bin").read_bytes()  # 4
    es, en = decks.words(0), decks.words(1)
    if len(es) != 19584 or len(en) != 19584:
        raise ValueError("Unexpected word deck length")
    yield es[:BANK]  # 5
    yield es[BANK:] + read("finale-glove", 11072)  # 6. Ending changes and glove.
    yield read("celebration", 11599)  # 7
    yield en[:BANK]  # 8
    # Bank 9. Native values are 48 x 16 pixels (12 tiles). Matching
    # one value never invalidates the other six or the glove sprites.
    values = b"".join(pictures.value(i) for i in range(47))
    menu = pad(en[BANK:] + values, 0x3300) + pictures.reading_switch() + pictures.opponent_labels()
    # The sign belongs to the B action in pause. The illustrated guide
    # draws the same sign directly into its own page, on white paper.
    yield pad(menu, 0x3B00) + pictures.stop_sign()
    # Bank 10. Rules, three English dialogue panels and two settings pages.
    pages = [pad(pictures.menu(en), 0xE00) for en in range(2)]
    yield rules + read("balloons-en", 3840) + b"".join(pages)
    yield pictures.cover(0) + pictures.cover(1)  # 11
    for en in range(2):  # 12, 13
        yield b"".join(pictures.guide(en, leaf) for leaf in range(3))
    # Bank 14. The special cards and the 40-tile alphabets keep their
    # previous addresses. Use the remaining space for the common HUD.
    special = bytearray(read("specials-hud", 2 * 0x9C0))
    for en in range(2):
        at = en * 0x9C0 + 0x600
        special[at : at + 640] = pictures.board_font(en)
    yield (
        special
        + pad(pictures.command_atlas(), 0x900)  # $5380
        + pad(pictures.badges(), 0x380)  # $5c80
        + pad(pictures.placeholders(), 0x180)  # $6000
        + pad(pictures.peek_eye(), 0x80)  # $6180
        + decks.miniatures()  # $6200
    )
    yield read("opening", 2 * 0x1300)  # 15, the two opening screens


def build(program):
    start = 10 * BANK
    end = start + 0xC00
    if len(program) != 16 * BANK or set(program[BANK:start] + program[end:]) - {0, 255}:
        raise ValueError("Program overlaps the native card or menu data")
    if not set(program[start:end]) - {0, 255}:
        raise ValueError("Expected the DOS rules at the start of bank 10")
    rom = bytearray(program[:BANK])
    for bank in graphics_banks(program[start:end]):
        rom.extend(pad(bank))
    if len(rom) != 16 * BANK or rom[0x143] != 0x80 or rom[0x147] != 0x19:
        raise ValueError("Expected a dual-mode 256 KiB MBC5 cartridge")
    rom[0x148] = 3
    rom[0x14D] = (-sum(rom[0x134:0x14D]) - 25) & 255
    rom[0x14E:0x150] = b"\0\0"
    rom[0x14E:0x150] = (sum(rom) & 65535).to_bytes(2, "big")
    return rom


if __name__ == "__main__":
    src, dst = map(Path, sys.argv[1:])
    cartridge = build(src.read_bytes())
    dst.write_bytes(cartridge)
    print(hashlib.sha256(cartridge).hexdigest(), dst)
