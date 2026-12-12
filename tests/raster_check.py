#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Checks the pictures balun-gui took of Raster in the raster_gui test.
#
#   raster_check.py centre N I     prints "x,y", the middle of tile I of N
#   raster_check.py shots DIR N    checks DIR/a.ppm, b.ppm and c.ppm
#
# The layout repeats user/raster.c (BooleOS): if Raster changes its grid,
# this file follows.
import os
import sys

W, H = 1024, 768
TITLE_H, HINT_H = 48, 80
TILE_W, TILE_H, GAP, MARGIN = 240, 128, 32, 32
DESKTOP, TITLEBAR, TILE, TILE_SEL = '203040', '304a68', '384858', 'd08030'


def grid(n):
    cols = max(1, (W - 2 * MARGIN + GAP) // (TILE_W + GAP))
    rows = max(1, (H - TITLE_H - HINT_H - 2 * GAP + GAP) // (TILE_H + GAP))
    cols = min(cols, n)
    used = min(rows, (n + cols - 1) // cols)
    gx = (W - (cols * TILE_W + (cols - 1) * GAP)) // 2
    gy = TITLE_H + (H - TITLE_H - HINT_H - (used * TILE_H + (used - 1) * GAP)) // 2
    return cols, rows, gx, gy


def tile_xy(n, i):
    cols, _, gx, gy = grid(n)
    return gx + (i % cols) * (TILE_W + GAP), gy + (i // cols) * (TILE_H + GAP)


def load(d, name):
    path = os.path.join(d, name)
    if not os.path.exists(path):
        sys.exit('the window helper wrote no ' + name)
    head, _, rest = open(path, 'rb').read().partition(b'\n255\n')
    if head.split() != [b'P6', str(W).encode(), str(H).encode()] or len(rest) != W * H * 3:
        sys.exit(name + ' is not a %dx%d picture' % (W, H))
    return rest


def px(img, x, y):
    i = (y * W + x) * 3
    return '%02x%02x%02x' % tuple(img[i:i + 3])


def shots(d, n):
    cols, rows, _, _ = grid(n)
    for name, want in (('a.ppm', 0), ('b.ppm', 1), ('c.ppm', 2)):
        img = load(d, name)
        if px(img, W - 6, TITLE_H // 2) != TITLEBAR:
            sys.exit('%s: no title bar (%s)' % (name, px(img, W - 6, TITLE_H // 2)))
        if px(img, 4, TITLE_H + 4) != DESKTOP:
            sys.exit('%s: no desktop (%s)' % (name, px(img, 4, TITLE_H + 4)))
        sel, plain = [], 0
        for i in range(min(n, cols * rows)):
            x, y = tile_xy(n, i)
            c = px(img, x + 6, y + 6)
            if c == TILE_SEL:
                sel.append(i)
            elif c == TILE:
                plain += 1
        if sel != [want] or plain != min(n, cols * rows) - 1:
            sys.exit('%s: selected tiles %s, expected [%d] (%d plain)' % (name, sel, want, plain))


if __name__ == '__main__':
    if sys.argv[1] == 'centre':
        n, i = int(sys.argv[2]), int(sys.argv[3])
        x, y = tile_xy(n, i)
        print('%d,%d' % (x + TILE_W // 2, y + TILE_H // 2))
    else:
        shots(sys.argv[2], int(sys.argv[3]))
