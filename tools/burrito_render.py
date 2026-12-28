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
C_BODY = 0x95ff80        # the bright green circle face
C_SHADE = 0x55bb44       # darker green creases
C_LIP = 0x973400         # orange-brown tongue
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


def draw_face(expr, blink):
    """The green grin face, traced from the reference image.

    All coordinates are pixels of the 512 px reference scaled up 3x; the circle is centred on (756, 762).
    Centred at 0,0 in the caller's space, with the outer ring at radius 180.
    """
    C.save()
    C.scale(180.0 / 743.0, 180.0 / 743.0)
    C.translate(-756, -762)
    C.set_line_cap(cairo.LINE_CAP_ROUND)
    C.set_line_join(cairo.LINE_JOIN_ROUND)

    def path(start, *segs, close=False):
        """segs: (x, y) is a straight line, a 6-tuple is a cubic curve."""
        C.new_path()
        C.move_to(*start)
        for q in segs:
            (C.line_to if len(q) == 2 else C.curve_to)(*q)
        if close:
            C.close_path()

    def fill(col):
        set_fill(col)
        C.fill()

    def line(w=15, col=C_OUT):
        set_stroke(col)
        C.set_line_width(w)
        C.stroke()

    # white sticker border, then the green circle with its thin outline
    C.new_path(); C.arc(756, 762, 743, 0, 2 * math.pi); fill(0xffffff)
    C.new_path(); C.arc(756, 762, 704, 0, 2 * math.pi)
    set_fill(C_BODY); C.fill_preserve(); line(14)

    # shine on the forehead
    path((1202, 275), (1230, 297)); line(17, 0xffffff)

    # green shading
    path((695, 744), (795, 744), (760, 778), (715, 767), close=True); fill(C_SHADE)
    path((925, 794), (955, 808), (1008, 824)); line(16, C_SHADE)

    # ---- eyes
    if blink or expr == 4:
        path((200, 708), (340, 660, 650, 690, 793, 744)); line(20)
        path((915, 745), (1000, 700, 1280, 690, 1383, 728)); line(20)
    else:
        path((200, 708),
             (260, 590, 370, 462, 550, 459),
             (680, 458, 794, 600, 797, 690),
             (793, 746), (590, 744), (375, 735), close=True)
        set_fill(0xffffff); C.fill_preserve(); line()
        path((912, 743),
             (940, 640, 1040, 522, 1150, 521),
             (1260, 522, 1360, 630, 1385, 722),
             (1375, 735), (1290, 746), (1125, 752), (985, 764), close=True)
        set_fill(0xffffff); C.fill_preserve(); line()
        k = 0.6 if expr == 1 else 1.0      # smaller pupils when startled
        set_fill(C_OUT)
        fill_ellipse(488, 580, 80 * k, 49 * k, D2R(-34))
        fill_ellipse(1091, 636, 48 * k, 72 * k, D2R(-4))

    # lashes beside the eyes
    path((180, 527), (188, 505, 195, 494, 209, 486)); line()
    path((206, 603), (230, 565, 265, 525, 306, 493)); line()
    path((1340, 547), (1360, 565, 1375, 585, 1387, 605)); line()

    # ---- mouth: black opening
    path((207, 866),
         (380, 930), (600, 1006), (800, 1045), (1000, 1076), (1158, 1096),
         (1085, 1206),
         (1040, 1270, 990, 1298, 930, 1301),
         (800, 1300),
         (620, 1270, 430, 1215, 345, 1180),
         (290, 1140, 235, 1060, 210, 975), close=True)
    fill(C_OUT)

    # tongue, plus its little highlights
    path((418, 1197), (560, 1208), (640, 1240), (715, 1257), (746, 1283),
         (690, 1284), (580, 1262), (470, 1228), close=True); fill(C_LIP)
    path((367, 1179), (385, 1192), (412, 1195)); line(14, 0xffffff)
    path((590, 1228), (601, 1241)); line(14, 0xffffff)

    # teeth: one white band, then the dividers
    path((207, 866),
         (357, 923), (550, 990), (740, 1032), (905, 1060), (1085, 1087), (1158, 1096),
         (1070, 1210), (870, 1184), (715, 1145), (530, 1100), (340, 1048),
         (215, 975), close=True)
    set_fill(0xffffff); C.fill_preserve(); line()
    for top, mid, bot in (((362, 920), (347, 975), (340, 1048)),
                          ((550, 990), (535, 1040), (528, 1100)),
                          ((742, 1032), (735, 1085), (716, 1142)),
                          ((904, 1062), (885, 1110), (868, 1182)),
                          ((1088, 1090), (1060, 1150), (1033, 1202))):
        path(top, mid, bot); line(13)

    # ---- mouth creases
    path((108, 892), (125, 868, 165, 855, 207, 858), (270, 855), (355, 880)); line()
    path((250, 848), (320, 836), (397, 835)); line(13)
    path((355, 880), (420, 888), (487, 908)); line(13)
    path((867, 942), (877, 962), (877, 1006)); line()
    path((1171, 988), (1176, 1015), (1227, 1101), (1160, 1096)); line()
    path((1143, 1005), (1172, 1032)); line(14, 0xffffff)

    # crease and shadow under the mouth
    path((600, 1323), (690, 1335), (795, 1335), (755, 1361), (685, 1362), close=True)
    fill(C_SHADE)
    path((492, 1283), (580, 1318), (640, 1350), (685, 1362), (755, 1361)); line()
    path((600, 1323), (690, 1327), (795, 1335)); line(13)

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