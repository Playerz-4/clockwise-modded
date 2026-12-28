#!/usr/bin/env python3
"""Draws Burrito: a floating circle (no arms, no legs) in every pose the game has, and writes
src/burrito_data.h in the same format as tools/singus_render.py (run-length words, joints and
ragdoll layer tables).  Run from the project root:
    python tools/burrito_render.py src/burrito_data.h
Then:
    python tools/pack.py
"""
import math
import sys

import cairo
import numpy as np

GW, GH = 120, 150
SS = 2
PW_, PH_ = GW * SS, GH * SS
FCOUNT = 26

(F_STAND, F_STAND_BLINK, F_IDLE2, F_WALK0, F_WALK1, F_WALK2, F_WALK3, F_WALK4,
 F_WALK5, F_SIT, F_SIT_BLINK, F_SLEEP, F_FALL0, F_FALL1, F_POP, F_LAND,
 F_DANGLE0, F_DANGLE1, F_DANGLE2, F_DANGLE3, F_DANGLE4, F_WAVE0, F_WAVE1,
 F_SURPRISED, F_PET0, F_PET1) = range(26)

P_TORSO, P_HEAD, P_ARMF, P_ARMN, P_LEGF, P_LEGN, P_COUNT = range(7)
J_H, J_N, J_P, J_EF, J_WF, J_EN, J_WN, J_KF, J_AF, J_KN, J_AN, J_COUNT = range(12)

C_OUT = 0x15151a
C_BODY = 0xffd35c        # warm tortilla
C_SHADE = 0xf2b544
C_PINK = 0xffa0a0

CX, CY = 60.0, 96.0      # centre of the circle in grid units
R = 30.0                 # radius
OL = 1.15

C = None
ONLY = -1


def D2R(a):
    return a * math.pi / 180.0


def lround(v):
    return int(math.floor(v + 0.5)) if v >= 0 else -int(math.floor(-v + 0.5))


def rgb(c):
    return ((c >> 16) & 255) / 255.0, ((c >> 8) & 255) / 255.0, (c & 255) / 255.0


def set_fill(col):
    C.set_source_rgb(*rgb(col))


def fill_ellipse(cx, cy, rx, ry):
    C.new_path()
    C.save()
    C.translate(cx, cy)
    C.scale(rx, ry)
    C.arc(0, 0, 1, 0, 2 * math.pi)
    C.restore()
    C.fill()


def disc(cx, cy, r, col, ol):
    C.new_path()
    C.arc(cx, cy, r + ol, 0, 2 * math.pi)
    set_fill(C_OUT)
    C.fill()
    C.new_path()
    C.arc(cx, cy, r, 0, 2 * math.pi)
    set_fill(col)
    C.fill()


def eye(x, y, expr, blink):
    set_fill(C_OUT)
    if blink or expr == 4:
        C.new_path()
        C.move_to(x - 2.6, y)
        C.line_to(x + 2.6, y)
        C.set_line_width(1.6)
        C.set_line_cap(cairo.LINE_CAP_ROUND)
        C.stroke()
    elif expr == 2:
        C.new_path()
        C.move_to(x - 2.6, y - 2.2)
        C.line_to(x + 2.6, y)
        C.line_to(x - 2.6, y + 2.2)
        C.set_line_width(1.4)
        C.set_line_cap(cairo.LINE_CAP_ROUND)
        C.stroke()
    elif expr == 5:
        C.new_path()
        C.move_to(x - 2.6, y + 1.4)
        C.line_to(x, y - 1.8)
        C.line_to(x + 2.6, y + 1.4)
        C.set_line_width(1.4)
        C.set_line_cap(cairo.LINE_CAP_ROUND)
        C.stroke()
    else:
        r = 2.6 if expr == 1 else 1.8
        C.new_path()
        C.arc(x, y, r, 0, 2 * math.pi)
        C.fill()


