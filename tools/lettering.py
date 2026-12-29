"""Pixel lettering for the paper cards, in reading order.

Each block starts with the letters it contains. The columns below are
individual glyphs. A dot leaves the paper clear, a hash prints one dot
of ink. Do not trim the rows above a lowercase letter or below a 'p'.
They put the letters on a common baseline.
"""


def _read(sheet):
    glyphs = {}
    for block in sheet.strip().split("\n\n"):
        label, *rows = block.splitlines()
        label = label.strip()
        shapes = [row.split() for row in rows]
        if any(len(row) != len(label) for row in shapes):
            raise ValueError(f"Missing column in {label}")
        for letter, glyph in zip(label, zip(*shapes)):
            if len(set(map(len, glyph))) != 1 or set("".join(glyph)) - {"#", "."}:
                raise ValueError(f"Invalid bitmap for {letter}")
            glyphs[letter] = glyph
    return glyphs


# Short titles have room for a heavy stroke and a long descender.
DISPLAY = _read("""
    ABCDFG
    ..####.. ######.. ..#####. #####... ####### ..#####.
    .######. #######. .####### ######.. ####### .#######
    ###..### ##...### ###...## ##..###. ##..... ###...##
    ##....## ##....## ##...... ##...### ##..... ##......
    ##....## #######. ##...... ##....## ######. ##..####
    ######## #######. ##...... ##....## ######. ##..####
    ######## ##....## ##...... ##...### ##..... ##....##
    ##....## ##...### ###...## ##..###. ##..... ###..###
    ##....## #######. .####### ######.. ##..... .#######
    ##....## ######.. ..#####. #####... ##..... ..#####.
    ........ ........ ........ ........ ....... ........
    ........ ........ ........ ........ ....... ........
    ........ ........ ........ ........ ....... ........

    HJKLMN
    ##....## ..##### ##....## ##..... ##.....## ##....##
    ##....## ..##### ##...### ##..... ###...### ###...##
    ##....## ....##. ##..###. ##..... ####.#### ####..##
    ##....## ....##. ##.###.. ##..... ######### ####..##
    ######## ....##. #####... ##..... ##.###.## ##.##.##
    ######## ....##. #####... ##..... ##..#..## ##.##.##
    ##....## ....##. ##.###.. ##..... ##.....## ##..####
    ##....## ##..##. ##..###. ##..... ##.....## ##..####
    ##....## ######. ##...### ####### ##.....## ##...###
    ##....## .####.. ##....## ####### ##.....## ##....##
    ........ ....... ........ ....... ......... ........
    ........ ....... ........ ....... ......... ........
    ........ ....... ........ ....... ......... ........

    PSTWZ
    ######.. ..#####. ######## ##.....## ########
    #######. .####### ######## ##.....## ########
    ##...### ###...## ...##... ##.....## .....###
    ##....## ###..... ...##... ##.....## ....###.
    ##...### .#####.. ...##... ##..#..## ...###..
    #######. ..#####. ...##... ##.###.## ..###...
    ######.. .....### ...##... ######### .###....
    ##...... ##...### ...##... ####.#### ###.....
    ##...... #######. ...##... ###...### ########
    ##...... .#####.. ...##... ##.....## ########
    ........ ........ ........ ......... ........
    ........ ........ ........ ......... ........
    ........ ........ ........ ......... ........

    abcdefh
    ....... ##..... ...... .....## ....... ..### ##.....
    ....... ##..... ...... .....## ....... .#### ##.....
    ....... ##..... ...... .....## ....... .##.. ##.....
    .#####. ######. .####. .###### .#####. ##### ######.
    ####### ####### ###### ####### ####### ##### #######
    .....## ##...## ##.... ##...## ##...## .##.. ##...##
    .###### ##...## ##.... ##...## ####### .##.. ##...##
    ##...## ##...## ##.... ##...## ##..... .##.. ##...##
    ####### ####### ###### ####### ####### .##.. ##...##
    .###.## ######. .####. .###### .#####. .##.. ##...##
    ....... ....... ...... ....... ....... ..... .......
    ....... ....... ...... ....... ....... ..... .......
    ....... ....... ...... ....... ....... ..... .......

    iklmnop
    ## ##..... ##. ......... ....... ....... .......
    ## ##..... ##. ......... ....... ....... .......
    .. ##..... ##. ......... ....... ....... .......
    ## ##...## ##. ####.###. ##.###. .#####. ######.
    ## ##..##. ##. ######### ####### ####### #######
    ## #####.. ##. ##..##.## ###..## ##...## ##...##
    ## ####... ##. ##..##.## ##...## ##...## ##...##
    ## #####.. ##. ##..##.## ##...## ##...## ##...##
    ## ##.###. ### ##..##.## ##...## ####### #######
    ## ##..### .## ##..##.## ##...## .#####. ######.
    .. ....... ... ......... ....... ....... ##.....
    .. ....... ... ......... ....... ....... ##.....
    .. ....... ... ......... ....... ....... ##.....

    rstuyz
    ...... ...... ..... ....... ....... .....
    ...... ...... .##.. ....... ....... .....
    ...... ...... .##.. ....... ....... .....
    ##.### .##### ##### ##...## ##...## #####
    ###### ###### ##### ##...## ##...## #####
    ###... ##.... .##.. ##...## ##...## ..##.
    ##.... .####. .##.. ##...## ##...## .##..
    ##.... ....## .##.. ##...## ##...## ##...
    ##.... ###### .#### ####### ####### #####
    ##.... #####. ..### .###.## .###### #####
    ...... ...... ..... ....... .....## .....
    ...... ...... ..... ....... ####### .....
    ...... ...... ..... ....... .#####. .....
""")

