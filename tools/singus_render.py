#!/usr/bin/env python3
"""Draws Singus in every pose the game has and writes src/singus_data.h in the
same format as the other tools/*_render.m (run-length words, joints and ragdoll
layer tables).  Run from the project root:
    python tools/singus_render.py src/singus_data.h
Then:
    python tools/pack.py
"""
# The art in the app comes from this file. The look follows Singus's reference drawing and reaction faces.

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
C_FUR = 0xffffff
C_SHADE = 0xdcdce6
C_PINK = 0xffa0f0
C_NEON = 0xff6ad0
C_TEAR = 0x4a9cf0

# faces (Pose.expr)
E_NEUTRAL, E_SURPRISED, E_SAD, E_GRUMPY, E_SLEEP, E_HAPPY, E_CRY = range(7)
OL = 1.15

TORSO = 28
UARM = 16
FARM = 14
THIGH = 13.5
SHIN = 13.5
HK = 1.28
DROP = 13.0       # the shorter figure stands this much lower in its picture

ANK_Y = GH - 4 - 5.0


def D2R(a):
    return a * math.pi / 180.0


def lround(v):
    return int(math.floor(v + 0.5)) if v >= 0 else -int(math.floor(-v + 0.5))


def rgb(c):
    return ((c >> 16) & 255) / 255.0, ((c >> 8) & 255) / 255.0, (c & 255) / 255.0


# ---------------------------------------------------------------- drawing state
C = None
ONLY = -1


def set_fill(col):
    C.set_source_rgb(*rgb(col))


def set_stroke(col):
    C.set_source_rgb(*rgb(col))


def ellipse_path(cx, cy, rx, ry):
    C.save()
    C.translate(cx, cy)
    C.scale(rx, ry)
    C.arc(0, 0, 1, 0, 2 * math.pi)
    C.restore()


def fill_ellipse(cx, cy, rx, ry):
    C.new_path()
    ellipse_path(cx, cy, rx, ry)
    C.fill()


def quad_to(cx, cy, px, py):
    """cairo has no quadratic curve: convert from current point."""
    x0, y0 = C.get_current_point()
    C.curve_to(x0 + 2.0 / 3.0 * (cx - x0), y0 + 2.0 / 3.0 * (cy - y0),
               px + 2.0 / 3.0 * (cx - px), py + 2.0 / 3.0 * (cy - py), px, py)


def line(a, b, w, col):
    C.new_path()
    C.move_to(a[0], a[1])
    C.line_to(b[0], b[1])
    C.set_line_cap(cairo.LINE_CAP_ROUND)
    C.set_line_width(w)
    set_stroke(col)
    C.stroke()


def circle(c, r, col):
    C.new_path()
    C.arc(c[0], c[1], r + OL, 0, 2 * math.pi)
    set_fill(C_OUT)
    C.fill()
    C.new_path()
    C.arc(c[0], c[1], r, 0, 2 * math.pi)
    set_fill(col)
    C.fill()


def oval(c, rx, ry, rot, col, ol):
    C.save()
    C.translate(c[0], c[1])
    C.rotate(rot)
    set_fill(C_OUT)
    fill_ellipse(0, 0, rx + ol, ry + ol)
    set_fill(col)
    fill_ellipse(0, 0, rx, ry)
    C.restore()


def ear(x, y, rot):
    C.save()
    C.translate(x, y)
    C.rotate(rot)
    C.new_path()
    C.move_to(-4.6, 3)
    C.curve_to(-6.4, -7, -11.8, -18, -11.0, -25)
    C.curve_to(-10, -35, 9, -35, 11.0, -25)
    C.curve_to(12.4, -17, 8, -7, 4.6, 3)
    C.close_path()
    C.set_line_join(cairo.LINE_JOIN_ROUND)
    C.set_line_width(1.6 * OL)
    set_stroke(C_OUT)
    set_fill(C_FUR)
    C.fill_preserve(); set_stroke(C_OUT)
    C.stroke()
    C.new_path()
    C.move_to(-3.6, 1)
    C.curve_to(-4.4, -8, -6.2, -15, -2.6, -16.5)
    C.curve_to(0, -17.6, 4.8, -16, 4.6, -13)
    C.curve_to(4.4, -9, 3.4, -4, 3.2, 1)
    C.close_path()
    C.set_line_width(1.6 * OL)
    set_fill(C_PINK)
    C.fill_preserve(); set_stroke(C_OUT)
    C.stroke()
    C.restore()


