# SPDX-License-Identifier: MIT
"""Regenerate art.h with Pillow. Firmware builds use the checked-in header."""

from pathlib import Path
import math
import random
from PIL import Image, ImageDraw


def init(bg=0, w=160, h=68):
    global im, d
    im = Image.new("1", (w, h), bg)
    d = ImageDraw.Draw(im)


def dot(x, y, c=1):
    d.point((x, y), c)


def r(x, y, w, h, c=1):
    d.rectangle((x, y, x + w - 1, y + h - 1), c)


def l(pts, c=1, w=1):
    d.line(pts, c, w, joint="curve")


def p(pts, c=1):
    d.polygon(pts, c)


def e(x, y, a, b, c=1):
    d.ellipse((x - a, y - b, x + a, y + b), c)


def rr(x, y, w, h, t, c=1):
    d.rounded_rectangle((x, y, x + w - 1, y + h - 1), t, c)


def sp(x, y, rows, c=1, z=1):
    for j, line in enumerate(rows.split("/")):
        for i, a in enumerate(line):
            if a != ".":
                r(x + i * z, y + j * z, z, z, c if a == "#" else 1 - c)


heart = ".##.##./#######/#######/#######/.#####./..###../...#..."
star = "..#../..#../#####/..#../..#.."


def mirror():
    global im, d
    im = im.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
    d = ImageDraw.Draw(im)


