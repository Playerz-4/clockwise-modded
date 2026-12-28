/* gabrielle_render: draws Gabrielle from the owner's painting: long rabbit ears leaning back, a great sweep of purple hair down one side,
   an unimpressed look, a dusky top with pearly sleeves, a pleated skirt, pale pink stockings and strapped shoes.
   Same skeleton, poses and output as the other tools/_render.m files; writes src/gabrielle_data.h.
     clang -fobjc-arc -framework Cocoa tools/gabrielle_render.m -o /tmp/gabrielle_render && /tmp/gabrielle_render src/gabrielle_data.h [sheet.png] */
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
#define C_OUT   0x1c0f2a
#define C_SKIN  0xb0704f
#define C_SKIN2 0x8a4a34
#define C_HAIR  0x7d3f8f
#define C_HAIR2 0x4a2f6c
#define C_HAIR3 0xb45cba
#define C_EAR   0xd0bfe2
#define C_EAR2  0x8680b0
#define C_TOP   0x5e4a78
#define C_TOP2  0x4b3a63
#define C_TOP3  0x7a5f92
#define C_SLV   0xb5a8d4
#define C_SLV2  0x9488ba
#define C_SLV3  0xc4d4e2
#define C_SLV4  0xc48cc4
#define C_SKRT  0x67377e
#define C_SKRT2 0x4a2664
#define C_SOCK  0xd6a0cb
#define C_SOCK2 0xb383ae
#define C_SOCK3 0xecc4e2
#define C_SHOE  0x2d1146
#define C_SHOE3 0x5a3a7c
static const double OL = 1.0;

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
static int sitting(const Pose *P) { return !P->leg_ik[0] && P->th[0] > 1.3; }
typedef struct { V neck, sh[2], el[2], wr[2], glove[2], hipj[2], knee[2], ank[2], hc; double hang; V axis, perp; } Skel;
static const double TORSO = 33, UARM = 14.5, FARM = 12.5, THIGH = 21.6, SHIN = 21.6, HK = 1.0;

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
    s->sh[0] = vadd(base, s->perp, -10); s->sh[1] = vadd(base, s->perp, 10.8);
    for (int i = 0; i < 2; i++) {
        s->el[i] = vadd(s->sh[i], dirv(p->arm[i][0]), UARM);
        s->wr[i] = vadd(s->el[i], dirv(p->arm[i][1]), FARM);
        s->glove[i] = vadd(s->wr[i], dirv(p->arm[i][1]), 4.5);
    }
    s->hipj[0] = vadd(p->hip, s->perp, -5); s->hipj[1] = vadd(p->hip, s->perp, 5.4);
    for (int i = 0; i < 2; i++) {
        if (p->leg_ik[i]) { ik(s->hipj[i], p->ank[i], &s->knee[i]); s->ank[i] = p->ank[i]; }
        else { s->knee[i] = vadd(s->hipj[i], dirv(p->th[i]), THIGH); s->ank[i] = vadd(s->knee[i], dirv(p->sh[i]), SHIN); }
    }
    s->hang = p->lean + p->htilt;
    s->hc = (V){ s->neck.x - sin(s->hang) * 13.5, s->neck.y - cos(s->hang) * 13.5 + p->hdy };
}
/* head-local (x right, y down, front = -x) -> world */
static V HL(const Skel *s, double lx, double ly) { lx *= HK; ly *= HK; double c = cos(s->hang), sn = sin(s->hang); V r = { s->hc.x + c * lx + sn * ly, s->hc.y - sn * lx + c * ly }; return r; }

/* ---------------------------------------------------------------- parts */