# ---------------------------------------------------------------- pose / skeleton
class Pose:
    __slots__ = ('hip', 'lean', 'htilt', 'hdy', 'expr', 'arm', 'leg_ik', 'ank',
                 'th', 'sh', 'foot', 'rot', 'pivy', 'heart', 'wave', 'blink')

    def __init__(self):
        self.hip = [0.0, 0.0]
        self.lean = 0.0
        self.htilt = 0.0
        self.hdy = 0.0
        self.expr = 0
        self.arm = [[0.0, 0.0], [0.0, 0.0]]
        self.leg_ik = [0, 0]
        self.ank = [[0.0, 0.0], [0.0, 0.0]]
        self.th = [0.0, 0.0]
        self.sh = [0.0, 0.0]
        self.foot = [0.0, 0.0]
        self.rot = 0.0
        self.pivy = 0.0
        self.heart = 0
        self.wave = 0
        self.blink = 0


def vadd(a, b, k):
    return [a[0] + b[0] * k, a[1] + b[1] * k]


def dirv(a):
    return [-math.sin(a), math.cos(a)]


def ik(hip, t):
    dx = t[0] - hip[0]
    dy = t[1] - hip[1]
    d = math.hypot(dx, dy)
    mx = THIGH + SHIN - 0.3
    if d > mx:
        dx *= mx / d
        dy *= mx / d
        d = mx
    a = (THIGH * THIGH - SHIN * SHIN + d * d) / (2 * d)
    h = math.sqrt(max(0.0, THIGH * THIGH - a * a))
    m = [hip[0] + dx / d * a, hip[1] + dy / d * a]
    k1 = [m[0] - dy / d * h, m[1] + dx / d * h]
    k2 = [m[0] + dy / d * h, m[1] - dx / d * h]
    return k1 if k1[0] < k2[0] else k2


def skel(p):
    c = math.cos(p.lean)
    sn = math.sin(p.lean)
    axis = [-sn, -c]
    perp = [c, -sn]
    s = {'axis': axis, 'perp': perp}
    s['neck'] = vadd(p.hip, axis, TORSO)
    base = vadd(s['neck'], axis, -5)
    s['sh'] = [vadd(base, perp, -12.5), vadd(base, perp, 12.5)]
    s['el'] = [vadd(s['sh'][i], dirv(p.arm[i][0]), UARM) for i in range(2)]
    s['wr'] = [vadd(s['el'][i], dirv(p.arm[i][1]), FARM) for i in range(2)]
    s['glove'] = [vadd(s['wr'][i], dirv(p.arm[i][1]), 6.5) for i in range(2)]
    s['hipj'] = [vadd(p.hip, perp, -6.2), vadd(p.hip, perp, 6.2)]
    s['knee'] = [None, None]
    s['ank'] = [None, None]
    for i in range(2):
        if p.leg_ik[i]:
            s['knee'][i] = ik(s['hipj'][i], p.ank[i])
            s['ank'][i] = p.ank[i]
        else:
            s['knee'][i] = vadd(s['hipj'][i], dirv(p.th[i]), THIGH)
            s['ank'][i] = vadd(s['knee'][i], dirv(p.sh[i]), SHIN)
    s['hang'] = p.lean + p.htilt
    s['hc'] = [s['neck'][0] - math.sin(s['hang']) * 17.0,
               s['neck'][1] - math.cos(s['hang']) * 17.0 + p.hdy]
    return s