def draw_burrito(expr, blink, sx, sy, heart=0, wave=0):
    """Draw the circle at its current position (cx, cy), squashed by (sx, sy)."""
    cx, cy, rx, ry = CX, CY, R * sx, R * sy
    disc(cx, cy, rx if rx == ry else max(rx, ry), C_BODY, OL)
    if rx != ry:
        fill_ellipse(cx, cy, rx, ry)
    # a belly band to suggest a wrapped tortilla
    set_fill(C_SHADE)
    C.save()
    C.new_path()
    C.arc(cx, cy, rx * 0.94, 0.35, math.pi - 0.35)
    C.set_line_width(2.0)
    C.set_line_cap(cairo.LINE_CAP_ROUND)
    C.stroke()
    C.restore()
    # eyes
    ex = rx * 0.42
    ey = cy - ry * 0.12
    eye(cx - ex, ey, expr, blink)
    eye(cx + ex, ey, expr, blink)
    # mouth
    set_fill(C_OUT)
    C.new_path()
    if expr == 1:
        C.arc(cx, cy + ry * 0.18, 3.0, 0, 2 * math.pi)
        C.fill()
    elif expr == 2:
        C.move_to(cx - 4.0, cy + ry * 0.26)
        C.line_to(cx - 2.0, cy + ry * 0.18)
        C.line_to(cx, cy + ry * 0.26)
        C.line_to(cx + 2.0, cy + ry * 0.18)
        C.line_to(cx + 4.0, cy + ry * 0.26)
        C.set_line_width(1.4)
        C.set_line_cap(cairo.LINE_CAP_ROUND)
        C.stroke()
    else:
        C.arc(cx, cy + ry * 0.10, 4.0, 0.18 * math.pi, 0.82 * math.pi)
        C.set_line_width(1.4)
        C.set_line_cap(cairo.LINE_CAP_ROUND)
        C.stroke()
    if expr == 5:
        set_fill(C_PINK)
        fill_ellipse(cx - ex - 1.5, ey + 4.5, 2.2, 1.3)
        fill_ellipse(cx + ex + 1.5, ey + 4.5, 2.2, 1.3)
    if heart:
        hx, hy = cx + rx + 6, cy - ry * 0.5 - 4 * (heart - 1)
        set_fill(0xff6ad0)
        C.new_path()
        C.move_to(hx, hy + 6)
        C.curve_to(hx - 10, hy - 1, hx - 5, hy - 8, hx, hy - 3)
        C.curve_to(hx + 5, hy - 8, hx + 10, hy - 1, hx, hy + 6)
        C.fill()
    if wave:
        # little motion arcs beside the circle
        set_fill(C_OUT)
        C.new_path()
        for k in range(2):
            C.arc(cx + rx + 4, cy, 6 + k * 4, -0.5 if wave > 0 else math.pi - 0.5,
                  0.5 if wave > 0 else math.pi + 0.5)
            C.set_line_width(1.6)
            C.set_line_cap(cairo.LINE_CAP_ROUND)
            C.stroke()


class Pose:
    __slots__ = ('cx', 'cy', 'rx', 'ry', 'expr', 'blink', 'heart', 'wave')

    def __init__(self):
        self.cx, self.cy = CX, CY
        self.rx = self.ry = 1.0
        self.expr = 0
        self.blink = 0
        self.heart = 0
        self.wave = 0


def frame_pose(f):
    p = Pose()
    if f == F_IDLE2:
        p.cy += 1.5
    if F_WALK0 <= f <= F_WALK5:
        ph = (f - F_WALK0) / 6.0
        p.cy += 2.0 * math.sin(2 * math.pi * ph)
        p.rx = 1.0 + 0.03 * math.sin(2 * math.pi * ph)
        p.ry = 1.0 - 0.03 * math.sin(2 * math.pi * ph)
    if f in (F_SIT, F_SIT_BLINK, F_SLEEP):
        p.cy += 6.0
        p.rx, p.ry = 1.06, 0.9
        if f == F_SLEEP:
            p.expr = 4
    if f in (F_FALL0, F_FALL1):
        p.expr = 1
        p.cy -= 3.0
    if f == F_POP:
        p.expr = 1
        p.rx, p.ry = 1.1, 0.9
    if f == F_LAND:
        p.expr = 2
        p.rx, p.ry = 1.15, 0.8
        p.cy += 5.0
    if F_DANGLE0 <= f <= F_DANGLE4:
        p.expr = 3
        p.cy -= 4.0
    if f in (F_WAVE0, F_WAVE1):
        p.wave = 1 if f == F_WAVE0 else 2
    if f == F_SURPRISED:
        p.expr = 1
        p.ry = 1.08
    if f in (F_PET0, F_PET1):
        p.expr = 5
        p.heart = 1 if f == F_PET0 else 2
        p.cy += 0.6 * (f - F_PET0)
    if f == F_STAND_BLINK:
        p.blink = 1
    if f == F_SIT_BLINK:
        p.blink = 1
    return p


