/* more_render: five pictures out of one file (tools/render.sh picks one with -DLOOK=n):
     0 verity     Verity, a smiling yellow ball that floats (no limbs, one piece)
     1 veritym    the monster it turns into: starved, yellow, far too long limbs, a bald egg of a head, small black eyes and a grin from ear to ear with human teeth
     2 aka99      99aka69, a stickman with a blue cap, one blue eye and his blue thing in the hand
     3 aka99red   the same one after he turns red: a crooked red cap and a knife
     4 jumpline   Jumpline: a white circle for a head on a white bell, thick black line, no face, no arms, no legs (one piece)
   Same skeleton, poses and output as the other tools/_render.m files.
     sh tools/render.sh verity veritym aka99 aka99red jumpline   (Linux or Mac) */
#ifndef LOOK
#define LOOK 0
#endif
#define BALL (LOOK == 0)
#define MON (LOOK == 1)
#define RED (LOOK == 3)
#define JUMP (LOOK == 4)
#define ONE (BALL || JUMP)               /* all in one piece: only the body is drawn */
#define NAME (LOOK == 0 ? "VERITY" : LOOK == 1 ? "VERITYM" : LOOK == 2 ? "AKA99" : LOOK == 3 ? "AKA99RED" : "JUMPLINE")
#import <Cocoa/Cocoa.h>

#define GW 120
#define GH 150
#define SS 2
#define PW_ (GW * SS)
#define PH_ (GH * SS)
#define FCOUNT 26
enum { F_STAND, F_STAND_BLINK, F_IDLE2, F_WALK0, F_WALK1, F_WALK2, F_WALK3, F_WALK4, F_WALK5, F_SIT, F_SIT_BLINK, F_SLEEP, F_FALL0, F_FALL1,
       F_POP, F_LAND, F_DANGLE0, F_DANGLE1, F_DANGLE2, F_DANGLE3, F_DANGLE4, F_WAVE0, F_WAVE1, F_SURPRISED, F_PET0, F_PET1 };
enum { P_TORSO, P_HEAD, P_ARMF, P_ARMN, P_LEGF, P_LEGN, P_COUNT };
enum { J_H, J_N, J_P, J_EF, J_WF, J_EN, J_WN, J_KF, J_AF, J_KN, J_AN, J_COUNT };
typedef struct { double x, y; } V;
#define D2R(a) ((a) * M_PI / 180.0)

/* ---------------------------------------------------------------- palette */
#define C_OUT    0x0d0b08
static const double OL = 1.15;

static CGContextRef C;
static int ONLY = -1, FLIP;            /* FLIP: this picture is mirrored afterwards, so lettering is drawn backwards */
static void fillc(uint32_t c) { CGContextSetRGBFillColor(C, ((c >> 16) & 255) / 255.0, ((c >> 8) & 255) / 255.0, (c & 255) / 255.0, 1); }
static void strokec(uint32_t c) { CGContextSetRGBStrokeColor(C, ((c >> 16) & 255) / 255.0, ((c >> 8) & 255) / 255.0, (c & 255) / 255.0, 1); }
static void path_poly(const V *p, int n) { CGContextBeginPath(C); CGContextMoveToPoint(C, p[0].x, p[0].y); for (int i = 1; i < n; i++) CGContextAddLineToPoint(C, p[i].x, p[i].y); CGContextClosePath(C); }
static void poly(const V *p, int n, uint32_t col, double ol)       /* outlined polygon */
{
    path_poly(p, n); CGContextSetLineJoin(C, kCGLineJoinRound); CGContextSetLineWidth(C, 2 * ol); strokec(C_OUT); fillc(C_OUT); CGContextDrawPath(C, kCGPathFillStroke);
    path_poly(p, n); fillc(col); CGContextFillPath(C);
}
static void line(V a, V b, double w, uint32_t col)
{
    CGContextBeginPath(C); CGContextMoveToPoint(C, a.x, a.y); CGContextAddLineToPoint(C, b.x, b.y);
    CGContextSetLineCap(C, kCGLineCapRound); CGContextSetLineWidth(C, w); strokec(col); CGContextStrokePath(C);
}
static void capsule(V a, V b, double w, uint32_t col) { line(a, b, w + 2 * OL, C_OUT); line(a, b, w, col); }
static void circle(V c, double r, uint32_t col)
{
    CGContextBeginPath(C); CGContextAddArc(C, c.x, c.y, r + OL, 0, 2 * M_PI, 0); fillc(C_OUT); CGContextFillPath(C);
    CGContextBeginPath(C); CGContextAddArc(C, c.x, c.y, r, 0, 2 * M_PI, 0); fillc(col); CGContextFillPath(C);
}
static V vadd(V a, V b, double k) { V r = { a.x + b.x * k, a.y + b.y * k }; return r; }
static V dirv(double a) { V r = { -sin(a), cos(a) }; return r; }      /* from straight down, positive = toward the front (left) */

/* ---------------------------------------------------------------- poses */
typedef struct {
    V hip; double lean, htilt, hdy; int expr;
    double arm[2][2];                    /* far, near: upper arm and forearm angles from straight down */
    int leg_ik[2]; V ank[2]; double th[2], sh[2], foot[2];
    double rot, pivy; int heart, wave;
} Pose;
typedef struct { V neck, sh[2], el[2], wr[2], glove[2], hipj[2], knee[2], ank[2], hc; double hang; V axis, perp; } Skel;
static const double TORSO = MON ? 37 : 34, UARM = MON ? 28 : 17, FARM = MON ? 30 : 16, THIGH = MON ? 32 : 20.5, SHIN = MON ? 32 : 20.5;

static void ik(V hip, V t, V *knee)
{
    double dx = t.x - hip.x, dy = t.y - hip.y, d = hypot(dx, dy), mx = THIGH + SHIN - 0.3;
    if (d > mx) { dx *= mx / d; dy *= mx / d; d = mx; }
    double a = (THIGH * THIGH - SHIN * SHIN + d * d) / (2 * d), h = sqrt(fmax(0, THIGH * THIGH - a * a));
    V m = { hip.x + dx / d * a, hip.y + dy / d * a }, k1 = { m.x - dy / d * h, m.y + dx / d * h }, k2 = { m.x + dy / d * h, m.y - dx / d * h };
    *knee = k1.x < k2.x ? k1 : k2;                                   /* knee points to the front (left) */
}
static void skel(const Pose *p, Skel *s)
{
    double c = cos(p->lean), sn = sin(p->lean);
    s->axis = (V){ -sn, -c }; s->perp = (V){ c, -sn };
    s->neck = vadd(p->hip, s->axis, TORSO);
    V base = vadd(s->neck, s->axis, -7);
    s->sh[0] = vadd(base, s->perp, MON ? -7 : -1); s->sh[1] = vadd(base, s->perp, MON ? 7 : 1);
    for (int i = 0; i < 2; i++) {
        s->el[i] = vadd(s->sh[i], dirv(p->arm[i][0]), UARM);
        s->wr[i] = vadd(s->el[i], dirv(p->arm[i][1]), FARM);
        s->glove[i] = vadd(s->wr[i], dirv(p->arm[i][1]), 4.5);
    }
    s->hipj[0] = vadd(p->hip, s->perp, MON ? -4 : -1); s->hipj[1] = vadd(p->hip, s->perp, MON ? 4 : 1);
    for (int i = 0; i < 2; i++) {
        if (p->leg_ik[i]) { ik(s->hipj[i], p->ank[i], &s->knee[i]); s->ank[i] = p->ank[i]; }
        else { s->knee[i] = vadd(s->hipj[i], dirv(p->th[i]), THIGH); s->ank[i] = vadd(s->knee[i], dirv(p->sh[i]), SHIN); }
    }
    s->hang = p->lean + p->htilt;
    s->hc = (V){ s->neck.x - sin(s->hang) * (MON ? 12 : 13), s->neck.y - cos(s->hang) * (MON ? 12 : 13) + p->hdy };
}
/* ---------------------------------------------------------------- parts */