def draw_head(P, s):
    global C
    if ONLY >= 0 and ONLY != P_HEAD:
        return
    C.save()
    C.translate(s['hc'][0], s['hc'][1])
    C.rotate(-s['hang'])
    C.scale(HK, HK)
    # ear angles (left, right) for each face: as in the reference, they stay put whatever the mood
    spread = [(8, 40), (4, 20), (8, 40), (8, 40), (80, 80), (20, 38), (8, 40)]
    el, er = spread[P.expr]
    ear(-9.0, -9.6, -D2R(el))
    ear(9.0, -9.6, D2R(er))
    C.new_path()
    C.move_to(0, -14.8)
    C.curve_to(11.5, -14.8, 17.6, -11, 17.8, -1)
    C.curve_to(18.4, 11, 14, 14.4, 0, 14.4)
    C.curve_to(-14, 14.4, -18.4, 11, -17.8, -1)
    C.curve_to(-17.6, -11, -11.5, -14.8, 0, -14.8)
    C.close_path()
    C.set_line_width(1.6 * OL)
    set_fill(C_FUR)
    C.fill_preserve(); set_stroke(C_OUT)
    C.stroke()
    set_stroke(C_OUT)
    set_fill(C_OUT)
    C.set_line_cap(cairo.LINE_CAP_ROUND)
    C.set_line_join(cairo.LINE_JOIN_ROUND)
    C.set_line_width(1.3)

    def stroke(*pts):
        C.new_path()
        C.move_to(*pts[0])
        for q in pts[1:]:
            C.line_to(*q)
        C.stroke()

    for k in range(2):
        ex = 9.6 if k else -10.4
        ey = -1.6
        o = 1 if k else -1                      # toward the outside of the face
        C.new_path()
        if P.expr == E_CRY:                     # squeezed shut, tears running down
            stroke((ex - 3.0 * o, ey - 1.4), (ex - 0.6 * o, ey + 0.5), (ex + 3.0 * o, ey + 1.0))
            set_stroke(C_TEAR)
            C.set_line_width(1.0)
            for dx in (-0.9, 0.9):
                stroke((ex + dx, ey + 2.2), (ex + dx + 0.3 * o, ey + 9.4))
            set_stroke(C_OUT)
            C.set_line_width(1.3)
        elif P.expr == E_SAD:                   # heavy lids, drooping outward
            stroke((ex - 2.8 * o, ey - 1.0), (ex + 2.8 * o, ey + 0.8))
            stroke((ex - 1.8 * o, ey + 1.7), (ex, ey + 2.4), (ex + 1.6 * o, ey + 2.3))
        elif P.expr == E_GRUMPY:                # half-lidded stare with a line under it
            stroke((ex - 3.0, ey - 1.0), (ex + 3.0, ey - 1.0))
            C.new_path()
            C.arc(ex, ey - 0.8, 1.7, 0, math.pi)
            C.fill()
            stroke((ex - 2.0, ey + 2.8), (ex + 2.0, ey + 2.8))
        elif P.expr == E_SLEEP or P.blink:
            stroke((ex - 2.3, ey), (ex + 2.3, ey))
        elif P.expr == E_HAPPY:
            stroke((ex - 2.4, ey + 1.4), (ex, ey - 1.6), (ex + 2.4, ey + 1.4))
        else:
            r = 2.2 if P.expr == E_SURPRISED else 1.3
            fill_ellipse(ex, ey, r, r)
    fill_ellipse(-0.8, 1.6, 1.3, 0.75)          # nose
    C.new_path()
    if P.expr == E_SURPRISED:
        ellipse_path(-6.8, 7.6, 2.8, 3.0)
        C.fill()
    elif P.expr == E_CRY:                       # wailing: a dome with a flat bottom
        C.move_to(-10.6, 9.6)
        C.curve_to(-10.4, 3.6, -3.4, 3.6, -3.2, 9.6)
        C.close_path()
        C.stroke()
    elif P.expr == E_GRUMPY:                    # turned-down corner
        stroke((-10.8, 8.8), (-10.0, 6.4), (-3.8, 6.4))
    else:                                       # the flat mouth, off to one side
        stroke((-0.6, 8.0), (7.6, 8.0))
    if P.expr == E_HAPPY:
        set_fill(C_PINK)
        fill_ellipse(-15.4 + 2.2, 1.6 + 1.3, 2.2, 1.3)
        fill_ellipse(8.6 + 2.2, 1.6 + 1.3, 2.2, 1.3)
    C.restore()


def AX(P, s, along, side):
    return vadd(vadd(P.hip, s['axis'], along), s['perp'], side)