# A narrower companion for longer words on the same board.
TALL = _read("""
    BCDFGHJMPST
    ####. .#### ###.. ##### .#### ##.## ..### ##...## ####. .#### ######
    ##### ##### ####. ##### ##### ##.## ..### ###.### ##### ##### ######
    ##.## ##... ##.## ##... ##... ##.## ...## ####### ##.## ##... ..##..
    ##.## ##... ##.## ##... ##... ##.## ...## ####### ##.## ##... ..##..
    ####. ##... ##.## ####. ##... ##### ...## ##.#.## ##### ####. ..##..
    ####. ##... ##.## ####. ##.## ##### ...## ##...## ####. .#### ..##..
    ##.## ##... ##.## ##... ##.## ##.## ...## ##...## ##... ...## ..##..
    ##.## ##... ##.## ##... ##.## ##.## ##.## ##...## ##... ...## ..##..
    ##### ##### ####. ##... ##### ##.## ##### ##...## ##... ##### ..##..
    ####. .#### ###.. ##... .#### ##.## .###. ##...## ##... ####. ..##..
    ..... ..... ..... ..... ..... ..... ..... ....... ..... ..... ......
    ..... ..... ..... ..... ..... ..... ..... ....... ..... ..... ......
    ..... ..... ..... ..... ..... ..... ..... ....... ..... ..... ......

    abcdefhikl
    .... ##.. .... ..## .... ..## ##.. ## ##.. ##
    .... ##.. .... ..## .... .### ##.. ## ##.. ##
    .... ##.. .... ..## .... .##. ##.. .. ##.. ##
    ###. ###. .### .### .##. #### ###. ## ##.# ##
    #### #### #### #### #### #### #### ## ##.# ##
    ..## ##.# ##.. #..# #..# .##. ##.# ## ###. ##
    #### ##.# ##.. #..# #### .##. ##.# ## ###. ##
    #.## ##.# ##.. #..# ##.. .##. ##.# ## ###. ##
    #### #### #### #### #### .##. ##.# ## ##.# ##
    .### ###. .### .### .### .##. ##.# ## ##.# ##
    .... .... .... .... .... .... .... .. .... ..
    .... .... .... .... .... .... .... .. .... ..
    .... .... .... .... .... .... .... .. .... ..

    mnoprstuyz
    ...... .... .... .... ... .... .... .... .... ....
    ...... .... .... .... ... .... .##. .... .... ....
    ...... .... .... .... ... .... .##. .... .... ....
    #####. ###. .##. ###. #.# .### #### #..# ##.# ####
    ###### #### #### #### ### #### #### #..# ##.# ####
    ##.#.# ##.# #..# #..# ##. ##.. .##. #..# ##.# ..##
    ##.#.# ##.# #..# #..# ##. .##. .##. #..# ##.# .##.
    ##.#.# ##.# #..# #..# ##. ..## .##. #..# ##.# ##..
    ##.#.# ##.# #### #### ##. #### .### #### #### ####
    ##.#.# ##.# .##. ###. ##. ###. ..## .### .### ####
    ...... .... .... ##.. ... .... .... .... ..## ....
    ...... .... .... ##.. ... .... .... .... #### ....
    ...... .... .... ##.. ... .... .... .... ###. ....
""")

