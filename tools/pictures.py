"""Compile pictorial controls using the same assets in both languages.

Keep pixels and typography here, away from the SM83 input path. No tiles
are generated on the handheld. Settings need twelve tiles per value, a
map for the seven rows and a single, permanently resident illustration.
"""

from pixels import Canvas, native
from symbols import mark


def button(c, key, cx, cy=8, face=3, ink=0):
    """Round action key, or a long Start / Select key."""
    width = {"START": 37, "SELECT": 42}.get(key, 13)
    for i, inset in enumerate([4, 2, 1, 1, 0, 0, 0, 0, 0, 1, 1, 2, 4]):
        c.rect(cx - width // 2 + inset, cy - 6 + i, width - 2 * inset, 1, face)
    c.text(cx, cy - 3, key, ink, True)


def arrow(c, x, y, ink=3, right=True):
    for i in range(5):
        c.rect(x + (i if right else -i), y + i - 4, 1, 9 - 2 * i, ink)


def stack(c, size, ink=3):
    """Draw the 4×2, 5×3 or 6×4 deal in the first 24 pixels."""
    columns, rows = 4 + size, 2 + size
    x = 12 - columns * 2
    for r in range(rows):
        for k in range(columns):
            c.rect(x + k * 4, 8 - (rows * 3) // 2 + r * 3, 3, 2, ink)


def role(c, player, at, cy=8):
    if player < 2:
        mark(c, "person", at, cy)
    else:
        mark(c, ("goofy", "daisy", "mickey")[player - 2], at, cy)


def value(index):
    """These indices are shared with option_picture() in main.c."""
    c = Canvas(48, 16)
    if index < 5:
        # Keep the association separate from the SELECT picture aid.
        # Reading practice never changes what constitutes a pair.
        symbol = ("abc", "car", "ears", "car", "ears")[index]
        mark(c, symbol, 8)
        mark(c, "abc" if index >= 3 else symbol, 40)
        c.rect(21, 7, 6, 2, 3)
        c.rect(23, 5, 2, 6, 3)
    elif index < 8:
        size = index - 5
        stack(c, size)
        c.text(36, 5, ("8", "15", "24")[size], center=True)
    elif index < 13:
        n = index - 8
        if not n:
            role(c, 0, 24)
        else:
            role(c, 0, 8)
            c.rect(20, 7, 6, 2, 2)
            c.rect(22, 5, 2, 6, 2)
            role(c, n, 39)
    elif index < 25:
        lucky, bombs = [(0, 0), (0, 2), (0, 4), (2, 0), (2, 2), (4, 0)][(index - 13) % 6]
        mark(c, "star", 6)
        c.text(14, 5, str(lucky + (index >= 19)))
        mark(c, "bomb", 31)
        c.text(41, 5, str(bombs))
    elif index < 28:
        mark(c, "sand", 7)
        for i in range(28 - index):
            c.rect(15 + i * 4, 4, 3, 8, 2)
        c.text(29, 5, str(28 - index) + "S")
    elif index < 45:
        mark(c, "watch", 7)
        if index == 44:
            mark(c, "play", 31)
        elif index == 43:
            mark(c, "infinity", 31)
        else:
            # The repeated times in the original list are intentional.
            seconds = (5, 10, 15, 20, 30, 60, 15, 120, 900, 20, 180, 1200, 30, 240, 1800)[
                index - 28
            ]
            c.text(32, 5, f"{seconds // 60:02}:{seconds % 60:02}", center=True)
    else:
        if index == 47:
            mark(c, "mute", 24)
        else:
            mark(c, "music" if index == 45 else "console", 7)
            c.text(32, 5, "PCM" if index == 45 else "GB", center=True)
    return c.blocks()


def menu(en):
    # The seven replaceable patches use tiles 172..255. Store a complete
    # name table so changing a value never requires moving any letters.
    c = Canvas(160, 144)
    c.paint(0, 0, native("portraits")[390 * 17 + 56 * 16 :], 20, 4)
    c.rect(56, 0, 104, 32, 0)
    for y in range(4):
        c.pal[20 * y + 7 : 20 * y + 20] = bytes([0] * 13)
    c.rect(59, 4, 99, 24, 3)
    c.rect(57, 6, 103, 20, 3)
    mark(c, "pad", 67, 16, (3, 2, 1, 0))
    button(c, "A", 85, 16, 0, 3)
    mark(c, "play", 99, 16, (3, 2, 1, 0))
    button(c, "B", 125, 16, 0, 3)
    mark(c, "return", 143, 16, (3, 2, 1, 0))
    labels = (
        ("PAREJAS", "CARTAS", "JUGADORES", "ESPECIAL", "VER PAREJA", "RELOJ", "SONIDO"),
        ("PAIRS", "CARDS", "PLAYERS", "SPECIALS", "SHOW PAIR", "TIMER", "SOUND"),
    )[en]
    for i, label in enumerate(labels):
        y = 32 + 16 * i
        c.rect(0, y, 160, 1, 2)
        c.rect(0, y + 15, 160, 1, 1)
        w = c.text(19, y + 4, label if i != 2 else "")
        assert w <= 69
        c.rect(96, y, 48, 16, 0)
        for row in (0, 1):
            p = (4 + 2 * i + row) * 20 + 12
            c.pal[p : p + 6] = bytes([4 if i else 5] * 6)
    page = bytearray(c.page(138))
    page.extend(bytes(34 * 16))
    for i in range(7):
        for row in (0, 1):
            p = (4 + 2 * i + row) * 20 + 12
            if i == 2:
                page[p - 10 : p - 1] = bytes(range(138 + 9 * row, 147 + 9 * row))
            page[p : p + 6] = bytes(range(172 + 12 * i + 6 * row, 178 + 12 * i + 6 * row))
    return page


def strip(action):
    """One resident HUD atlas, indexed by event. Ink 2 is warm yellow."""
    c = Canvas(160, 16)
    if action < 2:
        # Aligned pairs of tiles let the two A buttons share patterns.
        # Leave the B group empty once this player has used the preview.
        mark(c, "pad", 8)
        button(c, "A", 25)
        mark(c, "flip", 39)
        if action == 0:
            button(c, "B", 56)
            mark(c, "eye", 71)
            # Tiles 10..12 on both rows take the current board shape.
        button(c, "START", 126)
        mark(c, "pause", 152)
    elif action == 2:
        mark(c, "console", 66)
        for x in (82, 90, 98):
            c.rect(x, 8, 3, 3, 2)
    else:
        # PAIR, MISMATCH, EXPLOSION, DOUBLE_LUCK, WILD.
        icon = ("tick", "cross", "bomb", "star", "star")[action - 3]
        mark(c, icon, 32, inks=(0, 2, 1, 3))
        if action in (3, 6, 7):
            c.rect(52, 7, 7, 2, 2)
            c.rect(55, 5, 2, 6, 2)
            c.text(63, 5, "20" if action == 6 else "10")
        else:
            mark(c, "return", 64)
        button(c, "A", 113)
        mark(c, "play", 128, inks=(0, 1, 2, 2))
    return c


def command_atlas():
    """Tiles 114..119 vary with the deal. The rest are shared.

    The first six tiles show exactly the same grid as the Cards row.
    The dimensions stay fixed for a whole deal. Load the diagram once
    in draw_board() and let scoreboard() show or hide it via the map.
    """
    boards = bytearray()
    for size in range(3):
        c = Canvas(24, 16)
        stack(c, size, ink=2)
        boards += c.blocks()
    patterns = {}
    maps = bytearray()
    for i in range(8):
        for n, tile in enumerate(strip(i).tiles()):
            row, col = divmod(n, 20)
            if i == 0 and 10 <= col < 13:
                assert not any(tile), "B or Start overlaps the preview grid"
                maps.append(114 + 3 * row + col - 10)
            else:
                maps.append(120 + patterns.setdefault(tile, len(patterns)))
    # The waiting player must recognize when to pass the console.
    # Aim a pair of solid pointers at the current seat. Reuse menu
    # portraits in the other seat, with the same geometry on DMG.
    for rival in range(1, 5):
        for turn in (0, 1):
            c = Canvas(80, 16)
            mark(c, "person", 24)
            role(c, rival, 56)
            x = 56 if turn else 24
            arrow(c, x - 15, 8)
            arrow(c, x + 15, 8, right=False)
            for tile in c.tiles():
                maps.append(120 + patterns.setdefault(tile, len(patterns)))
    if len(patterns) > 95:
        raise ValueError(f"{len(patterns)} tiles in control strip")
    # Tile 215 holds Á. Tile 233, formerly the accent, is the pawn.
    accent = native("specials-hud")[0x600 + 17 * 16 : 0x600 + 18 * 16]
    return boards + b"".join(patterns).ljust(95 * 16, b"\0") + accent + maps


def board_font(language):
    """Use a pawn for the score and one IT ligature for KIT.

    This alphabet is shared by the two tile-addressing modes. During
    preview every single slot below 216 may contain a card.
    """
    offset = language * 0x9C0 + 0x600
    font = bytearray(native("specials-hud")[offset : offset + 640])
    for key, rows in {
        "Q": "00333000 00333000 00030000 03333300 03333300 00333000 00303000 03303300",
        "X": "33333333 03000300 03000300 03000300 03000300 03000300 33300300 00000000",
    }.items():
        if key == "X" and not language:
            continue  # Spanish uses tile X for accented I.
        c = Canvas(8, 8)
        c.stamp(0, 0, rows.split())
        start = (ord(key) - 64) * 16
        font[start : start + 16] = c.blocks()
    return font


def badges():
    """Objects with transparent borders on the score and pause screens.

    OBJ ink zero is transparent. The other three inks are light, gold
    and dark, independently of the background's eight palettes.
    """
    tiles = bytearray()
    for icon in (
        "A",
        "B",
        "trophy",
        "watch",
        "person",
        "pause",
        "sand",
        "play",
        "return",
        "again",
        "menu",
        "goofy",
        "daisy",
        "mickey",
    ):
        c = Canvas(16, 16)
        if icon in ("A", "B"):
            button(c, icon, 8, 8, 1, 3)
        elif icon == "play":
            # Give the safe action some weight next to the STOP sign.
            for y in range(14):
                c.rect(2, 1 + y, 2 + 2 * min(y, 13 - y), 1, 2)
        elif icon in ("goofy", "daisy", "mickey"):
            role(c, 2 + ("goofy", "daisy", "mickey").index(icon), 8)
            # Restore the light paper inside the dark outline. OBJ
            # colour zero is transparent outside the silhouette.
            for row in c.rows:
                colored = [i for i, p in enumerate(row) if p]
                if colored:
                    for x in range(min(colored), max(colored) + 1):
                        row[x] = (1, 2, 2, 3)[row[x]]
        else:
            mark(c, icon, 8, inks=(0, 1, 2, 2))
        tiles += c.blocks()
    return tiles


def placeholders():
    """A missing choice is not a third playable card. Use an empty
    outline, with ABC in place of a hidden dictionary illustration."""
    data = bytearray()
    for strict in (0, 1):
        c = Canvas(24, 24, 0, 2)
        for k in (3, 19):
            for d in (4, 8, 12, 16):
                c.rect(k, d, 1, 3, 2)
        for k in (1, 22):
            for d in (5, 9, 13, 17):
                c.rect(d, k, 3, 1, 2)
        if strict:
            mark(c, "abc", 12, 12)
        else:
            c.stamp(
                9,
                8,
                ["022220", "220022", "000022", "000220", "002200", "002200", "000000", "002200"],
            )
        data += c.blocks() + c.pal
    return data


def cover(en):
    c = Canvas(160, 144)
    c.page_art(native("covers")[en * 4864 :])
    # Keep the portrait, wordmark and language line. Separate the action
    # area by grouping the round button, picture and its optional label.
    c.rect(0, 96, 160, 16, 0)
    c.pal[240:280] = bytes([2]) * 40
    button(c, "A", 10, 104)
    mark(c, "play", 26, 104, (0, 1, 2, 2))
    c.text(36, 101, "PLAY" if en else "JUGAR")
    button(c, "B", 91, 104)
    mark(c, "book", 108, 104, (0, 1, 2, 2))
    c.text(121, 101, "HELP" if en else "AYUDA")
    return c.page().ljust(0x1300, b"\0")


def stop_sign(paper=False):
    """The octagon in MAIN.PAK frame 39 is 32 × 26. Keep its width,
    drop the two shadow rows and center the narrow letters on 4 × 3
    tiles. A white rim against dark ink keeps the stop shape on DMG.
    The corners match the felt in pause and the paper in the guide.
    """
    sign = Canvas(32, 24, 3 if paper else 0, 7)
    for y in range(24):
        edge = min(y, 23 - y)
        for start, ink in ((0, 1), (1, 3), (2, 1)):
            if edge >= start:
                x = max(start, 7 + start - edge)
                sign.rect(x, y, 32 - 2 * x, 1, ink)
    mark(sign, "stop", 16, 12)
    return sign.blocks() + sign.pal


def peek_eye():
    """The very same eye as on the control strip, above the open cards' caption."""
    eye = Canvas(16, 16)
    mark(eye, "eye", 8)
    return eye.blocks()


def guide(en, leaf):
    """Three picture examples, one per existing page. Keep short captions
    for readers, but show an actual match, a peek and the special cards."""
    c = Canvas(160, 144, 3, 2)
    c.rect(0, 0, 160, 16, 0)
    c.rect(0, 128, 160, 16, 0)
    labels = (
        ("BUSCA PAREJAS", "VER TODAS", "SUERTE Y BOMBAS"),
        ("FIND PAIRS", "SEE ALL CARDS", "LUCK AND BOMBS"),
    )[en]
    c.text(8, 5, labels[leaf])
    c.text(141, 5, str(leaf + 1) + "/3", 3, True)

    def line(y, es, english):
        c.text(80, y, english if en else es, 0, True)

    def show(x, y, card):
        c.paint(x, y, native("cards-24")[card * 153 :], 3, 3)

    dark = (3, 2, 1, 0)
    if not leaf:
        mark(c, "pad", 16, 36, dark)
        button(c, "A", 38, 36, 0, 3)
        show(7, 3, 96)
        arrow(c, 86, 36, 0)
        show(12, 3, 0)
        show(16, 3, 0)
        line(53, "MUEVE Y GIRA DOS CARTAS", "MOVE AND FLIP TWO CARDS")
        for y, card, sign in ((9, 0, "tick"), (12, 1, "cross")):
            show(3, y, 0)
            show(8, y, card)
            arrow(c, 99, y * 8 + 12, 0)
            mark(c, sign, 128, y * 8 + 12, dark)
    elif leaf == 1:
        # Two complete boards, before and after the same button press.
        # Real backs and two pairs connect the eye to the effect of B.
        for k, face in enumerate((0, 1, 1, 0)):
            dx, y = 3 * (k % 2), 3 + 3 * (k // 2)
            show(1 + dx, y, 96)
            show(13 + dx, y, face)
        button(c, "B", 71, 37, 0, 3)
        mark(c, "eye", 88, 37, dark)
        c.rect(66, 54, 24, 3, 0)
        arrow(c, 90, 55, 0)
        line(77, "UNA VEZ POR JUGADOR", "ONCE PER PLAYER")
        button(c, "START", 25, 100, 0, 3)
        mark(c, "pause", 53, 100, dark)
        button(c, "A", 73, 100, 0, 3)
        mark(c, "play", 88, 100, dark)
        button(c, "B", 108, 100, 0, 3)
        c.paint(15, 11, stop_sign(paper=True), 4, 3)
        line(116, "PAUSA / SEGUIR / SALIR", "PAUSE / RESUME / EXIT")
    else:
        for i, (kind, icon, result, word) in enumerate(
            (
                (0, "star", "tick", "LUCK" if en else "SUERTE"),
                (1, "bomb", "cross", "BOMB" if en else "BOMBA"),
            )
        ):
            col = 2 + 10 * i
            start = en * 0x9C0 + 1224 + 153 * kind
            c.paint(col, 3, native("specials-hud")[start:], 3, 3)
            mark(c, icon, col * 8 + 39, 36, dark)
            c.text(col * 8 + 20, 54, word, 0, True)
            mark(c, result, col * 8 + 20, 75, dark)
        line(92, "SUERTE BUSCA LA PAREJA", "LUCK FINDS THE TWIN")
        line(107, "BOMBA PIERDE EL TURNO", "A BOMB ENDS YOUR TURN")
    button(c, "B", 11, 136)
    mark(c, "return", 29, 136)
    c.text(41, 133, "BACK" if en else "VOLVER")
    button(c, "A", 97, 136)
    mark(c, "play", 113, 136)
    c.text(122, 133, ("NEXT" if en else "SIGUE") if leaf < 2 else ("PLAY" if en else "JUGAR"))
    return c.page().ljust(0x1300, b"\0")


def reading_switch():
    """When the deck contains words this replaces the first row label."""
    rows = bytearray()
    for strict in (False, True):
        c = Canvas(64, 16)
        button(c, "SELECT", 23)
        mark(c, "abc" if strict else "picture", 55)
        c.rect(0, 0, 64, 1, 2)
        c.rect(0, 15, 64, 1, 1)
        rows += c.blocks()
    return rows + bytes(range(156, 172))


def opponent_labels():
    # Keep an explicit name with the small CPU portrait. The two human
    # options use the same one-person and two-person signs in both menus.
    output = bytearray()
    for name in ("JUGADORES", "PLAYERS", "GOOFY", "DAISY", "MICKEY"):
        c = Canvas(72, 16)
        c.rect(0, 0, 72, 1, 2)
        c.rect(0, 15, 72, 1, 1)
        c.text(3, 4, name)
        output += c.blocks()
    return output
