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
C_BODY = 0x7cfb68        # the bright green circle face
C_LIP = 0xa34a1c         # orange-brown lower lip
C_PINK = 0xff6ad0

CX, CY = 60.0, 96.0      # centre of the circle in grid units
R = 30.0                 # radius (white ring included)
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


def set_stroke(col):
    C.set_source_rgb(*rgb(col))


def fill_ellipse(cx, cy, rx, ry, rot=0.0):
    C.new_path()
    C.save()
    C.translate(cx, cy)
    C.rotate(rot)
    C.scale(rx, ry)
    C.arc(0, 0, 1, 0, 2 * math.pi)
    C.restore()
    C.fill()


def stroke_ellipse(cx, cy, rx, ry, rot, w):
    C.new_path()
    C.save()
    C.translate(cx, cy)
    C.rotate(rot)
    C.scale(rx, ry)
    C.arc(0, 0, 1, 0, 2 * math.pi)
    C.restore()
    C.set_line_width(w)
    set_stroke(C_OUT)
    C.stroke()


def cubic(p0, p1, p2, p3, t):
    u = 1 - t
    return (u * u * u * p0[0] + 3 * u * u * t * p1[0] + 3 * u * t * t * p2[0] + t * t * t * p3[0],
            u * u * u * p0[1] + 3 * u * u * t * p1[1] + 3 * u * t * t * p2[1] + t * t * t * p3[1])


# The top edge of the grin, as two cubic segments from the left corner to the right corner (reference 360 px space,
# centred on the face: the ring is r=180, the green face r=160).
MOUTH_L = (-150.0, 14.0)
TOP1 = (MOUTH_L, (-112.0, 40.0), (-56.0, 62.0), (-4.0, 68.0))
TOP2 = ((-4.0, 68.0), (52.0, 74.0), (112.0, 64.0), (150.0, 42.0))


def top_edge(t):
    """Point on the upper lip, t in [0, 1]."""
    if t < 0.5:
        return cubic(*TOP1, t * 2)
    return cubic(*TOP2, t * 2 - 1)