# Capital letters on the labels and the initial above each 15-card caption.
CAPITALS = _read("""
    ABCDEFGHIJKLM
    .##. ###. .### ###. #### #### .### #..# ### .### #..# #... #...#
    #..# #..# #... #..# #... #... #... #..# .#. ...# #..# #... ##.##
    #..# #..# #... #..# #... #... #... #..# .#. ...# #.#. #... #.#.#
    #### ###. #... #..# ###. ###. #.## #### .#. ...# ##.. #... #.#.#
    #..# #..# #... #..# #... #... #..# #..# .#. ...# #.#. #... #...#
    #..# #..# #... #..# #... #... #..# #..# .#. #..# #.#. #... #...#
    #..# ###. .### ###. #### #... .### #..# ### .##. #..# #### #...#

    NOPQRSTUVWXYZ
    #..# .##. ###. .##. ###. .### ### #..# #...# #...# #..# #..# ####
    #..# #..# #..# #..# #..# #... .#. #..# #...# #...# #..# #..# ...#
    ##.# #..# #..# #..# #..# #... .#. #..# #...# #...# .##. #..# ...#
    #.## #..# ###. #..# ###. .##. .#. #..# #...# #.#.# .##. .##. ..#.
    #..# #..# #... #..# ##.. ...# .#. #..# .#.#. #.#.# .##. ..#. .#..
    #..# #..# #... #.#. #.#. ...# .#. #..# .#.#. #.#.# #..# ..#. #...
    #..# .##. #... .#.# #..# ###. .#. .##. ..#.. .#.#. #..# ..#. ####
""")

# These narrower capitals keep a six-letter word on a single line.
CONDENSED = _read("""
    ABCDEFGHIJKLM
    .#. ##. .## ##. ### ### .## #.# # ### #.# #.. #.#
    #.# #.# #.. #.# #.. #.. #.. #.# # ..# #.# #.. ###
    #.# #.# #.. #.# #.. #.. #.. #.# # ..# #.# #.. ###
    ### ##. #.. #.# ##. ##. #.# ### # ..# ##. #.. #.#
    #.# #.# #.. #.# #.. #.. #.# #.# # ..# #.# #.. #.#
    #.# #.# #.. #.# #.. #.. #.# #.# # #.# #.# #.. #.#
    #.# ##. .## ##. ### #.. .## #.# # .#. #.# ### #.#

    NOPQRSTUVWXYZ
    #.# .#. ##. .#. ##. .## ### #.# #.# #.# #.# #.# ###
    #.# #.# #.# #.# #.# #.. .#. #.# #.# #.# #.# #.# ..#
    ### #.# #.# #.# #.# #.. .#. #.# #.# #.# #.# #.# ..#
    ### #.# ##. #.# ##. .#. .#. #.# #.# #.# .#. #.# .#.
    ### #.# #.. #.# ##. ..# .#. #.# #.# ### #.# .#. #..
    #.# #.# #.. ### #.# ..# .#. #.# #.# ### #.# .#. #..
    #.# .#. #.. .## #.# ##. .#. ### .#. #.# #.# .#. ###
""")

# The third line of a long name leaves room for five rows of ink.
MICRO = _read("""
    ABCDEFGHIJKLM
    .#. ##. .## ##. ### ### .## #.# # ..# #.# #.. #.#
    #.# #.# #.. #.# #.. #.. #.. #.# # ..# #.# #.. ###
    ### ##. #.. #.# ##. ##. #.# ### # ..# ##. #.. ###
    #.# #.# #.. #.# #.. #.. #.# #.# # #.# #.# #.. #.#
    #.# ##. .## ##. ### #.. .## #.# # .#. #.# ### #.#

    NOPQRSTUVWXYZ
    ##. .#. ##. .#. ##. .## ### #.# #.# #.# #.# #.# ###
    #.# #.# #.# #.# #.# #.. .#. #.# #.# #.# #.# #.# ..#
    ### #.# ##. #.# ##. .#. .#. #.# #.# ### .#. .#. .#.
    #.# #.# #.. ### #.# ..# .#. #.# #.# ### #.# .#. #..
    #.# .#. #.. .## #.# ##. .#. ### .#. #.# #.# .#. ###
""")
MICRO[" "] = ("..",) * 5