def render(P, only, mirror):
    global C, ONLY
    surface = cairo.ImageSurface(cairo.FORMAT_ARGB32, PW_, PH_)
    C = cairo.Context(surface)
    ONLY = only
    C.set_antialias(cairo.ANTIALIAS_DEFAULT)
    C.scale(SS, SS)
    if only < 0 or only == P_TORSO:
        draw_burrito(P.expr, P.blink, P.rx, P.ry, P.heart, P.wave)
    elif only == P_HEAD:
        pass
    surface.flush()
    buf = surface.get_data()
    stride = surface.get_stride()
    arr = np.frombuffer(buf, dtype=np.uint8).reshape(PH_, stride)[:, :PW_ * 4].copy()
    out = arr.view(np.uint32).reshape(PH_, PW_).copy()
    del C
    C = None
    del surface
    if mirror:
        out = out[:, ::-1].copy()
    return out


def halo(im):
    """Port of halo() in singus_render.py (alpha dilate 5x5, box blur 3x3 *0.42)."""
    h, w = im.shape
    a = ((im >> 24) & 255).astype(np.float32) / 255.0

    def dil(v, radius, axis):
        if axis == 1:
            p = np.pad(v, ((0, 0), (radius, radius)), mode='edge')
            out = v.copy()
            for d in range(2 * radius + 1):
                np.maximum(out, p[:, d:d + w], out=out)
        else:
            p = np.pad(v, ((radius, radius), (0, 0)), mode='edge')
            out = v.copy()
            for d in range(2 * radius + 1):
                np.maximum(out, p[d:d + h, :], out=out)
        return out

    b = dil(a, 2, 1)
    a = dil(b, 2, 0)

    sacc = np.zeros_like(a)
    k = np.zeros_like(a)
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            yd = slice(max(0, -dy), min(h, h - dy))
            ys = slice(max(0, dy), min(h, h + dy))
            xd = slice(max(0, -dx), min(w, w - dx))
            xs = slice(max(0, dx), min(w, w + dx))
            sacc[yd, xd] += a[ys, xs]
            k[yd, xd] += 1
    ha = sacc / k * 0.42

    oa = ((im >> 24) & 255).astype(np.float32)
    ia = 1.0 - oa / 255.0
    add_a = np.where(ia > 0, ha * ia * 255.0 + 0.5, 0).astype(np.uint32)
    add_r = np.where(ia > 0, 236.0 * ha * ia + 0.5, 0).astype(np.uint32)
    add_g = np.where(ia > 0, 222.0 * ha * ia + 0.5, 0).astype(np.uint32)
    add_b = np.where(ia > 0, 206.0 * ha * ia + 0.5, 0).astype(np.uint32)

    A = np.minimum((im >> 24) + add_a, 255)
    R = np.minimum(((im >> 16) & 255) + add_r, 255)
    G = np.minimum(((im >> 8) & 255) + add_g, 255)
    B = np.minimum((im & 255) + add_b, 255)

    out = ((A << 24) | (R << 16) | (G << 8) | B).astype(np.uint32)
    out = np.where(ia > 0, out, im)
    return out.astype(np.uint32)


W_ = []


def store(im):
    start = len(W_)
    flat = im.reshape(-1).tolist()
    n = len(flat)
    i = 0
    lit = -1
    while i < n:
        j = i + 1
        vi = flat[i]
        while j < n and flat[j] == vi:
            j += 1
        if j - i >= 3:
            lit = -1
            W_.append(j - i)
            W_.append(vi)
            i = j
        else:
            if lit < 0:
                lit = len(W_)
                W_.append(0x80000000)
            for k2 in range(i, j):
                W_.append(flat[k2])
            W_[lit] += (j - i)
            i = j
    return start