/* a Roblox limb: a block from a to b with slightly rounded corners */
static void block(V a, V b, double w, double r, uint32_t col, double ol)
{
    double L = hypot(b.x - a.x, b.y - a.y);
    CGContextSaveGState(C); CGContextTranslateCTM(C, a.x, a.y); CGContextRotateCTM(C, atan2(b.y - a.y, b.x - a.x));
    CGPathRef p = CGPathCreateWithRoundedRect(CGRectMake(0, -w / 2, L, w), fmin(r, L / 2.01), r, NULL);
    if (ol > 0) { CGContextAddPath(C, p); CGContextSetLineWidth(C, 2 * ol); strokec(C_OUT); CGContextStrokePath(C); }
    CGContextAddPath(C, p); fillc(col); CGContextFillPath(C);
    CGPathRelease(p); CGContextRestoreGState(C);
}
static void strand(double x0, double y0, double cx, double cy, double x1, double y1, double w, uint32_t col)
{
    CGContextBeginPath(C); CGContextMoveToPoint(C, x0, y0); CGContextAddQuadCurveToPoint(C, cx, cy, x1, y1);
    CGContextSetLineCap(C, kCGLineCapRound); CGContextSetLineWidth(C, w); strokec(col); CGContextStrokePath(C);
}
static void blob(const double (*p)[2], int n, uint32_t c, double o)          /* smooth closed shape through the points */
{
    for (int pass = o > 0 ? 0 : 1; pass < 2; pass++) {
        CGContextBeginPath(C); CGContextMoveToPoint(C, p[0][0], p[0][1]);
        for (int i = 0; i < n; i++) {
            const double *a = p[(i + n - 1) % n], *b = p[i], *d = p[(i + 1) % n], *e = p[(i + 2) % n];
            CGContextAddCurveToPoint(C, b[0] + (d[0] - a[0]) / 6, b[1] + (d[1] - a[1]) / 6, d[0] - (e[0] - b[0]) / 6, d[1] - (e[1] - b[1]) / 6, d[0], d[1]);
        }
        CGContextClosePath(C); CGContextSetLineJoin(C, kCGLineJoinRound);
        if (!pass) { CGContextSetLineWidth(C, 2 * o); strokec(C_OUT); CGContextStrokePath(C); } else { fillc(c); CGContextFillPath(C); }
    }
}
static void oval(double x, double y, double rx, double ry, uint32_t c, double o)
{
    if (o > 0) { fillc(C_OUT); CGContextFillEllipseInRect(C, CGRectMake(x - rx - o, y - ry - o, 2 * (rx + o), 2 * (ry + o))); }
    fillc(c); CGContextFillEllipseInRect(C, CGRectMake(x - rx, y - ry, 2 * rx, 2 * ry));
}
#define YEL 0xffde21
#define YEL2 0xe9b90c
#define MO1 0xf5d33a                     /* the monster's skin */
#define MO2 0xcfa31f
#define MO3 0x8a6212
#define HAT (RED ? 0xdc6e76 : 0x416efa)
#define CLOTH (RED ? 0xdc7074 : 0xc2b9fb)
static int LAYERS;                       /* drawing the ragdoll's parts: arms straight down, or the run-time poses would start crooked */
static void in_head(const Skel *s) { CGContextSaveGState(C); CGContextTranslateCTM(C, s->hc.x, s->hc.y); CGContextRotateCTM(C, -s->hang); }
static void draw_ball(const Pose *P)
{
    int e = P->expr; double wx = e == 2 ? 1.13 : 1, wy = e == 2 ? 0.84 : 1;
    CGContextSaveGState(C); CGContextTranslateCTM(C, P->hip.x, P->hip.y); CGContextRotateCTM(C, -P->htilt); CGContextScaleCTM(C, wx, wy);
    oval(0, 0, 29, 29, YEL, 1.5);
    CGContextSaveGState(C); CGContextBeginPath(C); CGContextAddArc(C, 0, 0, 29, 0, 2 * M_PI, 0); CGContextClip(C);
    oval(0, 0, 29, 29, YEL2, 0); oval(-1.5, -2.5, 28.4, 28.4, YEL, 0); oval(-11, -18, 8, 4.4, 0xfff07a, 0);
    CGContextRestoreGState(C);
    for (int k = 0; k < 2; k++) {                                                 /* black eyes, looking a little to where it floats */
        double x = k ? 7.4 : -11.4, y = -7.6;
        if (e == 6 || e == 4 || e == 2) strand(x - 4, y, x, y + (e == 2 ? -3 : 2.6), x + 4, y, 2.3, C_OUT);
        else if (e == 5) strand(x - 4.2, y + 2.4, x, y - 6.4, x + 4.2, y + 2.4, 2.5, C_OUT);
        else oval(x, y, e == 1 ? 3.1 : 3.7, e == 1 ? 4.4 : 6.6, C_OUT, 0);
    }
    if (e == 1) oval(-2, 12, 5.4, 6.6, C_OUT, 0);
    else if (e == 4) strand(-10, 8, -2, 13.4, 6, 8, 2.3, C_OUT);
    else {                                                                        /* the grin, from ear to ear */
        CGContextBeginPath(C); CGContextMoveToPoint(C, -20.6, 3.6); CGContextAddCurveToPoint(C, -15, 25.4, 11, 25.4, 16.6, 3.6);
        CGContextSetLineCap(C, kCGLineCapRound); CGContextSetLineWidth(C, 3.1); strokec(C_OUT); CGContextStrokePath(C);
        strand(-23, 4.6, -21, 1.6, -17.8, 2.6, 2.1, C_OUT); strand(13.8, 2.6, 17, 1.6, 19, 4.6, 2.1, C_OUT);
    }
    CGContextRestoreGState(C);
}
/* hip: the bottom of her. th[0]: how far she is stretched (0 = as she is), htilt: the head rolls that way on top of the body */
enum { J_R = 21, J_H_ = 57 };
static V jump_head(const Pose *P)
{
    double k = P->th[0], h = J_H_ * (1 + k); V top = { P->hip.x - sin(P->lean) * h, P->hip.y - cos(P->lean) * h };
    double a = P->lean + P->htilt, d = J_R * (1 + k * 0.45) + 1.6; return (V){ top.x - sin(a) * d, top.y - cos(a) * d };
}
static void draw_jump(const Pose *P)
{
    double k = P->th[0], w = 1 - k * 0.8; V c = jump_head(P);
    CGContextSaveGState(C); CGContextTranslateCTM(C, P->hip.x, P->hip.y); CGContextRotateCTM(C, -P->lean); CGContextScaleCTM(C, w, 1 + k);
    static const double p[][2] = { { 0, -57 }, { 8.6, -53.4 }, { 14.2, -43 }, { 17, -28 }, { 18.4, -13 }, { 17.6, -4.6 }, { 12, -0.9 }, { 0, 0 }, { -12, -0.9 }, { -17.6, -4.6 }, { -18.4, -13 }, { -17, -28 }, { -14.2, -43 }, { -8.6, -53.4 } };
    blob(p, 14, 0xffffff, 2.2);
    CGContextRestoreGState(C);
    CGContextSaveGState(C); CGContextTranslateCTM(C, c.x, c.y); CGContextRotateCTM(C, -(P->lean + P->htilt)); CGContextScaleCTM(C, 1 - k * 0.45, 1 + k * 0.45);
    oval(0, 0, J_R - 1.4, J_R - 1.4, 0xffffff, 3); CGContextRestoreGState(C);
}
/* a bone with skin on it: thick at the ends, thin between them */
static void bone(V a, V b, double wa, double wm, double wb, double o, uint32_t c)
{
    double L = hypot(b.x - a.x, b.y - a.y); if (L < 0.1) return; V d = { (b.x - a.x) / L, (b.y - a.y) / L }, q = { -d.y, d.x };
    V m1 = vadd(a, d, L * 0.3), m2 = vadd(a, d, L * 0.72); double A = wa / 2 + o, M = wm / 2 + o, B = wb / 2 + o;
    const double p[8][2] = { { a.x + q.x * A, a.y + q.y * A }, { m1.x + q.x * (M + A) / 2, m1.y + q.y * (M + A) / 2 }, { m2.x + q.x * M, m2.y + q.y * M }, { b.x + q.x * B, b.y + q.y * B },
                             { b.x - q.x * B, b.y - q.y * B }, { m2.x - q.x * M, m2.y - q.y * M }, { m1.x - q.x * (M + A) / 2, m1.y - q.y * (M + A) / 2 }, { a.x - q.x * A, a.y - q.y * A } };
    blob(p, 8, c, 0); oval(a.x, a.y, A, A, c, 0); oval(b.x, b.y, B, B, c, 0);
}
static double grin(double x, double mid, double side) { double u = (x + 0.6) / 9.2; return mid + (side - mid) * u * u; }      /* a line of the mouth: low in the middle, up at the ears */
static void draw_mon_head(const Pose *P, const Skel *s)
{
    int e = P->expr; double jaw = e == 1 ? 11 : e == 3 ? 8 : 0;                                       /* the grin, or torn open all the way down */
    V n0 = vadd(s->neck, s->axis, -5); bone(n0, vadd(s->hc, s->axis, -4), 9.5, 5.4, 6.6, OL, C_OUT); bone(n0, vadd(s->hc, s->axis, -4), 9.5, 5.4, 6.6, 0, MO1);
    line(vadd(n0, s->perp, 2.6), vadd(s->hc, s->perp, 1.8), 1.5, MO2); line(vadd(n0, s->perp, -2.4), vadd(s->hc, s->perp, -1.4), 0.8, MO2);
    in_head(s);
    { double p[12][2] = { { -7.6, -13.4 }, { -0.4, -17 }, { 7, -13.6 }, { 10.2, -6 }, { 10.4, 1 }, { 8.6, 6.4 + jaw * 0.5 }, { 5, 11 + jaw }, { -0.6, 12.8 + jaw }, { -6.2, 11 + jaw }, { -9.8, 6.4 + jaw * 0.5 }, { -11.6, 1 }, { -11, -6 } }; blob(p, 12, MO1, OL); }
    { double p[7][2] = { { 5, -13.6 }, { 9.6, -6 }, { 9.8, 1 }, { 8, 6.4 + jaw * 0.5 }, { 4.6, 10.6 + jaw }, { 7, 2 }, { 7.4, -6 } }; blob(p, 7, MO2, 0); }
    oval(-4.6, -12.2, 3.4, 1.9, 0xfff0a0, 0);
    for (int k = 0; k < 2; k++) {                                                 /* small black holes, close together */
        double x = k ? 3.4 : -5.4, y = -4.6;
        oval(x, y, 3.3, 3.5, MO2, 0); oval(x, y + 0.1, 2.6, 2.9, MO3, 0);
        if (e == 4 || e == 6) strand(x - 2.6, y, x, y + 1.7, x + 2.6, y, 1.4, C_OUT);
        else { oval(x, y, 1.9, 2.3, 0x050302, 0); if (e == 1) oval(x - 0.4, y - 0.4, 0.5, 0.5, 0xffffff, 0); }
    }
    {
        double sd = -0.6, tm = 4.4, bm = 9.8 + jaw;                               /* the corners, and the middle of the upper and the lower lip */
        CGContextSaveGState(C); CGContextBeginPath(C); CGContextMoveToPoint(C, -9.9, sd); CGContextAddQuadCurveToPoint(C, -0.6, 2 * tm - sd, 8.7, sd);
        CGContextAddCurveToPoint(C, 7.6, bm * 0.72, 4, bm + 1, -0.6, bm + 1); CGContextAddCurveToPoint(C, -5.2, bm + 1, -8.8, bm * 0.72, -9.9, sd); CGContextClosePath(C);
        CGPathRef m = CGContextCopyPath(C); CGContextSetLineJoin(C, kCGLineJoinRound); CGContextSetLineWidth(C, 1.5); strokec(C_OUT); CGContextStrokePath(C);
        CGContextAddPath(C, m); CGContextClip(C); fillc(jaw ? 0x2a0608 : 0xfffbee); CGContextFillRect(C, CGRectMake(-16, -6, 32, 50));
        if (jaw) {
            oval(-0.6, bm - 1.6, 3, 4.4, 0xb0404e, 0); line((V){ -0.6, bm - 4.6 }, (V){ -0.6, bm }, 0.6, 0x7a2030);
            for (int k = 0; k < 13; k++) { double x = -9 + k * 1.4; line((V){ x, grin(x, tm, sd) - 2 }, (V){ x, grin(x, tm + 2.4, sd + 1.2) }, 1.2, 0xfffbee); }
            for (int k = 0; k < 7; k++) { double x = -4.5 + k * 1.3; line((V){ x, bm + 2 }, (V){ x, bm - 1.2 - fabs(x + 0.6) * 0.55 }, 1.1, 0xf3e8c8); }
        } else {
            for (int k = 0; k < 10; k++) { double x = -8.2 + k * 1.7; line((V){ x, -2 }, (V){ x, 13 }, 0.45, 0x6a4a20); }
            CGContextBeginPath(C); CGContextMoveToPoint(C, -9.9, sd); CGContextAddQuadCurveToPoint(C, -0.6, 2 * 7.2 - sd, 8.7, sd); CGContextSetLineWidth(C, 0.75); strokec(C_OUT); CGContextStrokePath(C);
        }
        CGPathRelease(m); CGContextRestoreGState(C);
        strand(-11, 0.6, -10.4, -1.6, -8.9, -1.4, 1.1, C_OUT); strand(7.7, -1.4, 9.2, -1.6, 9.8, 0.6, 1.1, C_OUT);      /* it goes up into the cheeks */
    }
    CGContextRestoreGState(C);
}
static void draw_aka_head(const Pose *P, const Skel *s)
{
    int e = P->expr; line(s->neck, s->hc, 3.4, C_OUT);
    in_head(s); oval(0, 0, 13, 13, 0xb8b8b8, 2.7);
    { double a = RED ? 0.72 : -0.07;                                               /* the cap: a straight edge, and everything over it */
      CGContextSaveGState(C); CGContextBeginPath(C); CGContextAddArc(C, 0, 0, 13, 0, 2 * M_PI, 0); CGContextClip(C);
      CGContextRotateCTM(C, a); fillc(HAT); CGContextFillRect(C, CGRectMake(-20, -30, 40, 28.4)); CGContextRestoreGState(C);
      CGContextSaveGState(C); CGContextRotateCTM(C, a); line((V){ -23.4, -1.6 }, (V){ 17.6, -1.6 }, 2.7, C_OUT); CGContextRestoreGState(C); }
    CGContextSaveGState(C); if (RED) { CGContextRotateCTM(C, 0.6); CGContextTranslateCTM(C, 0, 1.4); }
    for (int k = 0; k < 2; k++) {                                                 /* a black one, and one in his colour */
        double x = k ? 4.6 : -2.4, y = k ? 3.6 : 4;
        if (e == 6 || e == 4) line((V){ x - 1.8, y + 0.6 }, (V){ x + 1.8, y + 0.6 }, 1.7, C_OUT);
        else if (e == 5) strand(x - 2, y + 1.4, x, y - 2.6, x + 2, y + 1.4, 1.7, C_OUT);
        else if (e == 2) line((V){ x - 1.8, y - 1.4 }, (V){ x + 1.8, y + 1.4 }, 1.7, C_OUT);
        else if (k) line((V){ x, y - 1.6 }, (V){ x, y + 1.6 }, 2.3, C_OUT);
        else { oval(x, y, 2.2, 3.5, RED ? 0x8a0000 : 0x120a86, 0); oval(x - 0.3, y - 0.4, 1, 2, RED ? 0xf02020 : 0x5a55ff, 0); }
    }
    if (e == 1) oval(-1.4, 9.4, 1.9, 2.1, C_OUT, 0); else if (e == 3) strand(-5.4, 10.2, -1.4, 7.4, 3, 10, 2, C_OUT);
    else strand(-6.6, 7.4, -2.4, 12.4, 3.4, 9.2, 2.1, C_OUT);
    CGContextRestoreGState(C); CGContextRestoreGState(C);
}
static void draw_head(const Pose *P, const Skel *s)
{
    if (ONE || (ONLY >= 0 && ONLY != P_HEAD)) return;
    if (MON) draw_mon_head(P, s); else draw_aka_head(P, s);
}
static void draw_torso(const Pose *P, const Skel *s)
{
    if (ONLY >= 0 && ONLY != P_TORSO) return;
    if (BALL) { draw_ball(P); return; }
    if (JUMP) { draw_jump(P); return; }
    if (!MON) { line(P->hip, s->neck, 3.5, C_OUT);
        V a = vadd(s->neck, s->axis, -2), b = vadd(vadd(s->neck, s->axis, -14), s->perp, 0.4), c = vadd(vadd(s->neck, s->axis, -7), s->perp, 12), m = vadd(vadd(s->neck, s->axis, -15), s->perp, 7);
        CGContextBeginPath(C); CGContextMoveToPoint(C, a.x, a.y); CGContextAddLineToPoint(C, c.x, c.y); CGContextAddQuadCurveToPoint(C, m.x, m.y, b.x, b.y); CGContextClosePath(C);      /* the cloth on his shoulder */
        CGContextSetLineJoin(C, kCGLineJoinRound); CGContextSetLineWidth(C, 2.2); strokec(C_OUT); fillc(CLOTH); CGContextDrawPath(C, kCGPathFillStroke); line(a, b, 3.5, C_OUT); return; }
    CGContextSaveGState(C); CGContextTranslateCTM(C, P->hip.x, P->hip.y); CGContextRotateCTM(C, -P->lean);
    { static const double p[][2] = { { -8, -35 }, { -1, -37.4 }, { 7.8, -35.4 }, { 10.4, -29.6 }, { 9.2, -21 }, { 6, -13.6 }, { 5, -8.4 }, { 6.2, -2 }, { 4, 3.6 }, { -4.4, 3.6 }, { -6.8, -2 }, { -5.2, -8.4 }, { -6.4, -13.6 }, { -10, -21 }, { -10.4, -29.6 } }; blob(p, 15, MO1, OL); }
    { static const double p[][2] = { { 5.6, -35 }, { 9.6, -29.6 }, { 8.4, -21 }, { 5.2, -13.6 }, { 4.2, -8.4 }, { 5.4, -2 }, { 2.4, 3 }, { 2, -8.4 }, { 4, -17 }, { 6.6, -26 } }; blob(p, 10, MO2, 0); }
    for (int k = 0; k < 4; k++) { double y = -30.4 + k * 3.7, w = 7.8 - k * 0.55; strand(-1.8, y, -w * 0.6, y + 0.4, -w, y + 3.4, 1.25, MO2); strand(1.8, y, w * 0.6, y + 0.4, w, y + 3.4, 1.25, k & 1 ? 0xb58a18 : MO3); }     /* ribs under the skin */
    strand(-7, -33.6, -3.4, -31.8, -0.8, -33.4, 1, MO2); strand(7, -33.6, 3.4, -31.8, 0.8, -33.4, 1, MO3); line((V){ 0, -31.6 }, (V){ 0, -18 }, 0.9, MO2);
    strand(-4.4, -15.6, 0, -18.6, 4.2, -15.6, 1.1, MO2); strand(-5, -1.6, -3, 1, -1.8, 3, 0.8, MO2); strand(4.6, -1.6, 2.6, 1, 1.6, 3, 0.8, MO3); CGContextRestoreGState(C);
}
static void thing(V h, double a)         /* what 99aka69 carries: his blue thing with the two little eyes, or the knife */
{
    CGContextSaveGState(C); CGContextTranslateCTM(C, h.x, h.y); CGContextRotateCTM(C, a);
    if (!RED) { block((V){ -8, -4 }, (V){ 6, -4 }, 9, 1.4, 0x1206d8, 2); oval(-3.6, -4, 1.3, 1.7, 0x0c0570, 0.4); oval(1.8, -4, 1.3, 1.7, 0x0c0570, 0.4); oval(-3.6, -4, 0.6, 0.8, 0xc040d0, 0); oval(1.8, -4, 0.6, 0.8, 0x2f7f5a, 0); }
    else { static const V bl[] = { { -2.9, 5 }, { 2.9, 5 }, { 3.6, 17 }, { 0.4, 25 }, { -2.7, 17 } };
        poly(bl, 5, 0xd9d9dc, 1.5); line((V){ 0.7, 7 }, (V){ 1, 17 }, 1.2, 0xffffff); line((V){ 0, -6 }, (V){ 0, 4 }, 6.2, C_OUT); oval(0, -6.4, 1.8, 1.4, 0xd9d9dc, 0); line((V){ -1.4, -0.6 }, (V){ 1.4, -1 }, 1, 0xf6d9a4); line((V){ -1.4, 2 }, (V){ 1.4, 1.6 }, 1, 0xf6d9a4); line((V){ -5.8, 5 }, (V){ 5.8, 4.4 }, 2.3, C_OUT); }
    CGContextRestoreGState(C);
}
static void draw_arm(const Pose *P, const Skel *s, int i)
{
    if (ONE || (ONLY >= 0 && ONLY != P_ARMF + i)) return;
    V f = dirv(P->arm[i][1]), q = { f.y, -f.x };
    if (!MON) {
        line(s->sh[i], s->el[i], 3.3, C_OUT); line(s->el[i], s->wr[i], 3.3, C_OUT);
        if (!i && !RED) { V t[3] = { vadd(s->el[i], f, 5), vadd(s->wr[i], f, 0), vadd(vadd(s->el[i], f, 7), q, -7.4) }; poly(t, 3, CLOTH, 1); line(s->el[i], s->wr[i], 3.3, C_OUT); }
        oval(s->wr[i].x, s->wr[i].y, 2.6, 2.6, C_OUT, 0);
        if (!i && !LAYERS) thing(vadd(s->wr[i], f, 1), RED ? 0.1 : -0.12); else if (!i) thing(vadd(s->wr[i], f, RED ? 0 : 3), 0);
        return;
    }
    uint32_t c = i ? MO1 : MO2;
    V u = dirv(P->arm[i][0]);
    V h = vadd(s->wr[i], f, 3);
    for (int pass = 0; pass < 2; pass++) {                                      /* skin on bones, and fingers that never end */
        double o = pass ? 0 : OL; uint32_t k = pass ? c : C_OUT;
        bone(vadd(s->sh[i], u, 0.5), s->el[i], 6.2, 3.8, 4.2, o, k); bone(s->el[i], s->wr[i], 4.2, 3.2, 3, o, k); bone(s->wr[i], h, 3.2, 4.4, 5.2, o, k);
        for (int j = 0; j < 4; j++) {
            double sp = (j - 1.5) * 1.3, len = j == 0 || j == 3 ? 6 : 7.6; V r = vadd(h, q, sp), m = vadd(vadd(r, f, len * 0.55), q, sp * 0.9), t = vadd(vadd(m, f, len * 0.6), q, -sp * 0.15);
            line(r, m, 1.5 + 2 * o * 0.75, k); line(m, t, 1.1 + 2 * o * 0.7, k);
        }
    }
    line(vadd(vadd(s->sh[i], u, 5), q, i ? 0.5 : -0.5), vadd(s->el[i], u, -5), 0.6, i ? MO2 : MO3); line(vadd(s->el[i], f, 4), vadd(s->wr[i], f, -4), 0.6, i ? MO2 : MO3);
}
static void draw_leg(const Pose *P, const Skel *s, int i)
{
    if (ONE || (ONLY >= 0 && ONLY != P_LEGF + i)) return;
    V a = s->hipj[i], k = s->knee[i], n = s->ank[i]; double f = P->foot[i], cf = cos(f), sf = sin(f);
    V toe = { n.x - (MON ? 11 : 7) * cf - 3 * sf, n.y + 3 * cf - (MON ? 11 : 7) * sf }, heel = { n.x - 3 * sf, n.y + 3 * cf };
    if (!MON) { line(a, k, 3.3, C_OUT); line(k, n, 3.3, C_OUT); line(n, heel, 3.3, C_OUT); line(heel, toe, 3.5, C_OUT); return; }
    uint32_t c = i ? MO1 : MO2;
    for (int pass = 0; pass < 2; pass++) {
        double o = pass ? 0 : OL; uint32_t q = pass ? c : C_OUT;
        bone(a, k, 7.2, 4.4, 4.8, o, q); bone(k, n, 4.8, 3.4, 3.4, o, q); bone(n, heel, 3, 3, 3, o, q);
        bone(heel, toe, 3, 2.6, 2.8, o, q); V tip = vadd(toe, (V){ -cf, -sf }, 2.4); line(toe, tip, 1.4 + 2 * o * 0.8, pass ? MO3 : q);
    }
    { V d = { k.x - a.x, k.y - a.y }, g = { n.x - k.x, n.y - k.y }; line(vadd(a, d, 0.25), vadd(a, d, 0.8), 0.6, i ? MO2 : MO3); line(vadd(k, g, 0.18), vadd(k, g, 0.8), 0.6, i ? MO2 : MO3); oval(k.x, k.y, 1.2, 1.2, i ? 0xffe874 : MO1, 0); }
}
static void draw_all(const Pose *P)
{
    Skel s; skel(P, &s);
    draw_arm(P, &s, 0); draw_leg(P, &s, 0); draw_torso(P, &s); draw_leg(P, &s, 1); draw_head(P, &s); draw_arm(P, &s, 1);
    if (JUMP) s.hc = jump_head(P);
    if (P->heart && ONLY < 0) {
        V h = vadd(s.hc, (V){ 1, 0 }, 24 + 0); h.y = s.hc.y - 30 - 3 * (P->heart - 1);
        fillc(0xff3a6a);
        CGContextBeginPath(C); CGContextMoveToPoint(C, h.x, h.y + 6); CGContextAddCurveToPoint(C, h.x - 10, h.y - 1, h.x - 5, h.y - 8, h.x, h.y - 3);
        CGContextAddCurveToPoint(C, h.x + 5, h.y - 8, h.x + 10, h.y - 1, h.x, h.y + 6); fillc(0xff5a8a); CGContextFillPath(C);
    }
}
static void joints(const Pose *P, double J[J_COUNT][2])
{
    Skel s; skel(P, &s);
    V v[J_COUNT] = { s.hc, s.neck, P->hip, s.el[0], s.wr[0], s.el[1], s.wr[1], s.knee[0], s.ank[0], s.knee[1], s.ank[1] };
    if (BALL) for (int i = 0; i < J_COUNT; i++) v[i] = P->hip;
    if (JUMP) { V b = { P->hip.x - sin(P->lean) * 28, P->hip.y - cos(P->lean) * 28 }; for (int i = 0; i < J_COUNT; i++) v[i] = b; v[J_H] = jump_head(P); }
    double c = cos(P->rot), sn = sin(P->rot);
    for (int i = 0; i < J_COUNT; i++) {
        double dx = v[i].x - 60, dy = v[i].y - P->pivy;
        J[i][0] = 60 + dx * c - dy * sn; J[i][1] = P->pivy + dx * sn + dy * c;
    }
}