def draw_face(expr, blink):
    """The green grin face, drawn in reference coordinates: centred at 0,0, ring radius 180."""
    # white border ring with a thin dark outer edge, then the green circle
    C.new_path(); C.arc(0, 0, 177, 0, 2 * math.pi); set_fill(C_OUT); C.fill()
    C.new_path(); C.arc(0, 0, 175, 0, 2 * math.pi); set_fill(0xffffff); C.fill()
    C.new_path(); C.arc(0, 0, 160, 0, 2 * math.pi); set_fill(C_BODY); C.fill()

    C.save()
    C.new_path(); C.arc(0, 0, 160, 0, 2 * math.pi); C.clip()

    closed = blink or expr == 4
    if closed:
        # sleeping / blinking: simple closed arcs where the big eyes were
        for (x0, x1, yy) in ((-130, 8, -38), (60, 170, -42)):
            C.new_path()
            C.move_to(x0, yy + 8)
            C.curve_to(x0 + (x1 - x0) * 0.3, yy - 10, x0 + (x1 - x0) * 0.7, yy - 10, x1, yy + 8)
            C.set_line_width(7)
            C.set_line_cap(cairo.LINE_CAP_ROUND)
            set_stroke(C_OUT)
            C.stroke()
    else:
        # ---- left eye: white half-oval, black outline, slanted black pupil
        C.new_path()
        C.move_to(-136, -10)
        C.curve_to(-126, -56, -88, -84, -44, -82)
        C.curve_to(-6, -80, 14, -52, 22, -24)
        C.curve_to(0, -8, -36, -2, -78, -2)
        C.curve_to(-104, -2, -126, -2, -136, -10)
        C.close_path()
        set_fill(0xffffff)
        C.fill_preserve()
        C.set_line_width(5.5)
        C.set_line_join(cairo.LINE_JOIN_ROUND)
        set_stroke(C_OUT)
        C.stroke()
        pw = 1.0 if expr == 1 else 0.0
        set_fill(C_OUT)
        fill_ellipse(-78 + 5 * pw, -46, 13.5 - 4 * pw, 24 - 8 * pw, D2R(-24))
        # ---- right eye
        C.new_path()
        C.move_to(56, -24)
        C.curve_to(62, -60, 86, -80, 116, -78)
        C.curve_to(144, -76, 164, -54, 170, -26)
        C.curve_to(162, -8, 140, -3, 112, -3)
        C.curve_to(84, -3, 64, -10, 56, -24)
        C.close_path()
        set_fill(0xffffff)
        C.fill_preserve()
        C.set_line_width(5.5)
        C.set_line_join(cairo.LINE_JOIN_ROUND)
        set_stroke(C_OUT)
        C.stroke()
        set_fill(C_OUT)
        fill_ellipse(116 + 4 * pw, -44, 12 - 4 * pw, 23 - 8 * pw, D2R(3))

    # ---- the big grin: black mouth, white teeth along the top, orange lower lip
    def mouth_path():
        C.new_path()
        C.move_to(*MOUTH_L)
        C.curve_to(-112, 40, -56, 62, -4, 68)
        C.curve_to(52, 74, 112, 64, 150, 42)
        C.curve_to(146, 90, 110, 124, 54, 136)
        C.curve_to(8, 146, -60, 140, -102, 116)
        C.curve_to(-130, 98, -148, 58, -150, 14)
        C.close_path()

    mouth_path()
    set_fill(C_OUT)
    C.fill_preserve()
    C.set_line_width(5.5)
    C.set_line_join(cairo.LINE_JOIN_ROUND)
    set_stroke(C_OUT)
    C.stroke()

    C.save()
    mouth_path()
    C.clip()

    # orange-brown lower lip/tongue showing at the bottom of the mouth
    set_fill(C_LIP)
    fill_ellipse(-30, 110, 50, 12, D2R(-6))

    # teeth: blocks hanging from the top lip, six across
    N = 6
    tooth_h = 42.0
    for i in range(N):
        t0 = 0.02 + 0.96 * i / N
        t1 = 0.02 + 0.96 * (i + 1) / N
        x0, y0 = top_edge(t0)
        x1, y1 = top_edge(t1)
        C.new_path()
        C.move_to(x0 + 1.5, y0 - 8)
        C.line_to(x1 - 1.5, y1 - 8)
        C.line_to(x1 - 2.5, y1 - 8 + tooth_h)
        C.line_to(x0 + 2.5, y0 - 8 + tooth_h)
        C.close_path()
        set_fill(0xffffff)
        C.fill_preserve()
        C.set_line_width(5.5)
        C.set_line_join(cairo.LINE_JOIN_ROUND)
        set_stroke(C_OUT)
        C.stroke()
        # thin inner tooth gap line so the teeth are separated cleanly
        C.new_path()
        C.move_to(x1, y1 - 8)
        C.line_to(x1, y1 - 8 + tooth_h)
        C.set_line_width(3.0)
        set_stroke(C_OUT)
        C.stroke()
    C.restore()

    # ---- wrinkle strokes (the meme's little black lines)
    C.set_line_cap(cairo.LINE_CAP_ROUND)
    C.set_line_width(4.5)
    set_stroke(C_OUT)

    def stroke_pts(pts):
        C.new_path()
        C.move_to(*pts[0])
        for q in pts[1:]:
            C.line_to(*q)
        C.stroke()

    # curved strokes above/left of the left eye
    for pts in (((-146, -56), (-132, -72), (-114, -84)),
                ((-142, -30), (-136, -42)),
                ((24, -78), (36, -90))):
        C.new_path()
        C.move_to(*pts[0])
        if len(pts) == 2:
            C.line_to(*pts[1])
        else:
            a, p, b = pts
            C.curve_to(a[0] + (p[0] - a[0]) * 0.5, a[1] + (p[1] - a[1]) * 0.5, p[0], p[1], *b)
        C.stroke()

    # crow's feet at the mouth corners
    stroke_pts([(-150, 4), (-140, -8)])
    stroke_pts([(-152, 16), (-164, 8)])
    stroke_pts([(150, 30), (160, 18)])
    stroke_pts([(148, 14), (162, 12)])
    # smile crease under the mouth
    stroke_pts([(-60, 136), (-48, 146), (-30, 152)])
    stroke_pts([(44, 132), (32, 142)])

    C.restore()


def draw_burrito(expr, blink, sx, sy, heart=0, wave=0):
    """Draw the green grin face at the current position, squashed by (sx, sy)."""
    cx, cy = CX, CY
    C.save()
    C.translate(cx, cy)
    C.scale(R / 180.0 * sx, R / 180.0 * sy)
    draw_face(expr, blink)
    C.restore()

    if expr == 5 or heart:
        hx, hy = cx + R * sx + 6, cy - R * sy * 0.5 - 4 * (max(heart, 1) - 1)
        set_fill(C_PINK)
        C.new_path()
        C.move_to(hx, hy + 6)
        C.curve_to(hx - 10, hy - 1, hx - 5, hy - 8, hx, hy - 3)
        C.curve_to(hx + 5, hy - 8, hx + 10, hy - 1, hx, hy + 6)
        C.fill()
    if wave:
        # little motion arcs beside the circle
        set_fill(C_OUT)
        for k in range(2):
            C.new_path()
            C.arc(cx + R * sx + 4, cy, 6 + k * 4, -0.5 if wave > 0 else math.pi - 0.5,
                  0.5 if wave > 0 else math.pi + 0.5)
            C.set_line_width(1.6)
            C.set_line_cap(cairo.LINE_CAP_ROUND)
            set_stroke(C_OUT)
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
