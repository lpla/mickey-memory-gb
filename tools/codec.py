"""Small LZ streams for Game Boy. See src/unpack.h for the SM83 decoder.

A stream expands to one complete picture. Some families (settings values
and paper cards) also share a prefix that already lives in work RAM.
A reference may point into the prefix or into earlier output, including
the overlapping case where a single byte expands to a long run.
"""

from collections import defaultdict

PREFIX = 3600
WINDOW = 4096
MAX_COPY = 255
MAX_LITERAL = 127


def expand(stream, prefix=b""):
    """Check every reference independently before packing a bank."""
    out = bytearray(prefix)
    src = iter(stream)
    for code in src:
        if not code:
            return bytes(out[len(prefix) :])
        if code < 128:
            out.extend(next(src) for _ in range(code))
        else:
            distance = WINDOW - ((code & 15) * 256 + next(src))
            count = 3 + ((code >> 4) & 7)
            if count == 10:
                count = next(src)
            if distance > len(out) or not 3 <= count <= MAX_COPY:
                raise ValueError("Invalid picture reference")
            for _ in range(count):
                out.append(out[-distance])
    raise ValueError("Unterminated picture")


def compress(picture, prefix=b""):
    data = bytes(prefix) + bytes(picture)
    positions = defaultdict(list)
    output = bytearray()

    def literal(start, end):
        for j in range(start, end, MAX_LITERAL):
            chunk = data[j : min(end, j + MAX_LITERAL)]
            output.append(len(chunk))
            output.extend(chunk)

    def index(start, end):
        for k in range(start, end):
            positions[data[k : k + 3]].append(k)

    start = i = len(prefix)
    index(0, i)
    while i < len(data):
        best = 2
        limit = min(MAX_COPY, len(data) - i)
        for j in reversed(positions[data[i : i + 3]]):
            if i - j > WINDOW or limit < 3:
                break
            length = 3
            while length < limit and data[j + length] == data[i + length]:
                length += 1
            if length > best:
                best, displacement = length, j - i
            if length == limit:
                break
        if best < 3:
            best = 1
        else:
            literal(start, i)
            # The signed displacement lets the CPU add it directly to DE.
            control = 0x80 | (min(7, best - 3) << 4) | ((displacement >> 8) & 15)
            output.extend((control, displacement & 255))
            if best >= 10:
                output.append(best)
            start = i + best
        index(i, i + best)
        i += best
    literal(start, i)
    output.append(0)
    if expand(output, prefix) != picture:
        raise ValueError("Picture differs after decompression")
    return bytes(output)


def series(images, shared=False, examples=None):
    """Return a table of relative offsets and a pool of unique images.

    With sharing, entry zero builds the dictionary once, on screen entry.
    The rest can be decoded in any order immediately after that prefix.
    """
    prefix = b""
    streams = []
    if shared:
        # A few representative cards supply the frame, background and
        # letter fragments common to many labels. Keep whole cards only.
        if examples is None:
            unique = list(dict.fromkeys(map(bytes, images)))
            count = PREFIX // len(unique[0])
            prefix = b"".join(unique[:count]).ljust(PREFIX, b"\0")
        else:
            prefix = b"".join(images[i] for i in examples)
        streams.append(compress(prefix))
    streams.extend(compress(image, prefix) for image in images)
    body = bytearray()
    table = bytearray()
    positions = {}
    for stream in streams:
        if stream not in positions:
            positions[stream] = 2 * len(streams) + len(body)
            body.extend(stream)
        table.extend(positions[stream].to_bytes(2, "little"))
    return table + body