/* ---------------------------------------------------------------- pose list */
static const double ANK_Y = GH - 4 - 5.0 - 0;      /* feet rest at the same line as the others (ground 146, shoe is 4 thick) */
static void base_stand(Pose *p)
{
    memset(p, 0, sizeof *p);
    p->hip = (V){ 60, 100.2 }; p->lean = D2R(-1.5); p->pivy = 28;
    p->arm[0][0] = D2R(9); p->arm[0][1] = D2R(11); p->arm[1][0] = D2R(-8); p->arm[1][1] = D2R(-5);
    p->leg_ik[0] = p->leg_ik[1] = 1; p->ank[0] = (V){ 51.5, ANK_Y }; p->ank[1] = (V){ 68.5, ANK_Y };
}
static void any_pose(int f, Pose *p)
{
    base_stand(p);
    if (f == F_IDLE2) p->hip.y += 0.8;
    if (f >= F_WALK0 && f <= F_WALK5) {
        double ph = (f - F_WALK0) / 6.0, stride = 15.0;
        for (int i = 0; i < 2; i++) {
            double q = fmod(ph + (i ? 0.5 : 0.0), 1.0), base = i ? 67 : 53;
            if (q < 0.5) { double t = q / 0.5; p->ank[i] = (V){ base - stride / 2 + stride * t, ANK_Y }; p->foot[i] = 0; }
            else { double t = (q - 0.5) / 0.5; p->ank[i] = (V){ base + stride / 2 - stride * (0.5 - 0.5 * cos(M_PI * t)), ANK_Y - 5 * sin(M_PI * t) }; p->foot[i] = D2R(-18) * sin(M_PI * t); }
        }
        double sw = sin(2 * M_PI * ph);
        p->hip.y += 1.0 - 1.4 * fabs(cos(2 * M_PI * ph)); p->lean = D2R(-4);
        p->arm[0][0] = D2R(-18 * sw + 4); p->arm[0][1] = D2R(-8 * sw + 24); p->arm[1][0] = D2R(18 * sw + 2); p->arm[1][1] = D2R(18 * sw + 26);
    }
    if (f == F_SIT || f == F_SIT_BLINK || f == F_SLEEP) {
        p->hip = (V){ 72, 135.5 }; p->lean = D2R(5); p->hdy = 0.5;
        p->arm[0][0] = D2R(40); p->arm[0][1] = D2R(70); p->arm[1][0] = D2R(34); p->arm[1][1] = D2R(60);
        for (int i = 0; i < 2; i++) { p->leg_ik[i] = 0; p->th[i] = D2R(i ? 80 : 84); p->sh[i] = D2R(i ? 84 : 88); p->foot[i] = D2R(78); }
        if (f == F_SLEEP) { p->htilt = D2R(14); p->hdy = 3; p->expr = 4; p->lean = D2R(8); }
    }
    if (f == F_FALL0 || f == F_FALL1) {
        int k = f == F_FALL1; double a = k ? -1 : 1;
        p->hip = (V){ 60, 106 }; p->lean = D2R(3); p->expr = 1;
        p->arm[0][0] = D2R(-160 - 12 * a); p->arm[0][1] = D2R(-170 - 16 * a); p->arm[1][0] = D2R(-150 + 12 * a); p->arm[1][1] = D2R(-165 + 14 * a);
        for (int i = 0; i < 2; i++) { p->leg_ik[i] = 0; p->th[i] = D2R(i ? 28 - 10 * a : 46 + 10 * a); p->sh[i] = D2R(i ? -10 + 12 * a : 18 - 12 * a); p->foot[i] = D2R(i ? 40 : 20); }
    }
    if (f == F_POP) {
        p->hip = (V){ 60, 102 }; p->lean = D2R(-3); p->expr = 1;
        p->arm[0][0] = D2R(-160); p->arm[0][1] = D2R(-172); p->arm[1][0] = D2R(-130); p->arm[1][1] = D2R(-160);
        for (int i = 0; i < 2; i++) { p->leg_ik[i] = 0; p->th[i] = D2R(i ? 14 : 24); p->sh[i] = D2R(i ? -6 : 4); p->foot[i] = D2R(30); }
    }
    if (f == F_LAND) {
        p->hip = (V){ 60, 108 }; p->lean = D2R(14); p->expr = 2; p->hdy = 2;
        p->arm[0][0] = D2R(-70); p->arm[0][1] = D2R(-52); p->arm[1][0] = D2R(60); p->arm[1][1] = D2R(70);
        p->ank[0] = (V){ 50, ANK_Y }; p->ank[1] = (V){ 68, ANK_Y };
    }
    if (f >= F_DANGLE0 && f <= F_DANGLE4) {
        static const double ang[5] = { 15, 7.5, 0, -7.5, -15 };
        double a = ang[f - F_DANGLE0], k = a / 15;
        p->hip = (V){ 60, 100 }; p->lean = 0; p->expr = 3; p->rot = D2R(a); p->pivy = 28;
        p->arm[0][0] = D2R(8 + 8 * k); p->arm[0][1] = D2R(14 + 6 * k); p->arm[1][0] = D2R(2 + 8 * k); p->arm[1][1] = D2R(10 + 6 * k);
        for (int i = 0; i < 2; i++) { p->leg_ik[i] = 0; p->th[i] = D2R(-4 + 14 * k + (i ? 6 : 0)); p->sh[i] = D2R(2 + 12 * k); p->foot[i] = D2R(55); }
    }
    if (f == F_WAVE0 || f == F_WAVE1) {
        double s = f == F_WAVE0 ? 1 : -1;
        p->arm[1][0] = D2R(-150); p->arm[1][1] = D2R(-175 + 22 * s);
    }
    if (f == F_SURPRISED) {
        p->hip.y -= 1; p->expr = 1; p->lean = D2R(-6);
        p->arm[0][0] = D2R(-78); p->arm[0][1] = D2R(-92); p->arm[1][0] = D2R(70); p->arm[1][1] = D2R(80);
    }
    if (f == F_PET0 || f == F_PET1) {
        int k = f == F_PET1; p->expr = 5; p->htilt = D2R(k ? 2 : 6); p->heart = 1 + k; p->hip.y += 0.4 * k;
        p->arm[0][0] = D2R(-8); p->arm[0][1] = D2R(14); p->arm[1][0] = D2R(26); p->arm[1][1] = D2R(60);
    }
    if (f == F_STAND_BLINK || f == F_SIT_BLINK) p->expr = 6;
}
static void frame_pose(int f, Pose *p)
{
    any_pose(f, p);
    int sits = f == F_SIT || f == F_SIT_BLINK || f == F_SLEEP, calm = f <= F_SLEEP || f >= F_WAVE0;
    if (BALL) {                                         /* floats; only the face and the height change */
        double w = f >= F_WALK0 && f <= F_WALK5 ? (f - F_WALK0) / 6.0 * 2 * M_PI : 0;
        p->hip = (V){ 60, 96 + (f == F_IDLE2 ? 1.5 : 0) + 2.4 * sin(w) + (sits ? 14 : f == F_LAND ? 9 : 0) }; p->lean = 0; p->hdy = 0; p->pivy = 28;
        p->htilt = f >= F_WALK0 && f <= F_WALK5 ? D2R(5) : f == F_SLEEP ? D2R(10) : f == F_WAVE0 ? D2R(13) : f == F_WAVE1 ? D2R(-13) : 0;
        return;
    }
    if (JUMP) {                                         /* every step is a little hop: down, off, up, down */
        static const double UP[6] = { 0, 4, 9, 10, 5, 0 }, ST[6] = { -0.13, 0.10, 0.05, 0.0, 0.05, -0.10 };
        int w = f - F_WALK0; memset(p->th, 0, sizeof p->th); p->hdy = 0; p->pivy = 64; p->htilt = 0; p->lean = 0; p->hip = (V){ 60, 143 };
        if (w >= 0 && w < 6) { p->hip.y -= UP[w]; p->th[0] = ST[w]; p->lean = D2R(4); p->htilt = D2R(w < 3 ? 3 : -5); }
        if (f == F_IDLE2) p->th[0] = -0.03;
        if (sits) { p->th[0] = -0.16; if (f == F_SLEEP) { p->th[0] = -0.2; p->htilt = D2R(24); } }
        if (f == F_LAND) p->th[0] = -0.28;
        if (f == F_POP || f == F_SURPRISED) p->th[0] = 0.12;
        if (f == F_FALL0 || f == F_FALL1) { p->th[0] = LAYERS ? 0 : 0.07; p->htilt = LAYERS ? 0 : D2R(f == F_FALL1 ? -7 : 7); }
        if (f == F_WAVE0 || f == F_WAVE1) { p->lean = D2R(f == F_WAVE0 ? 7 : -7); p->htilt = p->lean; }
        if (f == F_PET0 || f == F_PET1) { p->htilt = D2R(f == F_PET1 ? 5 : 12); p->th[0] = f == F_PET1 ? -0.05 : -0.02; }
        if (f >= F_DANGLE0 && f <= F_DANGLE4) p->th[0] = 0.04;
        return;
    }
    if (MON) {
        if (!sits) p->hip.y -= 21;
        if (calm && !LAYERS) { p->lean += D2R(sits ? 18 : 17); p->htilt -= D2R(sits ? 12 : 10); }                     /* stoops, and looks at you from below */
        if (f == F_SURPRISED) { p->arm[0][0] = D2R(-58); p->arm[0][1] = D2R(-104); p->arm[1][0] = D2R(52); p->arm[1][1] = D2R(100); }
        for (int i = 0; i < 2; i++) if (fabs(p->arm[i][0]) > D2R(100)) { double d = p->arm[i][0] < 0 ? -1 : 1, q = p->arm[i][1] - p->arm[i][0]; p->arm[i][0] = d * D2R(112); p->arm[i][1] = d * D2R(146) + q * 0.3; }      /* (or its hands would be over the top) */
        if (f <= F_IDLE2) { p->arm[0][0] = D2R(20); p->arm[0][1] = D2R(6); p->arm[1][0] = D2R(-10); p->arm[1][1] = D2R(14); }
    } else if (calm && !LAYERS) { p->arm[0][0] = D2R(24); p->arm[0][1] = D2R(RED ? 96 : 128); }          /* holds it out in front of him */
    if (LAYERS && f == F_STAND) { p->lean = 0; p->arm[0][0] = p->arm[0][1] = p->arm[1][0] = p->arm[1][1] = 0; }
}