# Mixed case for longer titles and for the second half of a 15-card face.
LOWER = _read("""
    abcdefghijklm
    .... #... .... ...# .... ..## .... #... # .# #... #. .....
    .... #... .... ...# .... .#.. .... #... . .. #... #. .....
    ###. ###. .### .### .##. #... .### ###. # .# #..# #. ##.#.
    ...# #..# #... #..# #..# ###. #..# #..# # .# #.#. #. #.#.#
    .### #..# #... #..# #### #... #..# #..# # .# ##.. #. #.#.#
    #..# #..# #... #..# #... #... #..# #..# # .# #.#. #. #.#.#
    .### ###. .### .### .### #... .### #..# # .# #..# .# #.#.#
    .... .... .... .... .... .... ...# .... . .# .... .. .....
    .... .... .... .... .... .... ###. .... . #. .... .. .....

    nopqrstuvwxyz
    .... .... .... .... ... .... .#. .... ... ..... ... .... ....
    .... .... .... .... ... .... .#. .... ... ..... ... .... ....
    ###. .##. ###. .### #.# .### ### #..# #.# #...# #.# #..# ####
    #..# #..# #..# #..# ##. #... .#. #..# #.# #...# #.# #..# ...#
    #..# #..# #..# #..# #.. .##. .#. #..# #.# #.#.# .#. #..# ..#.
    #..# #..# #..# #..# #.. ...# .#. #..# #.# #.#.# #.# #..# .#..
    #..# .##. ###. .### #.. ###. ..# .### .#. .#.#. #.# .### ####
    .... .... #... ...# ... .... ... .... ... ..... ... ...# ....
    .... .... #... ...# ... .... ... .... ... ..... ... ###. ....
""")

SMALL = _read("""
    abcdefghijklm
    ... #.. ... ..# ... ..# ... #.. # .# #.. # ...
    ... #.. ... ..# ... .#. ... #.. . .. #.. # ...
    ##. ##. .## .## .#. #.. .## ##. # .# #.# # ###
    ..# #.# #.. #.# #.# ##. #.# #.# # .# ##. # ###
    .## #.# #.. #.# ### #.. #.# #.# # .# ##. # #.#
    #.# #.# #.. #.# #.. #.. #.# #.# # .# #.# # #.#
    ### ##. .## .## .## #.. .## #.# # .# #.# # #.#
    ... ... ... ... ... ... ..# ... . .# ... . ...
    ... ... ... ... ... ... ##. ... . #. ... . ...

    nopqrstuvwxyz
    ... ... ... ... .. ... #. ... ... ... ... ... ...
    ... ... ... ... .. ... ## ... ... ... ... ... ...
    ##. .#. ##. .## ## .## ## #.# #.# #.# #.# #.# ###
    #.# #.# #.# #.# #. #.. #. #.# #.# #.# #.# #.# ..#
    #.# #.# #.# #.# #. .#. #. #.# #.# #.# .#. #.# .#.
    #.# #.# #.# #.# #. ..# #. #.# #.# ### #.# #.# #..
    #.# .#. ##. .## #. ##. .# ### .#. #.# #.# .## ###
    ... ... #.. ..# .. ... .. ... ... ... ... ..# ...
    ... ... #.. ..# .. ... .. ... ... ... ... ##. ...
""")


# Height is set by the source artwork. In TILE_W and TILE_N the largest
# words have an outline, the middle size has an initial, and only the
# smallest cards use uppercase labels. All of this runs on the host.
ACCENTS = str.maketrans("ÁÉÍÓáéíó", "AEIOaeio")
SHORT = ({**CAPITALS, **LOWER}, {**CAPITALS, **SMALL}, {**CONDENSED, **SMALL})
TITLES = (DISPLAY, TALL, *SHORT)
# The very longest lines get a narrow L, J or E before we break
# a word. Keep the larger counters in the other letters.
THIN = {**CONDENSED, "L": ("#.",) * 6 + ("##",), "J": (".#",) * 6 + ("##",)}
LABELS = (CAPITALS, CONDENSED, THIN, {**THIN, "E": ("##", "#.", "#.", "##", "#.", "#.", "##")})
NARROW_MICRO = {**MICRO, "E": ("##", "#.", "##", "#.", "##")}