def draw_torso(P, s):
    if ONLY >= 0 and ONLY != P_TORSO:
        return
    C.new_path()
    C.move_to(*AX(P, s, 4, 10))
    for bulge, end in (((10, 17), (7, 20.5)), ((8.5, 27), (2.5, 23)), ((-2, 27.5), (-2, 21)), ((-6, 18), (-2, 10))):
        quad_to(*AX(P, s, *bulge), *AX(P, s, *end))
    C.set_line_join(cairo.LINE_JOIN_ROUND)
    C.set_line_width(1.6 * OL)
    set_fill(C_FUR)
    C.fill_preserve(); set_stroke(C_OUT)
    C.stroke()
    top, bot = TORSO + 3, -4.0
    C.new_path()
    C.move_to(*AX(P, s, top, -9))
    C.line_to(*AX(P, s, top, 9))
    quad_to(*AX(P, s, top, 12), *AX(P, s, top - 6, 12))
    C.curve_to(*AX(P, s, 16, 12.3), *AX(P, s, 8, 13), *AX(P, s, 1, 12.8))
    quad_to(*AX(P, s, bot, 12.5), *AX(P, s, bot, 6))
    C.line_to(*AX(P, s, bot, -6))
    quad_to(*AX(P, s, bot, -12.5), *AX(P, s, 1, -12.8))
    C.curve_to(*AX(P, s, 8, -13), *AX(P, s, 16, -12.3), *AX(P, s, top - 6, -12))
    quad_to(*AX(P, s, top, -12), *AX(P, s, top, -9))
    C.close_path()
    C.set_line_join(cairo.LINE_JOIN_ROUND)
    C.set_line_width(1.6 * OL)
    set_stroke(C_OUT)
    set_fill(C_FUR)
    C.fill_preserve(); set_stroke(C_OUT)
    C.stroke()
    oval(AX(P, s, 11.5, -0.6), 9.4, 10.6, -P.lean, C_PINK, 1.0)


def draw_arm(P, s, i):
    if ONLY >= 0 and ONLY != P_ARMF + i:
        return
    sh, el, wr = s['sh'][i], s['el'][i], s['wr'][i]
    for w, col in ((4.6 + 2 * OL, C_OUT), (4.6, C_FUR)):
        line(sh, el, w, col)
        line(el, wr, w, col)
    oval(vadd(wr, dirv(P.arm[i][1]), 2.6), 4.9, 5.0, 0, C_FUR, OL)


def draw_leg(P, s, i):
    if ONLY >= 0 and ONLY != P_LEGF + i:
        return
    a = s['ank'][i]
    h = s['hipj'][i]
    k = s['knee'][i]
    f = P.foot[i]
    line(h, k, 5 + 2 * OL, C_OUT)
    line(k, a, 5 + 2 * OL, C_OUT)
    C.save()
    C.translate(a[0], a[1])
    C.rotate(f)
    C.new_path()
    C.move_to(3.2, -3.4)
    C.line_to(4.0, 3.9)
    C.line_to(-9, 3.9)
    C.curve_to(-13, 3.9, -13, -5.6, -7.4, -5.8)
    quad_to(-3.6, -5.8, -2.4, -2.6)
    C.close_path()
    C.set_line_join(cairo.LINE_JOIN_ROUND)
    C.set_line_width(1.6 * OL)
    set_stroke(C_OUT)
    set_fill(C_FUR)
    C.fill_preserve(); set_stroke(C_OUT)
    C.stroke()
    C.restore()
    line(h, k, 5, C_FUR)
    line(k, a, 5, C_FUR)


def draw_all(P):
    s = skel(P)
    draw_arm(P, s, 0)
    draw_leg(P, s, 0)
    sitting = P.hip[1] > 126
    if not sitting:
        draw_leg(P, s, 1)
    draw_torso(P, s)
    if sitting:
        draw_leg(P, s, 1)
    draw_head(P, s)
    draw_arm(P, s, 1)
    if P.heart and ONLY < 0:
        hx = s['hc'][0] + 33
        hy = s['hc'][1] - 8 - 3 * (P.heart - 1)
        set_fill(C_NEON)
        C.new_path()
        C.move_to(hx, hy + 6)
        C.curve_to(hx - 10, hy - 1, hx - 5, hy - 8, hx, hy - 3)
        C.curve_to(hx + 5, hy - 8, hx + 10, hy - 1, hx, hy + 6)
        C.fill()


