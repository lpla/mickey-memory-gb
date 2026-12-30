"""Pack the seven switchable 16 KiB banks. Bank zero belongs to the linker.

A block never spans banks, not even a full song. Generate the same layout
for C and for the final ROM, and reject overflow before starting GBDK.
"""

import hashlib
import sys
from pathlib import Path

import codec
import decks
import pictures
import score

BANK = 16384
RULES = 2048  # At the start of bank 1. See src/memory.c.
NATIVE = Path("native")
BUILD = Path("build")


def read(name, size):
    data = (NATIVE / (name + ".bin")).read_bytes()
    if len(data) != size:
        raise ValueError(f"{name}: expected {size} bytes, found {len(data)}")
    return data


def graphics():
    """Only keep the faces that the renderer can actually request.

    Each source deck holds four rows (portrait, name, object, label)
    followed by the back, luck and bomb. Lettering is now typeset from
    words.tsv and both special cards are localized, leaving rows 0 and
    2 and a single back here. All three are still direct VRAM uploads.
    """
    words = [decks.words(language) for language in range(2)]
    start = 0
    for size, pool, width, height in decks.SIZES:
        n = width * height // 64 * 17
        row = pool * n
        data = read(f"cards-{size}", 4 * row + 3 * n)
        yield f"CARDS_{size}", data[:row] + data[2 * row : 3 * row] + data[4 * row : 4 * row + n]
        cards = [deck[j : j + n] for deck in words for j in range(start, start + 2 * row, n)]
        yield f"WORDS_{size}", codec.series(cards, shared=True)
        start += 2 * row
    if any(len(deck) != start for deck in words):
        raise ValueError("Unexpected word deck size")
    yield "MINIATURES", decks.miniatures()

    # Every screen uses exactly one of these families. Decode the maps
    # and patterns together before switching the LCD to the new screen.
    logos = read("opening", 2 * 4864)
    menus = [pictures.menu(lang) for lang in range(2)]
    if any(len(page) > codec.PREFIX for page in menus):
        raise ValueError("The menu would overwrite the settings dictionary")
    yield (
        "PAGES",
        codec.series(
            [logos[:4864], logos[4864:]] + [pictures.cover(lang) for lang in range(2)] + menus
        ),
    )
    yield "LESSONS", codec.series([pictures.guide(lang, i) for lang in range(2) for i in range(3)])
    # The four examples are a star and bomb, a clock, a player and
    # a pairing. Preload them beside the menu so the LCD stays on.
    yield "VALUES", codec.series([pictures.value(i) for i in range(47)], True, [13, 28, 8, 2])
    # Row zero switches between the original label and the reading aid.
    # Preserve both lines after the menu buffer becomes a value dictionary.
    labels = bytearray()
    for menu in menus:
        labels.extend(menu[82:90] + menu[102:110])
    yield "READING", pictures.reading_switch() + labels
    yield "OPPONENTS", pictures.opponent_labels()
    yield "SIGN", pictures.stop_sign()
    special = bytearray(read("specials-hud", 2 * 0x9C0))
    for lang in range(2):
        at = lang * 0x9C0 + 0x600
        special[at : at + 640] = pictures.board_font(lang)
    yield "SPECIAL", special
    yield "COMMANDS", pictures.command_atlas()
    yield "BADGES", pictures.badges()
    yield "EMPTY_FACE", pictures.placeholders()
    yield "EYE", pictures.peek_eye()

    # The first 198 tiles of portraits are the old title layout. The
    # speech panels replace the 80 banner tiles but retain their colours.
    portraits = read("portraits", 8902)
    yield "PHOTO", portraits[198 * 17 : 390 * 17]
    yield "TYPE", portraits[390 * 17 : 390 * 17 + 56 * 16]
    ending = read("finale-glove", 11072)
    yield "GLOVE", ending[0x2780 + 56 * 16 :]
    changes = 0
    for _ in range(59):
        end = changes + 1 + 3 * ending[changes]
        for j in range(changes + 1, end, 3):
            offset = int.from_bytes(ending[j + 1 : j + 3], "little")
            if ending[j] >= 192 or offset % 17 or offset >= 287 * 17:
                raise ValueError("Invalid tile in the group photograph")
        changes = end
    if changes > 0x2780:
        raise ValueError("The closing animation overlaps the glove")
    yield "CHANGES", ending[:changes]
    # 287 distinct patterns (16 tile bytes + one palette byte).
    # Three Spanish balloons follow the last pattern. The old settings
    # art at the end of the source file has been superseded.
    celebration = read("celebration", 11599)
    boundary = 287 * 17
    yield "PATTERNS", celebration[:boundary]
    # The 80 banner attributes follow the 56 glyphs and 80 patterns.
    # A separate 16-byte tile at the end is not a colour attribute.
    attrs = 390 * 17 + (56 + 80) * 16
    banner = portraits[attrs : attrs + 80]
    if max(banner) > 7:
        raise ValueError("Unexpected palette in the speech panel")
    yield (
        "BALLOONS",
        codec.series(
            [
                panels[i : i + 1280] + banner
                for panels in (celebration[boundary : boundary + 3840], read("balloons-en", 3840))
                for i in (0, 1280, 2560)
            ]
        ),
    )