static CGMutablePathRef PT;
static void m(double x, double y) { PT = CGPathCreateMutable(); CGPathMoveToPoint(PT, NULL, x, y); }
static void l(double x, double y) { CGPathAddLineToPoint(PT, NULL, x, y); }
static void q(double cx, double cy, double x, double y) { CGPathAddQuadCurveToPoint(PT, NULL, cx, cy, x, y); }
static void shape(uint32_t col, double w)           /* outlined, then forgotten */
{
    CGPathCloseSubpath(PT); CGContextSetLineJoin(C, kCGLineJoinRound); CGContextSetLineWidth(C, 2 * w); strokec(C_OUT);
    CGContextAddPath(C, PT); CGContextStrokePath(C); CGContextAddPath(C, PT); fillc(col); CGContextFillPath(C); CGPathRelease(PT);
}
static void oval(double x, double y, double rx, double ry, uint32_t col, double w)
{
    CGRect r = CGRectMake(x - rx, y - ry, 2 * rx, 2 * ry);
    if (w > 0) { CGContextSetLineWidth(C, 2 * w); strokec(C_OUT); CGContextStrokeEllipseInRect(C, r); }
    fillc(col); CGContextFillEllipseInRect(C, r);
}
static void ink(double x0, double y0, double cx, double cy, double x1, double y1, double w)
{
    CGContextBeginPath(C); CGContextMoveToPoint(C, x0, y0); CGContextAddQuadCurveToPoint(C, cx, cy, x1, y1);
    CGContextSetLineCap(C, kCGLineCapRound); CGContextSetLineWidth(C, w); strokec(C_OUT); CGContextStrokePath(C);
}
static void clipped(uint32_t col) { CGContextAddPath(C, PT); fillc(col); CGContextFillPath(C); CGPathRelease(PT); }   /* no outline */
static void wave(double x0, double y0, double cx, double cy, double x1, double y1, double w, uint32_t col)
{ CGContextBeginPath(C); CGContextMoveToPoint(C, x0, y0); CGContextAddQuadCurveToPoint(C, cx, cy, x1, y1); CGContextSetLineCap(C, kCGLineCapRound); CGContextSetLineWidth(C, w); strokec(col); CGContextStrokePath(C); }
static void in_head(const Skel *s) { CGContextSaveGState(C); CGContextTranslateCTM(C, s->hc.x, s->hc.y); CGContextRotateCTM(C, -s->hang); }
static void in_body(const Pose *P) { CGContextSaveGState(C); CGContextTranslateCTM(C, P->hip.x, P->hip.y); CGContextRotateCTM(C, -P->lean); }
/* a bent limb: a then b then c, one smooth tube; outline first, then colour */
static void tube(V a, V b, V c, double w, uint32_t col, double ol)
{
    CGContextSetLineJoin(C, kCGLineJoinRound); CGContextSetLineCap(C, kCGLineCapButt);
    for (int pass = 0; pass < 2; pass++) { CGContextBeginPath(C); CGContextMoveToPoint(C, a.x, a.y); CGContextAddLineToPoint(C, b.x, b.y); CGContextAddLineToPoint(C, c.x, c.y); CGContextSetLineWidth(C, w + (pass ? 0 : 2 * ol)); strokec(pass ? col : C_OUT); CGContextStrokePath(C); }
}
static V mix(V a, V b, double t) { V r = { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t }; return r; }
static void draw_back(const Pose *P, const Skel *s)              /* the long hair behind, on the body's layer */
{
    if (ONLY >= 0 && ONLY != P_TORSO) return;
    in_head(s); double k = sitting(P) ? 0.72 : 1;
    m(-9, -9); q(-13, 6, -11, 16); q(-13, 21, -17, 25); q(-11, 25, -7, 20); l(6, 22); q(12, 40 * k, 13, 56 * k); q(17, 62 * k, 23, 58.6 * k); q(20, 56 * k, 20.6, 52 * k); q(23.6, 53.6 * k, 26.4, 51.4 * k); q(23, 48.6 * k, 24.4, 44 * k); q(29, 33 * k, 23, 22); q(15, 11, 13.4, -2); q(11, -11, 0, -12); shape(C_HAIR, OL);
    m(14, 34 * k); q(20, 37 * k, 25.2, 38 * k); q(22.6, 45 * k, 23, 48 * k); q(20.4, 50 * k, 20, 55 * k); q(16, 59 * k, 13.4, 55 * k); q(13, 44 * k, 14, 34 * k); clipped(C_HAIR2);
    wave(11, 10, 19, 24, 20, 36 * k, 1.1, C_HAIR2); wave(8, 14, 13.6, 28, 14.6, 46 * k, 1.1, C_HAIR2); wave(13, 4, 20, 18, 23, 28 * k, 1.1, C_HAIR3); wave(-9, 12, -10.6, 18, -13.6, 22.6, 0.9, C_HAIR2);
    CGContextRestoreGState(C);
}
static void ear(double x, double y, double a, double len)
{
    CGContextSaveGState(C); CGContextTranslateCTM(C, x, y); CGContextRotateCTM(C, D2R(a));
    m(-3, 4); q(-5.6, -len * 0.5, -2, -len); q(0, -len - 2.6, 2.2, -len); q(5.6, -len * 0.5, 3, 4); shape(C_EAR, OL);
    m(-1.6, 2); q(-3, -len * 0.5, -1, -len + 2.6); q(0.2, -len + 1, 1, -len + 3); q(1.8, -len * 0.45, 1, 2); clipped(C_EAR2);
    wave(2.6, -len * 0.3, 3.2, -len * 0.55, 1.8, -len * 0.84, 0.9, 0xe8def2);
    CGContextRestoreGState(C);
}
static void draw_head(const Pose *P, const Skel *s)
{
    if (ONLY >= 0 && ONLY != P_HEAD) return;
    in_head(s); int e = P->expr;
    ear(-5.4, -10, -40, 29); ear(4, -11, -13, 30);
    /* face */
    m(-9.6, -5); q(-10.4, 5, -5.6, 9.6); q(-1.8, 12.6, 2, 9.8); q(8.6, 5, 8.8, -5); shape(C_SKIN, OL);
    m(3.6, 8.6); q(8.2, 4.6, 8.4, -4); l(5.8, -4); q(6.4, 4, 3.6, 8.6); clipped(C_SKIN2);
    for (int k = 0; k < 2; k++) {
        double d = k ? 1 : -1, x = k ? 3.4 : -5.6;
        if (e == 4 || e == 6) ink(x - 2.2, 1.4, x, 3.2, x + 2.2, 1.4, 1.15);
        else if (e == 5) { ink(x - 2.2, 2.4, x, -1.4, x + 2.2, 2.4, 1.2); CGContextSetAlpha(C, 0.55); oval(x + d * 0.8, 4.4, 2.2, 1.1, 0xe0607a, 0); CGContextSetAlpha(C, 1); }
        else {
            double r = e == 1 ? 1.15 : 1;
            oval(x, 1.4, 2.1, 2.5 * r, 0xffffff, 0); oval(x - 0.4, 1.7, 1.5, 2 * r, 0x4a2018, 0); oval(x - 0.4, 1.9, 0.7, 1.1 * r, 0x140808, 0); oval(x - 1, 0.7, 0.5, 0.6, 0xffffff, 0);
            if (e == 1) ink(x - 2.4, -1.4, x, -3, x + 2.4, -1.4, 1.1);
            else { m(x - 2.6, -1.8); l(x + 2.6, -1.8); l(x + 2.4, 0.2); l(x - 2.4, 0.2); clipped(C_SKIN); ink(x - 2.6, 0.3, x, -0.9, x + 2.6, 0.3, 1.25); }      /* heavy lids */
            ink(x - d * 2, -2.6, x, -2.8, x + d * 2.2, -1.9, 0.75);
        }
    }
    ink(-1.8, 4.8, -1.4, 5.2, -0.8, 4.9, 0.7);
    if (e == 1) oval(-1.4, 7.8, 1.3, 1.7, 0x5a1c24, 0.7);
    else if (e == 5) { ink(-3.2, 7.2, -2.2, 8.6, -1.2, 7.5, 0.95); ink(-1.2, 7.5, -0.2, 8.6, 0.8, 7.2, 0.95); }
    else ink(-3, 8.3, -1.4, 6.7, 0.4, 8.2, 1.0);
    /* the hair on top: a crown, side curtains and a ragged fringe */
    m(-10.4, 3); q(-13.8, -8, -8, -13); q(-1, -17, 6.6, -13.4); q(13.6, -9, 12.6, 3); q(12.4, 11, 14, 17.4); q(9.8, 14.6, 8.2, 10); q(7.6, 14.6, 5, 17); q(6.8, 8, 7.4, 1); l(5.6, -1.4); l(4.6, 0.6); q(3, -3, 0.6, -5); q(0.6, -2, -1.6, 0.8); q(-3, -2.4, -3.4, -5); q(-4.6, -2, -7.6, 0.6); q(-7.8, -1.6, -7.4, -3.4); q(-9, 0, -8.6, 6); q(-8.6, 12, -12.6, 17.6); q(-11.6, 11, -10.4, 3); shape(C_HAIR, OL);
    wave(-7, -10, -2, -14, 4, -11.6, 1.5, C_HAIR3); wave(-2, -9.4, -3, -7.4, -3.4, -5.8, 1.0, C_HAIR3); wave(1.4, -9.6, 1.6, -7.4, 3, -4.8, 1.0, C_HAIR3);
    wave(-0.8, -13, -4.4, -9, -6.6, -4, 0.9, C_HAIR2); wave(-0.4, -13, 3.6, -9.4, 6.4, -3, 0.9, C_HAIR2); wave(9.6, -6, 10.4, 3, 10.6, 11, 1.0, C_HAIR2); wave(-10.2, -4, -10.8, 4, -10.8, 11, 0.9, C_HAIR2); wave(11.4, -4, 11.4, 2, 11.6, 6, 0.9, C_HAIR3);
    CGContextRestoreGState(C);
}
static void draw_torso(const Pose *P, const Skel *s)
{
    if (ONLY >= 0 && ONLY != P_TORSO) return;
    in_body(P); int sit = sitting(P); double h = sit ? 6 : 13, lx = sit ? -19 : -15, rx = sit ? 12 : 15.4;
    m(-2.6, -39); l(2.6, -39); l(3.4, -31); l(-3.4, -31); shape(C_SKIN2, OL);
    /* pleated skirt */
    m(-9.8, -6); l(10.2, -6); q(13, 2, rx, h - 2); l(rx * 0.72, h + 0.6); l(rx * 0.45, h - 1); l(rx * 0.12, h + 1.4); l(lx * 0.2, h - 0.8); l(lx * 0.5, h + 1); l(lx * 0.76, h - 1); l(lx, h - 0.4); q(-12, 2, -9.8, -6); shape(C_SKRT, OL);
    m(-9.6, -5); l(-5.6, -5); l(lx * 0.5, h); l(lx * 0.76, h - 1.4); l(lx + 0.6, h - 1); q(-11.6, 2, -9.6, -5); clipped(C_SKRT2); m(1, -5); l(4, -5); l(rx * 0.45, h - 1.6); l(rx * 0.14, h + 0.6); clipped(C_SKRT2);
    ink(-2, -4, -2.6, 4, lx * 0.2, h - 1.4, 0.75); ink(4.2, -4, 5.4, 4, rx * 0.45, h - 1.6, 0.75); ink(7.4, -4, 9.4, 4, rx * 0.72, h - 0.6, 0.75); ink(-5.8, -4, -7, 4, lx * 0.5, h - 0.2, 0.75);
    /* the long soft top */
    m(-10, -33.6); q(-3.4, -31, 0, -30.6); q(3.6, -31, 10.6, -33.6); q(9, -18, 11, -2.6); q(0, -0.8, -10.6, -2.6); q(-8.6, -18, -10, -33.6); shape(C_TOP, OL);
    m(6.4, -31.8); l(10, -33); q(8.6, -18, 10.6, -3); l(7, -2.2); q(5.4, -18, 6.4, -31.8); clipped(C_TOP2);
    wave(-8.4, -26.4, 0, -25, 8.8, -26.4, 1.0, C_TOP3); wave(-6, -20, -7, -13, -6.4, -7, 1.2, C_TOP3); wave(-1, -14, 1.4, -10, 0, -6, 1.1, 0x6d4480); wave(-9, -5.4, 0, -3.8, 9.6, -5.4, 0.9, C_TOP2);
    CGContextRestoreGState(C);
}
static void draw_arm(const Pose *P, const Skel *s, int i)
{
    if (ONLY >= 0 && ONLY != P_ARMF + i) return;
    V u = dirv(P->arm[i][0]), f = dirv(P->arm[i][1]), pu = { u.y, -u.x }, pf = { f.y, -f.x }, sh = s->sh[i], el = s->el[i], w = s->wr[i];
    circle(vadd(w, f, 3.4), 3.1, i ? C_SKIN : C_SKIN2);
    for (int pass = 0; pass < 2; pass++) { double g = pass ? 0 : 2; uint32_t c = pass ? (i ? C_SLV : C_SLV2) : C_OUT; line(sh, el, 8.6 + g, c); line(el, vadd(w, f, -2.6), 9.8 + g, c); }          /* full sleeve, gathered at the wrist */
    line(vadd(vadd(w, f, 1), pf, -2.4), vadd(vadd(w, f, 1), pf, 2.4), 3.4, C_OUT); line(vadd(vadd(w, f, 1), pf, -2.3), vadd(vadd(w, f, 1), pf, 2.3), 1.8, i ? C_SLV : C_SLV2);
    if (i) { line(vadd(vadd(sh, u, 1), pu, -1.6), vadd(vadd(sh, u, 7), pu, -1.2), 2.6, C_SLV3); line(vadd(vadd(el, f, 1), pf, 1.6), vadd(vadd(el, f, 4), pf, -1.4), 2.4, C_SLV4); line(vadd(vadd(el, f, 5.6), pf, 1.6), vadd(vadd(el, f, 7.6), pf, -1.2), 2.2, C_SLV3); }
    else line(vadd(vadd(el, f, 1), pf, 1), vadd(vadd(el, f, 6), pf, 1), 2.2, C_SLV);
}
static void draw_leg(const Pose *P, const Skel *s, int i)
{
    if (ONLY >= 0 && ONLY != P_LEGF + i) return;
    V a = s->hipj[i], k = s->knee[i], n = s->ank[i]; double f = P->foot[i];
    if (!P->leg_ik[i]) f = atan2(n.y - k.y, n.x - k.x) - M_PI / 2 + D2R(24);
    uint32_t c = i ? C_SOCK : C_SOCK2; V d = { k.x - a.x, k.y - a.y }; double L = hypot(d.x, d.y); V p1 = { d.y / L, -d.x / L }, e = { n.x - k.x, n.y - k.y }; double M = hypot(e.x, e.y); V p2 = { e.y / M, -e.x / M };
    V t0 = mix(a, k, 0.72), t1 = mix(a, k, 0.74), t2 = mix(a, k, 0.84);
    if (ONLY >= 0) { V h = { k.x - a.x, k.y - a.y }; double g = hypot(h.x, h.y); h.x /= g; h.y /= g; a = vadd(a, h, 13.4); }     /* a loose leg is laid over the body: start it below the hem */
    tube(a, mix(a, t0, 0.5), t2, 7.8, i ? C_SKIN : C_SKIN2, OL);
    CGContextSaveGState(C); CGContextTranslateCTM(C, n.x, n.y); CGContextRotateCTM(C, f);
    m(-3, -5.4); l(4.2, -5.6); q(4.8, 0, 5, 4.6); q(0, 5.4, -8.6, 5.2); q(-10.4, 1.4, -4, -0.8); shape(C_SHOE, OL); CGContextRestoreGState(C);
    tube(t0, k, n, 8, c, OL);
    line(vadd(t1, p1, -3.8), vadd(t1, p1, 3.8), 1.0, C_OUT);
    line(vadd(t2, p1, 1.4), vadd(mix(k, a, 0.02), p1, 1.4), 2.4, i ? C_SOCK3 : C_SOCK); line(vadd(mix(k, n, 0.2), p2, 1.2), vadd(mix(k, n, 0.62), p2, 1.2), 2.2, i ? C_SOCK3 : C_SOCK); line(vadd(mix(k, n, 0.05), p2, -2.6), vadd(mix(k, n, 0.7), p2, -2.6), 1.6, i ? C_SOCK2 : 0x95698f);
    /* the shoe's front, with the strap and a peek of stocking */
    CGContextSaveGState(C); CGContextTranslateCTM(C, n.x, n.y); CGContextRotateCTM(C, f);
    m(-3.9, -1); q(0, 1.4, 4, -1); l(4.9, 4.5); q(0, 5.2, -8.4, 5); q(-9.8, 1.6, -3.9, -1); clipped(C_SHOE); wave(-4, -3.2, 0, -1.6, 4.2, -3.6, 1.7, C_SHOE); wave(-7.4, 2.4, -5.4, 0.8, -3.4, 0.8, 0.9, C_SHOE3);
    CGContextRestoreGState(C);
}
static void draw_all(const Pose *P)
{
    Skel s; skel(P, &s);
    draw_back(P, &s); draw_arm(P, &s, 0); draw_leg(P, &s, 0); draw_leg(P, &s, 1); draw_torso(P, &s); draw_head(P, &s); draw_arm(P, &s, 1);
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
    double c = cos(P->rot), sn = sin(P->rot);
    for (int i = 0; i < J_COUNT; i++) {
        double dx = v[i].x - 60, dy = v[i].y - P->pivy;
        J[i][0] = 60 + dx * c - dy * sn; J[i][1] = P->pivy + dx * sn + dy * c;
    }
}