def joints(P):
    s = skel(P)
    v = [s['hc'], s['neck'], P.hip, s['el'][0], s['wr'][0], s['el'][1], s['wr'][1],
         s['knee'][0], s['ank'][0], s['knee'][1], s['ank'][1]]
    c = math.cos(P.rot)
    sn = math.sin(P.rot)
    J = []
    for i in range(J_COUNT):
        dx = v[i][0] - 60
        dy = v[i][1] - P.pivy
        J.append([60 + dx * c - dy * sn, P.pivy + dx * sn + dy * c])
    return J


# ---------------------------------------------------------------- pose list
def base_stand(p):
    p.__init__()
    p.hip = [60.0, 101.0 + DROP]
    p.lean = 0.0
    p.pivy = 28 + DROP
    p.arm = [[D2R(12), D2R(3)], [D2R(-12), D2R(-3)]]
    p.leg_ik = [1, 1]
    p.ank = [[52.5, ANK_Y], [68.0, ANK_Y]]


def frame_pose(f):
    p = Pose()
    base_stand(p)
    if f == F_IDLE2:
        p.hip[1] += 0.8
    if F_WALK0 <= f <= F_WALK5:
        ph = (f - F_WALK0) / 6.0
        stride = 15.0
        for i in range(2):
            q = math.fmod(ph + (0.5 if i else 0.0), 1.0)
            base = 66 if i else 54
            if q < 0.5:
                t = q / 0.5
                p.ank[i] = [base - stride / 2 + stride * t, ANK_Y]
                p.foot[i] = 0.0
            else:
                t = (q - 0.5) / 0.5
                p.ank[i] = [base + stride / 2 - stride * (0.5 - 0.5 * math.cos(math.pi * t)),
                            ANK_Y - 5 * math.sin(math.pi * t)]
                p.foot[i] = D2R(-18) * math.sin(math.pi * t)
        sw = math.sin(2 * math.pi * ph)
        p.hip[1] += 1.0 - 1.4 * abs(math.cos(2 * math.pi * ph))
        p.lean = D2R(-4)
        p.arm = [[D2R(-14 * sw + 16), D2R(-18 * sw + 10)],
                 [D2R(14 * sw - 14), D2R(18 * sw - 6)]]
    if f in (F_SIT, F_SIT_BLINK, F_SLEEP):
        p.hip = [68.0, 136.0]
        p.lean = D2R(5)
        p.hdy = 0.5
        p.arm = [[D2R(40), D2R(70)], [D2R(34), D2R(60)]]
        for i in range(2):
            p.leg_ik[i] = 0
            p.th[i] = D2R(80 if i else 84)
            p.sh[i] = D2R(84 if i else 88)
            p.foot[i] = D2R(78)
        if f == F_SLEEP:
            p.htilt = D2R(14)
            p.hdy = 3
            p.expr = 4
            p.lean = D2R(8)
    if f in (F_FALL0, F_FALL1):
        a = -1.0 if f == F_FALL1 else 1.0
        p.hip = [60.0, 106.0 + DROP]
        p.lean = D2R(3)
        p.expr = E_CRY
        p.arm = [[D2R(150 + 12 * a), D2R(165 + 16 * a)],
                 [D2R(-150 + 12 * a), D2R(-165 + 14 * a)]]
        for i in range(2):
            p.leg_ik[i] = 0
            p.th[i] = D2R((28 - 10 * a) if i else (46 + 10 * a))
            p.sh[i] = D2R((-10 + 12 * a) if i else (18 - 12 * a))
            p.foot[i] = D2R(40 if i else 20)
    if f == F_POP:
        p.hip = [60.0, 102.0 + DROP]
        p.lean = D2R(-3)
        p.expr = E_CRY
        p.arm = [[D2R(160), D2R(172)], [D2R(-140), D2R(-165)]]
        for i in range(2):
            p.leg_ik[i] = 0
            p.th[i] = D2R(14 if i else 24)
            p.sh[i] = D2R(-6 if i else 4)
            p.foot[i] = D2R(30)
    if f == F_LAND:
        p.hip = [60.0, 108.0 + DROP]
        p.lean = D2R(14)
        p.expr = E_SAD
        p.hdy = 2
        p.arm = [[D2R(65), D2R(48)], [D2R(-60), D2R(-70)]]
        p.ank = [[49.0, ANK_Y], [70.0, ANK_Y]]
    if F_DANGLE0 <= f <= F_DANGLE4:
        ang = [15.0, 7.5, 0.0, -7.5, -15.0][f - F_DANGLE0]
        k = ang / 15.0
        p.hip = [60.0, 100.0 + DROP]
        p.lean = 0.0
        p.expr = E_GRUMPY
        p.rot = D2R(ang)
        p.pivy = 28 + DROP
        p.arm = [[D2R(16 + 8 * k), D2R(10 + 6 * k)],
                 [D2R(-16 + 8 * k), D2R(-10 + 6 * k)]]
        for i in range(2):
            p.leg_ik[i] = 0
            p.th[i] = D2R(-4 + 14 * k + (6 if i else 0))
            p.sh[i] = D2R(2 + 12 * k)
            p.foot[i] = D2R(55)
    if f in (F_WAVE0, F_WAVE1):
        s = 1.0 if f == F_WAVE0 else -1.0
        p.arm[1][0] = D2R(-150)
        p.arm[1][1] = D2R(-175 + 22 * s)
    if f == F_SURPRISED:
        p.hip[1] -= 1
        p.expr = 1
        p.lean = D2R(-6)
        p.arm = [[D2R(78), D2R(95)], [D2R(-78), D2R(-95)]]
    if f in (F_PET0, F_PET1):
        k = 1 if f == F_PET1 else 0
        p.expr = 5
        p.htilt = D2R(2 if k else 6)
        p.heart = 1 + k
        p.hip[1] += 0.4 * k
        p.arm = [[D2R(14), D2R(-20)], [D2R(-14), D2R(30)]]
    if f == F_STAND_BLINK:
        p.hdy = 0.6
    if f in (F_STAND_BLINK, F_SIT_BLINK):
        p.blink = 1
    return p