def prepare():
    blocks = dict(graphics())
    songs = [f"CUE_{i}" for i in range(7)]
    blocks.update((name, score.score(i)) for i, name in enumerate(songs))
    banks = [bytearray()] + [bytearray(RULES)] + [bytearray() for _ in range(6)]
    location = {}
    report = []
    # Largest first, then choose the tightest remaining fit. The header
    # lets the C code use names even when a text edit rearranges banks.
    for name in sorted(blocks, key=lambda k: -len(blocks[k])):
        raw = blocks[name]
        fits = [i for i in range(1, 8) if len(banks[i]) + len(raw) <= BANK]
        if not fits:
            raise ValueError(f"No room for {name} ({len(raw)} bytes)")
        i = max(fits, key=lambda j: len(banks[j]))
        address = 0x4000 + len(banks[i])
        location[name] = (i, address)
        banks[i].extend(raw)
        report.append(f"{i}  {address:04x}  {len(raw):5}  {name}\n")
    header = f"#define PREFIX_SIZE {codec.PREFIX}\n"
    for name in blocks:
        if name in songs:
            continue
        i, address = location[name]
        header += f"#define {name}_BANK {i}\n#define {name} ((const uint8_t *)0x{address:04x}u)\n"
    header += score.table(*zip(*(location[name] for name in songs)))
    for i, bank in enumerate(banks[1:], 1):
        report.append(f"{i}  free  {BANK - len(bank):5}\n")
    (BUILD / "banks.txt").write_text("".join(sorted(report)))
    (BUILD / "banks.bin").write_bytes(b"".join(b.ljust(BANK, b"\xff") for b in banks[1:]))
    (BUILD / "layout.h").write_text(header)


def finish():
    program = (BUILD / "program.gb").read_bytes()
    if len(program) != 8 * BANK or set(program[BANK + RULES :]) - {0, 255}:
        raise ValueError("Program overlaps cartridge artwork")
    if not set(program[BANK : BANK + RULES]) - {0, 255}:
        raise ValueError("Missing card rules in bank 1")
    symbols = {}
    for line in (BUILD / "program.noi").read_text().splitlines():
        if line.startswith("DEF "):
            _, name, value = line.split()
            symbols[name] = int(value, 16)
    rules_end = symbols["l__CODE_1"]
    fixed_end = symbols["s__GSFINAL"] + symbols["l__GSFINAL"]
    if rules_end > RULES or fixed_end > BANK:
        raise ValueError("Linked code exceeds the reserved ROM space")
    rom = bytearray(program[:BANK] + (BUILD / "banks.bin").read_bytes())
    rom[BANK : BANK + RULES] = program[BANK : BANK + RULES]
    if len(rom) != 8 * BANK or rom[0x143] != 0x80 or rom[0x147:0x14A] != b"\x19\x02\x00":
        raise ValueError("Expected a dual-mode 128 KiB MBC5 cartridge without RAM")
    rom[0x14D] = (-sum(rom[0x134:0x14D]) - 25) & 255
    rom[0x14E:0x150] = b"\0\0"
    rom[0x14E:0x150] = (sum(rom) & 65535).to_bytes(2, "big")
    path = BUILD / "Mickey.gb"
    path.write_bytes(rom)
    free = [
        int(line.split()[2])
        for line in (BUILD / "banks.txt").read_text().splitlines()
        if "free" in line
    ]
    print(
        f"128 KiB ROM. Free space: {BANK - fixed_end} bytes fixed, "
        f"{sum(free)} banked (largest {max(free)}), "
        f"{RULES - rules_end} reserved for rules."
    )
    print(hashlib.sha256(rom).hexdigest(), path)


if __name__ == "__main__":
    {"prepare": prepare, "finish": finish}[sys.argv[1]]()
