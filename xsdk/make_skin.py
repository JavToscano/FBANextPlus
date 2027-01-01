"""Turns FBANext's skin (src/intf/Skin) into what skin.cpp draws: make_skin.py <skin folder> <output.bin> [little]

The output is, in order, with every number in the console's byte order unless "little" is given:
- the background, SCREEN_WIDTH x SCREEN_HEIGHT R5G6B5 pixels;
- each of IMAGES, width and height as 16 bits, then its pixels as 8-bit alpha, red, green and blue;
- each of FONTS: its line height and ascent, then for each of CHARACTERS its left, top, width, height, advance (in 16ths
  of a pixel) and a zero, as signed 16 bits, then its pixels as 8-bit coverage, padded to 2 bytes.
skin.cpp reads them in the same order.
"""
import struct
import sys
import zlib
from pathlib import Path

SCREEN_WIDTH, SCREEN_HEIGHT = 1280, 720
BACKGROUND = "fbanext-bg-all.png"
IMAGES = [
    ("list-hover.png", 660, 62),
    ("Xbox360_Button_A.png", 32, 32),
    ("Xbox360_Button_Back.png", 32, 32),
    ("lbumper.png", 64, 56),
    ("rbumper.png", 64, 56),
    ("no_title.png", 216, 159),
]
# A point is 4/3 of a pixel, as XUI has it at 720p.
FONTS = [("FBA.ttf", 24, 1.0), ("FBA.ttf", 19, 0.9), ("FBA.ttf", 16, 1.0), ("FBA.ttf", 13, 1.0), ("LogoFont.ttf", 24, 1.0)]
CHARACTERS = range(32, 127)
# Lines a pixel is cut into, to smooth the letters' edges.
SUBLINES = 5
CURVE_STEPS = 6


def read_png(path):
    data = path.read_bytes()
    at, packed = 8, b""
    while at < len(data):
        size, kind = struct.unpack(">I4s", data[at:at + 8])
        body = data[at + 8:at + 8 + size]
        if kind == b"IHDR":
            width, height, depth, color, _, _, interlaced = struct.unpack(">IIBBBBB", body)
        elif kind == b"IDAT":
            packed += body
        at += size + 12
    if depth != 8 or color not in (2, 6) or interlaced:
        raise SystemExit(f"{path}: only 8-bit RGB and RGBA are read")
    step = 3 if color == 2 else 4
    raw, stride = zlib.decompress(packed), width * step
    rows, above = [], bytearray(stride)
    for y in range(height):
        start = y * (stride + 1)
        kind, row = raw[start], bytearray(raw[start + 1:start + 1 + stride])
        for i in range(stride) if kind else ():
            left = row[i - step] if i >= step else 0
            up = above[i]
            corner = above[i - step] if i >= step else 0
            if kind == 1:
                guess = left
            elif kind == 2:
                guess = up
            elif kind == 3:
                guess = (left + up) >> 1
            else:
                a, b, c = abs(up - corner), abs(left - corner), abs(left + up - 2 * corner)
                guess = left if a <= b and a <= c else up if b <= c else corner
            row[i] = (row[i] + guess) & 255
        rows.append(row)
        above = row
    return width, height, step, rows


def spans(size, target):
    """For each target pixel, the source pixels it covers and how much of each."""
    result = []
    for i in range(target):
        start, end = i * size / target, (i + 1) * size / target
        parts = []
        for j in range(int(start), min(size, int(end) + 1)):
            part = min(end, j + 1) - max(start, j)
            if part > 1e-9:
                parts.append((j, part / (end - start)))
        result.append(parts)
    return result


def resize(image, width, height):
    """Averages the source pixels under each new one; colours weigh by their alpha. Rows of (a, r, g, b)."""
    source_width, source_height, step, rows = image
    across, down = spans(source_width, width), spans(source_height, height)
    result = []
    for ys in down:
        line = []
        for xs in across:
            a = r = g = b = 0.0
            for y, wy in ys:
                row = rows[y]
                for x, wx in xs:
                    i = x * step
                    alpha = wy * wx * (row[i + 3] if step == 4 else 255)
                    a += alpha
                    r += alpha * row[i]
                    g += alpha * row[i + 1]
                    b += alpha * row[i + 2]
            line.append((a, r / a, g / a, b / a) if a else (0.0, 0.0, 0.0, 0.0))
        result.append(line)
    return result