# ---------------------------------------------------------------- rendering
def render(P, only, mirror):
    global C, ONLY
    surface = cairo.ImageSurface(cairo.FORMAT_ARGB32, PW_, PH_)
    C = cairo.Context(surface)
    ONLY = only
    C.set_antialias(cairo.ANTIALIAS_DEFAULT)
    C.scale(SS, SS)
    if P.rot:
        C.translate(60, P.pivy)
        C.rotate(P.rot)
        C.translate(-60, -P.pivy)
    draw_all(P)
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
    """The pale glow around the outline (alpha dilate 5x5, box blur 3x3 *0.42)."""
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
    # pixels where ia <= 0 were untouched
    out = np.where(ia > 0, out, im)
    return out.astype(np.uint32)


# ---------------------------------------------------------------- fitting (port of tools/fit_pose.h)
def fit_move(p, dx, dy):
    c, s = math.cos(p.rot), math.sin(p.rot)
    x, y = c * dx, -s * dx
    p.hip[0] += x
    p.hip[1] += y + dy
    p.pivy += dy
    for a in p.ank:
        a[0] += x
        a[1] += y + dy


def fit_edge(f, side):
    """Outermost drawn pixel of pose f: 0 bottom, 1 left, 2 right, 3 top."""
    ax, ay = [(0, -70), (24, 0), (-24, 0), (0, 24)][side]
    q = frame_pose(f)
    fit_move(q, ax, ay)
    ys, xs = np.nonzero((render(q, -1, 0) >> 24) > 40)
    v = ys if side in (0, 3) else xs
    best = v.min() if side in (1, 3) else v.max()
    return int(best) - int((ax if side in (1, 2) else ay) * SS)