def S10(v):
    return lround(v * 10.0)


def main():
    out_path = sys.argv[1] if len(sys.argv) > 1 else 'src/burrito_data.h'

    off = [[0] * FCOUNT for _ in range(2)]
    head = [[[0, 0] for _ in range(FCOUNT)] for _ in range(2)]
    jt = [[[[0, 0] for _ in range(J_COUNT)] for _ in range(FCOUNT)] for _ in range(2)]
    loff = [[0] * P_COUNT for _ in range(6)]
    lj = [[[0, 0] for _ in range(5)] for _ in range(6)]

    for fi in range(2):
        for f in range(FCOUNT):
            P = frame_pose(f)
            im = render(P, -1, fi)
            im = halo(im)
            off[fi][f] = store(im)
            # joints: head/neck/pelvis all at the circle centre; limbs unused
            for k in range(J_COUNT):
                x = (GW - P.cx) if fi else P.cx
                jt[fi][f][k][0] = S10(x)
                jt[fi][f][k][1] = S10(P.cy)
            head[fi][f][0] = jt[fi][f][J_H][0]
            head[fi][f][1] = jt[fi][f][J_H][1]

    rowpose = [F_FALL0, F_SIT, F_STAND]
    for row in range(3):
        for fi in range(2):
            P = frame_pose(rowpose[row])
            for l in range(P_COUNT):
                im = render(P, l if l == P_TORSO else -1, fi)
                loff[row * 2 + fi][l] = store(im) if l == P_TORSO else store(np.zeros((PH_, PW_), dtype=np.uint32))
            pts = [[P.cx, P.cy]] * 5
            for j in range(5):
                x = (GW - pts[j][0]) if fi else pts[j][0]
                lj[row * 2 + fi][j][0] = S10(x)
                lj[row * 2 + fi][j][1] = S10(pts[j][1])

    NW = len(W_)
    with open(out_path, 'w') as o:
        o.write("/* generated by tools/burrito_render.py: Burrito's frames, ragdoll parts and joint tables (run-length words, like frames_z.c) */\n#pragma once\n")
        o.write("static const uint32_t BURRITO_W[%d] = {" % NW)
        for i in range(NW):
            o.write("%s0x%x," % ("\n" if i % 14 == 0 else "", W_[i]))
        o.write("\n};\nstatic const FrameSet BURRITO_FS = {\n  .words = %d,\n  .off = {" % NW)
        for fi in range(2):
            o.write("{" + "".join("%d," % off[fi][f] for f in range(FCOUNT)) + "},")
        o.write("},\n  .head = {")
        for fi in range(2):
            o.write("{" + "".join("{%d,%d}," % (head[fi][f][0], head[fi][f][1]) for f in range(FCOUNT)) + "},")
        o.write("},\n  .grab_y10 = %d, .head_r10 = %d, .head_top10 = %d, .half_w = 20,\n  .joint = {" % (
            S10(CY), lround(R * 10), S10(CY - R)))
        for fi in range(2):
            o.write("{")
            for f in range(FCOUNT):
                o.write("{" + "".join("{%d,%d}," % (jt[fi][f][k][0], jt[fi][f][k][1]) for k in range(J_COUNT)) + "},")
            o.write("},")
        o.write("},\n  .loff = {")
        for r in range(6):
            o.write("{" + "".join("%d," % loff[r][l] for l in range(P_COUNT)) + "},")
        o.write("},\n  .ljoint = {")
        for r in range(6):
            o.write("{" + "".join("{%d,%d}," % (lj[r][j][0], lj[r][j][1]) for j in range(5)) + "},")
        o.write("},\n  .rigid = 1, .acc_r10 = %d, .acc_top10 = %d, .acc_eye10 = 10,\n};\n" % (
            lround(R * 10), S10(CY - R)))
    sys.stderr.write("%d words\n" % NW)


if __name__ == '__main__':
    main()