def background(image, order):
    # An ordered dither: in 16 bits, its dark slopes would show as bands.
    bayer = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]
    out = bytearray()
    for y, line in enumerate(resize(image, SCREEN_WIDTH, SCREEN_HEIGHT)):
        values = []
        for x, (_, r, g, b) in enumerate(line):
            nudge = (bayer[y & 3][x & 3] + 0.5) / 16
            values.append(int(r * 31 / 255 + nudge) << 11 | int(g * 63 / 255 + nudge) << 5 | int(b * 31 / 255 + nudge))
        out += struct.pack(f"{order}{SCREEN_WIDTH}H", *values)
    return out


class Font:
    def __init__(self, path):
        self.data = data = path.read_bytes()
        count = struct.unpack(">H", data[4:6])[0]
        self.tables = {}
        for i in range(count):
            tag, _, offset, _ = struct.unpack(">4sIII", data[12 + i * 16:28 + i * 16])
            self.tables[tag.decode()] = offset
        self.units = self.read("head", 18, "H")[0]
        self.long = self.read("head", 50, "h")[0]
        self.ascent, self.descent = self.read("hhea", 4, "hh")
        self.metrics = self.read("hhea", 34, "H")[0]
        self.characters = self.read_characters()

    def read(self, table, offset, layout):
        at = self.tables[table] + offset
        return struct.unpack(">" + layout, self.data[at:at + struct.calcsize(">" + layout)])

    def read_characters(self):
        for i in range(self.read("cmap", 2, "H")[0]):
            offset = self.read("cmap", 4 + i * 8 + 4, "I")[0]
            if self.read("cmap", offset, "H")[0] != 4:
                continue
            twice = self.read("cmap", offset + 6, "H")[0]
            found = {}
            for s in range(0, twice, 2):
                end = self.read("cmap", offset + 14 + s, "H")[0]
                start = self.read("cmap", offset + 16 + twice + s, "H")[0]
                delta = self.read("cmap", offset + 16 + 2 * twice + s, "H")[0]
                place = offset + 16 + 3 * twice + s
                skip = self.read("cmap", place, "H")[0]
                for c in CHARACTERS:
                    if start <= c <= end:
                        glyph = c
                        if skip:
                            glyph = self.read("cmap", place + skip + 2 * (c - start), "H")[0]
                        found[c] = (glyph + delta) & 0xFFFF if glyph or not skip else 0
            return found
        raise SystemExit("the font has no format 4 character map")

    def advance(self, glyph):
        return self.read("hmtx", 4 * min(glyph, self.metrics - 1), "H")[0]

    def contours(self, glyph):
        size = 4 if self.long else 2
        start, end = self.read("loca", glyph * size, "II" if self.long else "HH")
        if not self.long:
            start, end = start * 2, end * 2
        if start == end:
            return []
        count = self.read("glyf", start, "h")[0]
        at = start + 10
        if count < 0:
            return self.composite(at)
        ends = self.read("glyf", at, f"{count}H")
        at += 2 * count
        at += 2 + self.read("glyf", at, "H")[0]
        points = ends[-1] + 1
        flags = []
        while len(flags) < points:
            flag = self.read("glyf", at, "B")[0]
            at += 1
            repeat = 1
            if flag & 8:
                repeat += self.read("glyf", at, "B")[0]
                at += 1
            flags += [flag] * repeat
        axes = []
        for short, same in ((2, 16), (4, 32)):
            value, values = 0, []
            for flag in flags:
                if flag & short:
                    part = self.read("glyf", at, "B")[0]
                    at += 1
                    value += part if flag & same else -part
                elif not flag & same:
                    value += self.read("glyf", at, "h")[0]
                    at += 2
                values.append(value)
            axes.append(values)
        result, first = [], 0
        for last in ends:
            result.append([(axes[0][i], axes[1][i], flags[i] & 1) for i in range(first, last + 1)])
            first = last + 1
        return result

    def composite(self, at):
        result = []
        while True:
            flags, glyph = self.read("glyf", at, "HH")
            at += 4
            dx, dy = self.read("glyf", at, "hh" if flags & 1 else "bb")
            at += 4 if flags & 1 else 2
            xx, xy, yx, yy = 1.0, 0.0, 0.0, 1.0
            if flags & 8:
                xx = yy = self.read("glyf", at, "h")[0] / 16384
                at += 2
            elif flags & 64:
                xx, yy = (v / 16384 for v in self.read("glyf", at, "hh"))
                at += 4
            elif flags & 128:
                xx, xy, yx, yy = (v / 16384 for v in self.read("glyf", at, "hhhh"))
                at += 8
            if not flags & 2:
                dx = dy = 0
            result += [[(x * xx + y * yx + dx, x * xy + y * yy + dy, on) for x, y, on in contour]
                       for contour in self.contours(glyph)]
            if not flags & 32:
                return result