def fit_offsets():
    room = 4
    up, side, feet = [0.0] * FCOUNT, [0.0] * FCOUNT, 0.0
    standing = [i <= F_WALK5 or i >= F_WAVE0 for i in range(FCOUNT)]
    for i in range(FCOUNT):
        b = fit_edge(i, 0) - (PH_ - 1 - room)
        l = room - fit_edge(i, 1)
        r = fit_edge(i, 2) - (PW_ - 1 - room)
        if b > 0:
            up[i] = b / SS
        side[i] = ((l - r) / 2.0 / SS if l > 0 and r > 0 else
                   l / SS if l > 0 else -r / SS if r > 0 else 0.0)
        if standing[i]:
            feet = max(feet, up[i])
    out = []
    for i in range(FCOUNT):
        dy = -(feet if standing[i] else up[i])
        q = frame_pose(i)
        fit_move(q, side[i], dy)
        fit = (side[i], dy)
        out.append(fit)
        ys = np.nonzero((render(q, -1, 0) >> 24) > 40)[0]
        if ys.min() < 1:
            sys.stderr.write("pose %d touches the top\n" % i)
    return out


def fitted(f, fits):
    p = frame_pose(f)
    fit_move(p, *fits[f])
    return p


W_ = []


def store(im):
    """Port of store(): RLE words: runs >= 3 as (count, word); literals with a
    0x80000000 marker word whose low bits hold the count of literal words."""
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
    out_path = sys.argv[1] if len(sys.argv) > 1 else 'src/singus_data.h'

    off = [[0] * FCOUNT for _ in range(2)]
    head = [[[0, 0] for _ in range(FCOUNT)] for _ in range(2)]
    jt = [[[[0, 0] for _ in range(J_COUNT)] for _ in range(FCOUNT)] for _ in range(2)]
    loff = [[0] * P_COUNT for _ in range(6)]
    lj = [[[0, 0] for _ in range(5)] for _ in range(6)]

    fits = fit_offsets()
    for fi in range(2):
        for f in range(FCOUNT):
            P = fitted(f, fits)
            im = render(P, -1, fi)
            im = halo(im)
            off[fi][f] = store(im)
            J = joints(P)
            for k in range(J_COUNT):
                x = (GW - J[k][0]) if fi else J[k][0]
                jt[fi][f][k][0] = S10(x)
                jt[fi][f][k][1] = S10(J[k][1])
            head[fi][f][0] = jt[fi][f][J_H][0]
            head[fi][f][1] = jt[fi][f][J_H][1]

    rowpose = [F_FALL0, F_SIT, F_STAND]
    for row in range(3):
        for fi in range(2):
            P = fitted(rowpose[row], fits)
            s = skel(P)
            for l in range(P_COUNT):
                im = render(P, l, fi)
                loff[row * 2 + fi][l] = store(im)
            pts = [s['neck'], s['sh'][0], s['sh'][1], s['hipj'][0], s['hipj'][1]]
            for j in range(5):
                x = (GW - pts[j][0]) if fi else pts[j][0]
                lj[row * 2 + fi][j][0] = S10(x)
                lj[row * 2 + fi][j][1] = S10(pts[j][1])

    NW = len(W_)
    with open(out_path, 'w') as o:
        o.write("/* generated by tools/singus_render.py: Singus's frames, ragdoll parts and joint tables (run-length words, like frames_z.c) */\n#pragma once\n")
        o.write("static const uint32_t SINGUS_W[%d] = {" % NW)
        for i in range(NW):
            o.write("%s0x%x," % ("\n" if i % 14 == 0 else "", W_[i]))
        o.write("\n};\nstatic const FrameSet SINGUS_FS = {\n  .words = %d,\n  .off = {" % NW)
        for fi in range(2):
            o.write("{" + "".join("%d," % off[fi][f] for f in range(FCOUNT)) + "},")
        o.write("},\n  .head = {")
        for fi in range(2):
            o.write("{" + "".join("{%d,%d}," % (head[fi][f][0], head[fi][f][1]) for f in range(FCOUNT)) + "},")
        o.write("},\n  .grab_y10 = 420, .head_r10 = 200, .head_top10 = 210, .half_w = 20,\n  .joint = {")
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
        o.write("},\n  .rigid = 0, .acc_r10 = 200, .acc_top10 = 210, .acc_eye10 = 10,\n};\n")
    sys.stderr.write("%d words\n" % NW)


if __name__ == '__main__':
    main()