/* ---------------------------------------------------------------- pose list */
static const double ANK_Y = 140.6;      /* feet rest at the same line as the others (ground 146, shoe is 4 thick) */
static void base_stand(Pose *p)
{
    memset(p, 0, sizeof *p);
    p->hip = (V){ 60, 98.4 }; p->lean = D2R(-1.5); p->pivy = 28;
    p->arm[0][0] = D2R(9); p->arm[0][1] = D2R(11); p->arm[1][0] = D2R(-8); p->arm[1][1] = D2R(-5);
    p->leg_ik[0] = p->leg_ik[1] = 1; p->ank[0] = (V){ 53, ANK_Y }; p->ank[1] = (V){ 67, ANK_Y };
}
static void frame_pose(int f, Pose *p)
{
    base_stand(p);
    if (f == F_IDLE2) p->hip.y += 0.8;
    if (f >= F_WALK0 && f <= F_WALK5) {
        double ph = (f - F_WALK0) / 6.0, stride = 13.0;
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
        for (int row = 0; row < 3; row++) for (int fi = 0; fi < 2; fi++) {
            Pose P; frame_pose(rowpose[row], &P); fit_pose(rowpose[row], &P); Skel s; skel(&P, &s);
            for (int l = 0; l < P_COUNT; l++) { uint32_t *im = render(&P, l, fi); loff[row * 2 + fi][l] = store(im); free(im); }
            V pts[5] = { s.neck, s.sh[0], s.sh[1], s.hipj[0], s.hipj[1] };
            for (int j = 0; j < 5; j++) { double x = fi ? GW - pts[j].x : pts[j].x; lj[row * 2 + fi][j][0] = S10(x); lj[row * 2 + fi][j][1] = S10(pts[j].y); }
        }
        FILE *o = fopen(argv[1], "w");
        fprintf(o, "/* generated by tools/gabrielle_render.m: Gabrielle's frames, ragdoll parts and joint tables (run-length words, like frames_z.c) */\n#pragma once\n");
        fprintf(o, "static const uint32_t GABRIELLE_W[%d] = {", NW);
        for (int i = 0; i < NW; i++) fprintf(o, "%s0x%x,", i % 14 ? "" : "\n", W_[i]);
        fprintf(o, "\n};\nstatic const FrameSet GABRIELLE_FS = {\n  .words = %d,\n  .off = {", NW);
        for (int fi = 0; fi < 2; fi++) { fprintf(o, "{"); for (int f = 0; f < FCOUNT; f++) fprintf(o, "%d,", off[fi][f]); fprintf(o, "},"); }
        fprintf(o, "},\n  .head = {");
        for (int fi = 0; fi < 2; fi++) { fprintf(o, "{"); for (int f = 0; f < FCOUNT; f++) fprintf(o, "{%d,%d},", head[fi][f][0], head[fi][f][1]); fprintf(o, "},"); }
        fprintf(o, "},\n  .grab_y10 = 310, .head_r10 = 130, .head_top10 = 260, .half_w = 20,\n  .joint = {");
        for (int fi = 0; fi < 2; fi++) { fprintf(o, "{"); for (int f = 0; f < FCOUNT; f++) { fprintf(o, "{"); for (int k = 0; k < J_COUNT; k++) fprintf(o, "{%d,%d},", jt[fi][f][k][0], jt[fi][f][k][1]); fprintf(o, "},"); } fprintf(o, "},"); }
        fprintf(o, "},\n  .loff = {");
        for (int r = 0; r < 6; r++) { fprintf(o, "{"); for (int l = 0; l < P_COUNT; l++) fprintf(o, "%d,", loff[r][l]); fprintf(o, "},"); }
        fprintf(o, "},\n  .ljoint = {");
        for (int r = 0; r < 6; r++) { fprintf(o, "{"); for (int j = 0; j < 5; j++) fprintf(o, "{%d,%d},", lj[r][j][0], lj[r][j][1]); fprintf(o, "},"); }
        fprintf(o, "},\n  .rigid = 0, .acc_r10 = 122, .acc_top10 = 145, .acc_eye10 = 10,\n};\n");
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