def outline(contour):
    """A contour's curves as short straight lines."""
    points = []
    for i, (x, y, on) in enumerate(contour):
        before = contour[i - 1]
        if not on and not before[2]:
            points.append(((x + before[0]) / 2, (y + before[1]) / 2, 1))
        points.append((x, y, on))
    first = next(i for i, p in enumerate(points) if p[2])
    points = points[first:] + points[:first + 1]
    line, i = [points[0][:2]], 1
    while i < len(points):
        x, y, on = points[i]
        if on:
            line.append((x, y))
            i += 1
            continue
        (ax, ay), (bx, by) = line[-1], points[i + 1][:2]
        for s in range(1, CURVE_STEPS + 1):
            t = s / CURVE_STEPS
            line.append(((1 - t) ** 2 * ax + 2 * t * (1 - t) * x + t * t * bx,
                         (1 - t) ** 2 * ay + 2 * t * (1 - t) * y + t * t * by))
        i += 2
    return line


def draw_glyph(contours, across, up):
    """Fills the outline where it winds around a point. Left, top (from the baseline, down), width, height, coverage."""
    lines = [[(x * across, -y * up) for x, y in outline(c)] for c in contours if len(c) > 1]
    if not lines:
        return 0, 0, 0, 0, b""
    xs, ys = [p[0] for l in lines for p in l], [p[1] for l in lines for p in l]
    left, top = int(min(xs) // 1), int(min(ys) // 1)
    width, height = int(-(-max(xs) // 1)) - left, int(-(-max(ys) // 1)) - top
    cover = [0.0] * (width * height)
    for s in range(height * SUBLINES):
        y = top + (s + 0.5) / SUBLINES
        crossings = []
        for line in lines:
            for (ax, ay), (bx, by) in zip(line, line[1:]):
                if (ay <= y) != (by <= y):
                    crossings.append((ax + (y - ay) * (bx - ax) / (by - ay) - left, 1 if by > ay else -1))
        crossings.sort()
        winding, row = 0, s // SUBLINES * width
        for (start, turn), (end, _) in zip(crossings, crossings[1:]):
            winding += turn
            if not winding:
                continue
            for x in range(int(start), min(width, int(end) + 1)):
                cover[row + x] += max(0.0, min(end, x + 1) - max(start, x)) / SUBLINES
    return left, top, width, height, bytes(min(255, round(c * 255)) for c in cover)


def bake_font(font, size, squeeze, order):
    scale = size / font.units
    ascent, descent = round(font.ascent * scale), round(font.descent * scale)
    out = bytearray(struct.pack(f"{order}2h", ascent - descent, ascent))
    for character in CHARACTERS:
        glyph = font.characters.get(character, 0)
        left, top, width, height, cover = draw_glyph(font.contours(glyph), scale * squeeze, scale)
        out += struct.pack(f"{order}6h", left, top, width, height, round(font.advance(glyph) * scale * squeeze * 16), 0)
        out += cover + bytes(len(cover) & 1)
    return out


def main():
    skin, output = Path(sys.argv[1]), Path(sys.argv[2])
    order = "<" if sys.argv[3:] == ["little"] else ">"
    out = background(read_png(skin / BACKGROUND), order)
    for name, width, height in IMAGES:
        out += struct.pack(f"{order}2H", width, height)
        for line in resize(read_png(skin / name), width, height):
            out += bytes(min(255, round(v)) for pixel in line for v in pixel)
    for name, size, squeeze in FONTS:
        out += bake_font(Font(skin / name), size, squeeze, order)
    output.write_bytes(out)


main()