/* ---------------------------------------------------------------- output */
static uint32_t *render(const Pose *P, int only, int mirror)
{
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef c = CGBitmapContextCreate(NULL, PW_, PH_, 8, PW_ * 4, cs, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
    CGColorSpaceRelease(cs);
    C = c; ONLY = only; FLIP = mirror;
    CGContextSetShouldAntialias(c, true); CGContextSetAllowsAntialiasing(c, true);
    CGContextTranslateCTM(c, 0, PH_); CGContextScaleCTM(c, SS, -SS);
    if (P->rot) { CGContextTranslateCTM(c, 60, P->pivy); CGContextRotateCTM(c, P->rot); CGContextTranslateCTM(c, -60, -P->pivy); }
    draw_all(P);
    uint32_t *out = (uint32_t *)malloc((size_t)PW_ * PH_ * 4);
    memcpy(out, CGBitmapContextGetData(c), (size_t)PW_ * PH_ * 4);
    CGContextRelease(c);
    if (mirror) for (int y = 0; y < PH_; y++) for (int x = 0; x < PW_ / 2; x++) { uint32_t t = out[y * PW_ + x]; out[y * PW_ + x] = out[y * PW_ + PW_ - 1 - x]; out[y * PW_ + PW_ - 1 - x] = t; }
    return out;
}
static void halo(uint32_t *im)
{
    int n = PW_ * PH_;
    float *a = calloc(n, sizeof(float)), *b = calloc(n, sizeof(float));
    for (int i = 0; i < n; i++) a[i] = (im[i] >> 24) / 255.0f;
    for (int y = 0; y < PH_; y++) for (int x = 0; x < PW_; x++) { float m = 0; for (int d = -2; d <= 2; d++) { int xx = x + d; if (xx >= 0 && xx < PW_ && a[y * PW_ + xx] > m) m = a[y * PW_ + xx]; } b[y * PW_ + x] = m; }
    for (int y = 0; y < PH_; y++) for (int x = 0; x < PW_; x++) { float m = 0; for (int d = -2; d <= 2; d++) { int yy = y + d; if (yy >= 0 && yy < PH_ && b[yy * PW_ + x] > m) m = b[yy * PW_ + x]; } a[y * PW_ + x] = m; }
    for (int y = 0; y < PH_; y++) for (int x = 0; x < PW_; x++) {
        float sacc = 0; int k = 0;
        for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) { int xx = x + dx, yy = y + dy; if (xx >= 0 && xx < PW_ && yy >= 0 && yy < PH_) { sacc += a[yy * PW_ + xx]; k++; } }
        float ha = sacc / k * 0.42f; uint32_t o = im[y * PW_ + x]; float ia = 1.0f - (o >> 24) / 255.0f; if (ia <= 0) continue;
        unsigned A = (o >> 24) + (unsigned)(ha * ia * 255 + 0.5f), R = ((o >> 16) & 255) + (unsigned)(236 * ha * ia + 0.5f);
        unsigned G = ((o >> 8) & 255) + (unsigned)(222 * ha * ia + 0.5f), B = (o & 255) + (unsigned)(206 * ha * ia + 0.5f);
        im[y * PW_ + x] = ((A > 255 ? 255 : A) << 24) | ((R > 255 ? 255 : R) << 16) | ((G > 255 ? 255 : G) << 8) | (B > 255 ? 255 : B);
    }
    free(a); free(b);
}
static uint32_t *W_; static int NW, CAP;
static int store(const uint32_t *im)
{
    int n = PW_ * PH_, start = NW;
    if (NW + n * 2 + 16 > CAP) { CAP = (NW + n * 2 + 16) * 2; W_ = realloc(W_, (size_t)CAP * 4); }
    int i = 0, lit = -1;
    while (i < n) {
        int j = i; while (j < n && im[j] == im[i]) j++;
        if (j - i >= 3) { lit = -1; W_[NW++] = (uint32_t)(j - i); W_[NW++] = im[i]; i = j; }
        else { if (lit < 0) { lit = NW; W_[NW++] = 0x80000000u; } for (int k = i; k < j; k++) { W_[NW++] = im[k]; W_[lit]++; } i = j; }
    }
    return start;
}
static short S10(double v) { return (short)lround(v * 10); }
#include "fit_pose.h"
int main(int argc, char **argv)
{
    @autoreleasepool {
        if (argc < 2) return 1;
        static int off[2][FCOUNT]; static short head[2][FCOUNT][2], jt[2][FCOUNT][J_COUNT][2];
        static int loff[6][P_COUNT]; static short lj[6][5][2];
        uint32_t *sheet = NULL; int cols = 13;
        if (argc > 2) sheet = calloc((size_t)PW_ * cols * PH_ * 4, 4);
        for (int fi = 0; fi < 2; fi++)
            for (int f = 0; f < FCOUNT; f++) {
                Pose P; frame_pose(f, &P); fit_pose(f, &P);
                uint32_t *im = render(&P, -1, fi); halo(im); off[fi][f] = store(im);
                if (sheet) for (int y = 0; y < PH_; y++) for (int x = 0; x < PW_; x++) { uint32_t v = im[y * PW_ + x]; if (v >> 24) sheet[(size_t)(((fi * 2 + f / cols) * PH_ + y) * PW_ * cols) + (f % cols) * PW_ + x] = v; }
                free(im);
                double J[J_COUNT][2]; joints(&P, J);
                for (int k = 0; k < J_COUNT; k++) { double x = fi ? GW - J[k][0] : J[k][0]; jt[fi][f][k][0] = S10(x); jt[fi][f][k][1] = S10(J[k][1]); }
                head[fi][f][0] = jt[fi][f][J_H][0]; head[fi][f][1] = jt[fi][f][J_H][1];
            }
        /* ragdoll parts for the falling, sitting and standing layouts */
        static const int rowpose[3] = { F_FALL0, F_SIT, F_STAND };
        LAYERS = 1;
        for (int row = 0; row < 3; row++) for (int fi = 0; fi < 2; fi++) {
            Pose P; frame_pose(rowpose[row], &P); fit_pose(rowpose[row], &P); Skel s; skel(&P, &s);
            for (int l = 0; l < P_COUNT; l++) { uint32_t *im = render(&P, l, fi); loff[row * 2 + fi][l] = store(im); free(im); }
            V pts[5] = { s.neck, s.sh[0], s.sh[1], s.hipj[0], s.hipj[1] }; if (ONE) for (int j = 0; j < 5; j++) pts[j] = (V){ P.hip.x, P.hip.y - (JUMP ? 28 : 0) };
            for (int j = 0; j < 5; j++) { double x = fi ? GW - pts[j].x : pts[j].x; lj[row * 2 + fi][j][0] = S10(x); lj[row * 2 + fi][j][1] = S10(pts[j].y); }
        }
        FILE *o = fopen(argv[1], "w");
        fprintf(o, "/* generated by tools/more_render.m: frames, ragdoll parts and joint tables (run-length words, like frames_z.c) */\n#pragma once\n");
        fprintf(o, "static const uint32_t %s_W[%d] = {", NAME, NW);
        for (int i = 0; i < NW; i++) fprintf(o, "%s0x%x,", i % 14 ? "" : "\n", W_[i]);
        fprintf(o, "\n};\nstatic const FrameSet %s_FS = {\n  .words = %d,\n  .off = {", NAME, NW);
        for (int fi = 0; fi < 2; fi++) { fprintf(o, "{"); for (int f = 0; f < FCOUNT; f++) fprintf(o, "%d,", off[fi][f]); fprintf(o, "},"); }
        fprintf(o, "},\n  .head = {");
        for (int fi = 0; fi < 2; fi++) { fprintf(o, "{"); for (int f = 0; f < FCOUNT; f++) fprintf(o, "{%d,%d},", head[fi][f][0], head[fi][f][1]); fprintf(o, "},"); }
        fprintf(o, "},\n  .grab_y10 = %d, .head_r10 = %d, .head_top10 = %d, .half_w = 20,\n  .joint = {", BALL ? 960 : JUMP ? 620 : 310, BALL ? 290 : JUMP ? 220 : MON ? 130 : 150, BALL ? 660 : JUMP ? 410 : 150);
        for (int fi = 0; fi < 2; fi++) { fprintf(o, "{"); for (int f = 0; f < FCOUNT; f++) { fprintf(o, "{"); for (int k = 0; k < J_COUNT; k++) fprintf(o, "{%d,%d},", jt[fi][f][k][0], jt[fi][f][k][1]); fprintf(o, "},"); } fprintf(o, "},"); }
        fprintf(o, "},\n  .loff = {");
        for (int r = 0; r < 6; r++) { fprintf(o, "{"); for (int l = 0; l < P_COUNT; l++) fprintf(o, "%d,", loff[r][l]); fprintf(o, "},"); }
        fprintf(o, "},\n  .ljoint = {");
        for (int r = 0; r < 6; r++) { fprintf(o, "{"); for (int j = 0; j < 5; j++) fprintf(o, "{%d,%d},", lj[r][j][0], lj[r][j][1]); fprintf(o, "},"); }
        fprintf(o, "},\n  .rigid = %d, .acc_r10 = %d, .acc_top10 = %d, .acc_eye10 = 0,\n};\n", ONE, BALL ? 290 : JUMP ? 215 : 130, BALL ? 290 : JUMP ? 215 : MON ? 150 : 155);
        fclose(o);
        fprintf(stderr, "%d words\n", NW);
        if (sheet) {
            CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
            CGContextRef c = CGBitmapContextCreate(NULL, PW_ * cols, PH_ * 4, 8, PW_ * cols * 4, cs, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
            CGContextSetRGBFillColor(c, 0.25, 0.3, 0.4, 1); CGContextFillRect(c, CGRectMake(0, 0, PW_ * cols, PH_ * 4));
            CGDataProviderRef dp = CGDataProviderCreateWithData(NULL, sheet, (size_t)PW_ * cols * PH_ * 4 * 4, NULL);
            CGImageRef im = CGImageCreate(PW_ * cols, PH_ * 4, 8, 32, PW_ * cols * 4, cs, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little, dp, NULL, false, kCGRenderingIntentDefault);
            CGContextDrawImage(c, CGRectMake(0, 0, PW_ * cols, PH_ * 4), im);
            CGImageRef out = CGBitmapContextCreateImage(c);
            NSBitmapImageRep *rep = [[NSBitmapImageRep alloc] initWithCGImage:out];
            [[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:@(argv[2]) atomically:YES];
        }
    }
    return 0;
}