def kitty(side, f):
    init()
    blink = f == 5
    key = [0, 1, 0, 2, 0, 1, 0, 0][f]
    black = side
    # curled tail with two stripes
    for w, c in [(11, 1), (7, black)]:
        l([(25, 52), (13, 52), (8, 47), (8, 42), (13, 36), (13, 33)], c, w)
        e(13, 33, w // 2, w // 2, c)
    for x, y in [(8, 41), (11, 47)]:
        l([(x - 3, y - 1), (x + 2, y + 1)], 1 - black, 2)
    # ears and broad silhouette
    for inset, c in [(0, 1), (2, black)]:
        a = inset
        p(
            [
                (19 + a, 29),
                (21 + a, 7 + a),
                (24 + a, 5 + a),
                (38, 14 + a),
                (56, 14 + a),
                (69 - a, 5 + a),
                (72 - a, 7 + a),
                (75 - a, 30),
            ],
            c,
        )
        rr(16 + a, 13 + a, 62 - 2 * a, 42 - 2 * a, 16, c)
        rr(21 + a, 33 + a, 52 - 2 * a, 24 - 2 * a, 7, c)
    for tri in [[(25, 12), (25, 20), (32, 17)], [(68, 12), (69, 20), (62, 17)]]:
        p(tri, 1 - black)
    if not black:
        for i, v in enumerate([4, 7, 4]):
            rr(39 + i * 6, 14, 4, v, 1)
    else:
        for i in [24, 64]:
            l([(i, 22), (i + 3, 21)], 0)
    for i in [32, 59]:
        if blink or (black and i == 59 and f in [2, 3]):
            l([(i - 3, 31), (i, 28), (i + 3, 31)], 1 - black, 2)
        else:
            rr(i - 2, 26, 6, 8, 2, 1 - black)
            r(i - 1, 27, 2, 2, black)
    for i in [26, 62]:
        for j in [0, 3, 6]:
            l([(i + j, 35), (i + j - 1, 37)], 1 - black)
    for i, s in [(19, -1), (74, 1)]:
        for j in [-1, 1]:
            l([(i, 32 + j * 2), (i + 7 * s, 32 + j * 4)], 1)
    sp(42, 31, "...###.../....#..../....#..../#..#.#..#/.##...##.", 1 - black)
    if black:
        sp(44, 39, "#..#/.##.", 0)
    # keyboard
    p([(18, 49), (74, 49), (80, 59), (80, 64), (13, 64), (13, 59)], 1)
    for j in range(3):
        for i in range(9):
            r(21 - j * 2 + i * 6 + j * (i // 2), 51 + 3 * j, 4 + j // 2, 2, 0)
    r(35, 57, 23, 2, 0)
    r(16, 61, 61, 1, 0)
    for j, x in enumerate([32, 60]):
        y = 46 + (4 if key == j + 1 else -1 if key else 0)
        rr(x - 9, y - 5, 18, 12, 5, 1)
        rr(x - 7, y - 4, 14, 9, 4, 0)
        for i in [-3, 2]:
            r(x + i, y + 2, 1, 3, 1)
        if key == j + 1:
            for i in [-1, 1]:
                l([(x + i * 10, 46), (x + i * 12, 43)], 1 - black, 2)
    if side:
        sp(
            80,
            9,
            "...##.....#/.######..##/###########/##0########/###########/.######..##/...##.....#",
        )
        sp(4, 14, star)
        sp(77, 40, star)
        mirror()
    else:
        sp(79, 6 + (f % 4 // 2), heart, 1, 2)
        sp(7, 12, star)
        sp(84, 29, star)
        r(88, 38, 2, 2)
    x = 5 if side else 100
    rr(x, 26, 56, 15, 3)
    r(x + 28, 29, 1, 9, 0)
    return im


def stars(seed):
    rng = random.Random(seed)
    for _ in range(68):
        x = rng.randrange(95)
        y = rng.randrange(68)
        dot(x, y, 0)
    for x, y in [(7, 7), (84, 19), (12, 46), (68, 4), (78, 54)]:
        sp(x, y, star, 0)


def orbit(side, f):
    init(1)
    stars(9 + side)
    if not side:
        # umbilical cord
        l(
            [
                (0, 25),
                (7, 22),
                (14, 22),
                (19, 25),
                (19, 31),
                (16, 35),
                (10, 41),
                (10, 47),
                (14, 51),
                (21, 51),
                (28, 44),
                (33, 43),
            ],
            0,
            2,
        )

    # limb silhouettes
    def limb(pts, w):
        for v, c in [(w + 4, 1), (w, 0)]:
            l(pts, c, v)
            e(*pts[-1], v // 2, v // 2, c)

    if not side:
        rr(23, 21, 25, 23, 5, 0)
        rr(25, 23, 21, 19, 4)
        r(26, 27, 3, 9, 0)
        limb([(40, 46), (33, 55), (25, 58)], 11)
        limb([(48, 48), (52, 57), (48, 61)], 10)
        l([(29, 52), (34, 59)], 1, 2)
        l([(21, 56), (24, 62)], 1, 2)
        l([(45, 56), (56, 53)], 1, 2)
        l([(43, 61), (51, 65)], 1, 2)
        limb([(36, 34), (28, 35), (21, 30)], 9)
        l([(22, 36), (27, 29)], 1, 2)
        limb([(56, 39), (67, 42), (76, 35)], 9)
        l([(70, 35), (76, 41)], 1, 2)
        e(72, 32, 2, 2, 0)
        p([(37, 25), (62, 35), (53, 55), (28, 45)], 1)
        p([(39, 27), (60, 35), (52, 53), (30, 44)], 0)
        l([(30, 41), (53, 51)], 1, 2)
        l([(39, 35), (51, 40), (48, 47), (36, 42), (39, 35)], 1, 2)
        r(41, 39, 2, 2)
        r(45, 41, 2, 2)
        p([(28, 32), (35, 33), (40, 37), (33, 40), (29, 38)], 0)
        p([(56, 34), (66, 39), (65, 45), (56, 43)], 0)
        # helmet
        for a, bh, c in [(20, 18, 1), (18, 16, 0)]:
            e(51, 21, a, bh, c)
        e(55, 21, 14, 12)
        e(54, 21, 13, 12)
        l([(44, 18), (47, 14), (52, 12), (56, 12)], 0, 2)
        r(43, 21, 2, 3, 0)
        sp(58, 21, star, 0)
        r(61, 17, 2, 1, 0)
        rr(31, 15, 8, 12, 3)
        rr(32, 16, 6, 10, 2, 0)
        r(34, 18, 2, 6)
        l([(37, 14), (32, 4)], 0)
        e(32, 4, 2, 2, 0)
        for j in range(4):
            l([(39 + j * 2, 28 + j), (38 + j * 2, 30 + j)])
    else:
        # planet with angled rings
        def ring(a, b, start, end, c, w):
            pts = []
            for q in range(start, end + 1, 2):
                t = q * math.pi / 180
                xx = a * math.cos(t)
                yy = b * math.sin(t)
                pts.append(
                    (int(50 + xx * 0.93 - yy * 0.37), int(31 + xx * 0.37 + yy * 0.93))
                )
            l(pts, c, w)

        ring(41, 9, 180, 360, 0, 2)
        ring(36, 7, 180, 360, 0, 1)
        e(50, 31, 24, 24)
        e(50, 31, 22, 22, 0)
        for x in range(28, 73):
            for y in range(9, 54):
                if (x - 50) ** 2 + (y - 31) ** 2 <= 22**2:
                    t = int(y - 0.38 * x + 0.005 * (x - 50) ** 2)
                    if t in [0, 1, 6, 18, 19, 24] or (
                        (
                            t in [2, 3, 11, 12, 13, 25, 26]
                            or (x - 57) ** 2 + (y - 27) ** 2 > 23**2
                        )
                        and (x + y) % 2
                    ):
                        dot(x, y)
        ring(40, 9, 0, 180, 1, 6)
        ring(41, 9, 0, 180, 0, 2)
        ring(36, 6, 0, 180, 1, 3)
        ring(36, 6, 0, 180, 0, 1)
        # moon limb
        for x in range(56):
            y = 52 + int(0.006 * (x - 2) ** 2)
            r(x, y, 1, 17, 0)
            for j in range(5):
                dot(x, y + 6 + j * 2 + x % 2)
        e(14, 56, 6, 2)
        e(14, 57, 5, 1, 0)
        e(31, 62, 4, 1)
        mirror()
    x = 5 if side else 100
    l([(x, 10), (x, 5), (x + 5, 5)], 0)
    l([(x + 54, 57), (x + 54, 62), (x + 49, 62)], 0)
    for i in range(0, 53, 3):
        dot(x + i, 21, 0)
    return im


def music(side, f):
    init(0)
    x = 4 if side else 89
    if not side:
        # turntable
        rr(3, 4, 80, 60, 5)
        rr(5, 6, 76, 56, 3, 0)
        e(34, 33, 26, 26)
        e(34, 33, 10, 10, 0)
        e(34, 33, 3, 3)
        dot(34, 33, 0)
        for rad in [13, 16, 19, 22, 24]:
            for a in [0, 180]:
                angle = -70 + f * 45 + a
                d.arc(
                    (34 - rad, 33 - rad, 34 + rad, 33 + rad),
                    angle,
                    angle + 32 + (rad % 2) * 10,
                    0,
                )
        e(71, 15, 6, 6)
        e(71, 15, 3, 3, 0)
        path = [(71, 15), (71, 35), (60, 46), (55, 47)]
        l(path, 0, 6)
        l(path, 1, 3)
        l([(60, 45), (53, 49)], 0, 8)
        l([(60, 45), (53, 49)], 1, 5)
        r(69, 53, 8, 5)
        r(10, 10, 4, 4)
        r(10, 53, 4, 4)
    else:
        # cassette and reels
        rr(76, 9, 82, 53, 4)
        rr(78, 11, 78, 49, 3, 0)
        rr(81, 14, 72, 32, 4)
        r(84, 17, 66, 26, 0)
        sp(86, 18, "####./#...#/#...#/####./#...#/#...#/####.")
        r(95, 19, 53, 1)
        r(95, 22, 53, 1)
        rr(87, 26, 60, 15, 7)
        for a in [96, 137]:
            e(a, 33, 5, 5, 0)
            e(a, 33, 2, 2)
            for j in range(4):
                t = math.pi * (j / 2 + f / 8)
                dot(round(a + 4 * math.cos(t)), round(33 + 4 * math.sin(t)))
        r(107, 30, 19, 7, 0)
        r(108, 31, 4, 5)
        r(121, 31, 4, 5)
        for a in [114, 117, 120]:
            r(a, 32, 1, 3)
        p([(91, 60), (95, 48), (139, 48), (143, 60)])
        p([(93, 59), (96, 50), (138, 50), (141, 59)], 0)
        for a in [101, 133]:
            e(a, 55, 2, 2)
        for a in [108, 122]:
            r(a, 53, 4, 4)
        for a in [81, 152]:
            sp(a, 53, "#.#/.#./#.#")
    r(x + 1, 16, 65, 1)
    return im


def arcade(side, f):
    init()
    for x in range(0, 160, 4):
        r(x, 14, 2, 1)

    def cloud(x, y):
        for c in [1, 0]:
            for i, j, a in [(5, 5, 4), (12, 2, 6), (20, 5, 4)]:
                e(x + i, y + j, a - 1 + c, a - 1 + c, c)
            r(x + 2 - c, y + 5, 22 + 2 * c, 4 + c, c)

    def coin(x, y):
        sp(
            x,
            y,
            "..###../.#000#./#00#00#/#00#00#/#00#00#/#00#00#/#00#00#/.#000#./..###..",
        )

    def ground(x, y, w):
        r(x, y, w, 68 - y)
        r(x + 1, y + 1, w - 2, 2, 0)
        for a in range(x, x + w, 6):
            sp(a, y + 2, ".###../..#.../....../#...#./.#..../...#../....#.", 0)

    def brick(x, y):
        r(x, y, 12, 10)
        sp(
            x + 1,
            y + 1,
            "#########./#...#..../#...#..../#########./#......#./#......#./#########.",
            0,
        )

    if not side:
        cloud(7, 24)
        cloud(124, 24)
        for x in [9, 17, 25]:
            sp(
                x,
                43 - (x % 3) * 2,
                "..##../.####./######/######/######/######/######/######/######/######/######",
            )
        ground(0, 55, 74)
        ground(96, 50, 64)
        for x in [101, 113, 125]:
            brick(x, 50)
        for x, y in [(72, 30), (85, 23), (98, 27)]:
            coin(x, y)
        # original pocket automaton
        sp(
            38,
            22,
            "......##....../......##....../......#......./...#######..../..#########.../.##0000000##../###00#00#0###./###00#00#0###./.##0000000##.#/..#########..#/....#####.###./..###000##..../.#.##0#0##..../...##000##..../...#######..../..###...###.../.###.....###..",
            1,
            2,
        )
        for x, y in [(34, 41), (29, 45), (36, 49)]:
            r(x, y, 5, 1)
        sp(81, 44, star)
        sp(112, 34, star)
    else:
        cloud(42, 23)
        cloud(134, 30)
        ground(0, 50, 35)
        ground(54, 56, 106)
        for x in [0, 12, 24]:
            brick(x, 50)
        coin(6, 31)
        coin(20, 31)
        sp(41, 40, star)
        sp(94, 22, star)
        sp(
            67,
            32,
            "....####..../..########../.##########./############/##00####00##/##00####00##/##0######0##/############/.##########./.#.##..##.#./##.#....#.##/...##..##...",
            1,
            2,
        )
        r(132, 23, 2, 33)
        e(133, 22, 2, 2)
        p([(130, 24), (104, 33), (130, 41)])
        sp(118, 29, heart, 0)
        for i in range(2):
            for j in range(i + 1):
                brick(127 - i * 6 + j * 12, 36 + i * 10)
    return im


digits = [
    ".###./##.##/##.##/##.##/##.##/##.##/.###.",
    "..##./.###./..##./..##./..##./..##./.####",
    "####./...##/...##/.###./##.../##.../#####",
    "####./...##/...##/.###./...##/...##/####.",
    "##.##/##.##/##.##/#####/...##/...##/...##",
    "#####/##.../##.../####./...##/...##/####.",
    ".###./##.../##.../####./##.##/##.##/.###.",
    "#####/...##/...##/..##./..##./.##../.##..",
    ".###./##.##/##.##/.###./##.##/##.##/.###.",
    ".###./##.##/##.##/.####/...##/...##/.###.",
]
digits.extend(
    [
        "##..#/##.##/...#./..#../.#.../##.##/#..##",
        "...../...../...../#####/...../...../.....",
    ]
)


def encode(data):
    """PackBits variant. High bit means a run, otherwise copy literal bytes."""
    packed = bytearray()
    i = 0
    while i < len(data):
        j = i + 1
        while j < min(len(data), i + 130) and data[i] == data[j]:
            j += 1
        if j - i >= 3:
            packed.extend((128 + j - i - 3, data[i]))
        else:
            while (
                j < min(len(data), i + 128) and data[j : j + 3] != data[j : j + 1] * 3
            ):
                j += 1
            packed.append(j - i - 1)
            packed.extend(data[i:j])
        i = j
    return packed


def array(name, data):
    values = [f"0x{v:02x}," for v in data]
    rows = ["    " + "".join(values[i : i + 20]) for i in range(0, len(values), 20)]
    return f"static const uint8_t {name}[] = {{\n" + "\n".join(rows) + "\n};\n"


def render_side(side):
    contents = ""
    for draw, count in [(kitty, 8), (orbit, 1), (music, 8), (arcade, 1)]:
        unique = {}
        frames = []
        for f in range(count):
            raw = draw(side, (f + 2 * side) % 8).tobytes()
            assert len(raw) == 1360
            if raw not in unique:
                name = f"panel_{draw.__name__}_{f}"
                unique[raw] = name
                contents += array(name, encode(raw))
            frames.append(unique[raw])
        contents += (
            f"static const uint8_t *const {draw.__name__}_frames[] = {{"
            + ", ".join(frames)
            + "};\n"
        )
    return contents


if __name__ == "__main__":
    header = "/* SPDX-License-Identifier: MIT */\n/* Generated by generate.py */\n#pragma once\n#include <stdint.h>\n"
    header += array(
        "gauge_digits",
        [
            int(row.replace(".", "0").replace("#", "1"), 2)
            for digit in digits
            for row in digit.split("/")
        ],
    )
    header += "#if defined(CONFIG_SHIELD_VELVET_LEFT)\n" + render_side(0)
    header += "#else\n" + render_side(1) + "#endif\n"
    Path(__file__).with_name("art.h").write_text(header)