def line(text, faces, width):
    """Choose one face for the whole line and return the dots to print.
    Count the gap between letters and their actual ink widths so
    a narrow i can give its neighbours more room at the same size."""
    plain = text.translate(ACCENTS)
    for face in faces:
        if any(ch not in face for ch in plain):
            continue
        length = sum(len(face[c][0]) + 1 for c in plain) - 1
        # On the six-letter FRUTAS label the foot of the T can sit
        # next to the slope of the A. Neither row joins the letters.
        tuck = face is CONDENSED and length > width
        if length - (text.count("TA") if tuck else 0) > width:
            continue
        points = set()
        x = 0
        for n, (letter, key) in enumerate(zip(text, plain)):
            if tuck and text[n - 1 : n + 1] == "TA":
                x -= 1
            glyph = face[key]
            w = len(glyph[0])
            # Keep the acute above the x-height. On í it replaces the dot.
            if letter != key:
                top = next(i for i, row in enumerate(glyph) if "#" in row)
                if key == "i":
                    top += 2
                points.add((x + w // 2, top - 2))
                points.add((x + w // 2 + 1, top - 3))
            for y, row in enumerate(glyph):
                if letter != key and key == "i" and y == 0:
                    continue
                points.update((x + i, y) for i, dot in enumerate(row) if dot == "#")
            x += w + 1
        return normalize(points)
    raise ValueError(f"No {width}-pixel setting for {text!r}")


def normalize(dots):
    left = min(x for x, _ in dots)
    top = min(y for _, y in dots)
    return {(x - left, y - top) for x, y in dots}


def size(dots):
    return max(x for x, _ in dots) + 1, max(y for _, y in dots) + 1


def center(lines, width):
    """Return one mark with each line centred separately."""
    ink = set()
    y = 0
    for marks in lines:
        w, h = size(marks)
        ink.update(((width - w) // 2 + i, y + j) for i, j in marks)
        y += h + 1
    return ink


def draw(card, dots, y, ink, radius=0):
    """Only the decorative outline may reach the selection corners.

    focus() in screen.h keeps an 8 × 8 object at each corner after a
    flip. Its two-pixel L must leave every letter and accent intact.
    """
    for x, row in dots:
        py = y + row
        dx = min(x, card.w - 1 - x)
        dy = min(py, card.h - 1 - py)
        if min(dx, dy) < 0 or (not radius and min(dx, dy) < 2 and max(dx, dy) < 8):
            raise ValueError(f"Card lettering under the cursor or outside the card at {x},{py}")
        for v in range(max(py - radius, 0), min(py + radius + 1, card.h)):
            for u in range(max(x - radius, 0), min(x + radius + 1, card.w)):
                card.rows[v][u] = ink


def outlined(card, dots, y):
    """The white keyline is solid inside each bowl, even on a large O."""
    draw(card, dots, y, 0, 2)
    draw(card, dots, y, 3, 1)
    for x in range(card.w):
        rows = [j for i, j in dots if i == x]
        if rows:
            card.rect(x, y + min(rows), 1, max(rows) - min(rows) + 1, 3)
    draw(card, dots, y, 0)


def title(card, word):
    dots = center([line(word.title(), TITLES, card.w - 2)], card.w)
    # Keep the baseline of Car and Cup level. The p extends three
    # pixels below it and must not push the whole title upwards.
    y = 18 if size(dots)[1] >= 10 else 20
    outlined(card, dots, y)


def initial(card, word, marks):
    """Fit the initial into the space above the caption."""
    height = size(marks)[1]
    y = min(17, card.h - height - 2)
    # A wide line may use columns 1 and 22 in the middle of the card.
    # Lift the caption just enough to keep it above the bottom corners.
    for x, j in marks:
        if x < 2 or x >= card.w - 2:
            y = min(y, card.h - 9 - j)
    faces = (DISPLAY, CAPITALS) if y >= 15 else (CAPITALS,)
    head = {(x + 4, row) for x, row in line(word[0], faces, 9)}
    top = max(2, (y - 1 - size(head)[1]) // 2)
    if top + size(head)[1] > y - 2:
        raise ValueError(f"Initial and word collide: {word}")
    draw(card, head, top, 0, 1)
    draw(card, head, top, 2)
    for x, row in head:
        if (x, row + 1) not in head and (x, row - 1) in head:
            card.rows[top + row][x] = 1
    outlined(card, marks, y)


def label(card, marks):
    """Leave a border between adjacent cards when all 24 are visible."""
    h = size(marks)[1]
    # Reserve rows 8–14 for a single line. The acute in PÁJARO goes
    # above this band. Rows 0–7 and 16–23 have a narrower safe area.
    y = 15 - h if h <= 10 else (card.h - h) // 2
    card.rect(0, y - 2, card.w, h + 4, 0)
    card.rect(1, y - 1, card.w - 2, h + 2, 3)
    # A wide label may need the paper to reach the edge. A lighter
    # divider on the right still separates it from the next card.
    if any(x == 1 for x, _ in marks):
        card.rect(0, y - 1, 1, h + 2, 3)
    if any(x == card.w - 2 for x, _ in marks):
        card.rect(card.w - 1, y - 1, 1, h + 2, 2)
    draw(card, marks, y, 0)
