"""Small 2-bit drawing surface for the cartridge's button legends.

Coordinates here are pixels. Map coordinates and dimensions in the game
are in 8 x 8 tiles. Keep the two units separate until the last step.
There is no image library or external font dependency.
"""

from pathlib import Path


def decode(tile):
    """The first byte on a scanline is bit zero, the next is bit one."""
    return [
        [((lo >> bit) & 1) + 2 * ((hi >> bit) & 1) for bit in reversed(range(8))]
        for lo, hi in zip(tile[::2], tile[1::2])
    ]


def encode(rows):
    return bytes(
        sum(((pixel >> plane) & 1) << (7 - x) for x, pixel in enumerate(row))
        for row in rows
        for plane in range(2)
    )


def native(name):
    return (Path("native") / (name + ".bin")).read_bytes()


class Canvas:
    """A flat layer with an optional CGB palette choice per tile."""

    def __init__(self, width, height, ink=0, palette=0):
        self.w, self.h = width, height
        self.rows = [[ink] * width for _ in range(height)]
        self.pal = bytearray([palette]) * (width * height // 64)

    def rect(self, x, y, w, h, ink):
        assert 0 <= x <= x + w <= self.w and 0 <= y <= y + h <= self.h, (x, y, w, h)
        for row in self.rows[y : y + h]:
            row[x : x + w] = [ink] * w

    def stamp(self, x, y, rows, colors=(0, 1, 2, 3)):
        for dy, row in enumerate(rows):
            for dx, dot in enumerate(row):
                if dot != ".":
                    self.rows[y + dy][x + dx] = colors[int(dot)]

    def tile(self, x, y, data, palette):
        self.stamp(x * 8, y * 8, decode(data))
        self.pal[y * (self.w // 8) + x] = palette

    def tiles(self):
        for y in range(0, self.h, 8):
            for x in range(0, self.w, 8):
                yield encode([row[x : x + 8] for row in self.rows[y : y + 8]])

    def blocks(self):
        return b"".join(self.tiles())

    def page(self, limit=256):
        patterns = {}
        ids = []
        for tile in self.tiles():
            ids.append(patterns.setdefault(tile, len(patterns)))
        if len(patterns) > limit:
            raise ValueError(f"{len(patterns)} tiles, budget {limit}")
        return bytes(ids) + self.pal + b"".join(patterns).ljust(limit * 16, b"\0")

    def paint(self, x, y, source, width, height):
        """Blit a native record of patterns followed by attributes."""
        for n in range(width * height):
            self.tile(
                x + n % width,
                y + n // width,
                source[16 * n : 16 * n + 16],
                source[16 * width * height + n],
            )

    def page_art(self, src):
        for i in range(360):
            n = 720 + 16 * src[i]
            self.tile(i % 20, i // 20, src[n : n + 16], src[360 + i])

    def text(self, x, y, label, ink=3, center=False, gap=1):
        letters = [FONT[ch] for ch in label]
        width = sum(len(letter[0]) + gap for letter in letters) - gap
        if center:
            x -= width // 2
        if x < 0 or x + width > self.w:
            raise ValueError(f"Clipped inscription {label!r} in {self.w} pixels")
        for letter in letters:
            for dy, row in enumerate(letter):
                for dx, pixel in enumerate(row):
                    if pixel:
                        self.rows[y + dy][x + dx] = ink
            x += len(letter[0]) + gap
        return width


def typeface():
    """Use the game type, removing only its outer blank columns."""
    data = native("portraits")[390 * 17 :]
    letters = {}
    for i, key in enumerate(" ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.:/-<>!?%()@lpa$=^#"):
        glyph = decode(data[i * 16 : i * 16 + 16])
        cols = [k for k in range(8) if any(row[k] for row in glyph)]
        letters[key] = [row[min(cols) : max(cols) + 1] for row in glyph] if cols else [[0] * 3] * 8
    return letters


FONT = typeface()
