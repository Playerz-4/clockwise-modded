/* sarah_render: draws Sarah from the picture: huge black hair with pointed ends, half-closed eyes with pink slits, black marks under them, freckles and a smirk,
   a purple turtleneck with pink stripes, a brown belt with a yellow buckle, dark blue flared trousers and white shoes with dark toes.
   Same skeleton, poses and output as the other tools/_render.m files; writes src/sarah_data.h.
     sh tools/render.sh sarah   (Linux or Mac) */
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
#define C_OUT    0x16130f
#define C_SKIN   0xe2b391
#define C_SKIN2  0xc8957a
#define C_SUIT   0x4a4f49
#define C_SUIT2  0x363a36
#define C_PLATE  0xb8741f
#define C_PLATE2 0x8f5916
#define C_SLEEVE 0x2f2e30
#define C_SLEEVE2 0x232224
#define C_SCARF  0x12343a
#define C_GOLD   0xf0b429
#define C_GOLD2  0xa86c10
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
static const double TORSO = 35, UARM = 16, FARM = 14, THIGH = 20.5, SHIN = 20.5, HK = 1.1;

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
    s->sh[0] = vadd(base, s->perp, -9.6); s->sh[1] = vadd(base, s->perp, 10.4);
    for (int i = 0; i < 2; i++) {
        s->el[i] = vadd(s->sh[i], dirv(p->arm[i][0]), UARM);
        s->wr[i] = vadd(s->el[i], dirv(p->arm[i][1]), FARM);
        s->glove[i] = vadd(s->wr[i], dirv(p->arm[i][1]), 3.6);
    }
    s->hipj[0] = vadd(p->hip, s->perp, -4.6); s->hipj[1] = vadd(p->hip, s->perp, 5);
    for (int i = 0; i < 2; i++) {
        if (p->leg_ik[i]) { ik(s->hipj[i], p->ank[i], &s->knee[i]); s->ank[i] = p->ank[i]; }
        else { s->knee[i] = vadd(s->hipj[i], dirv(p->th[i]), THIGH); s->ank[i] = vadd(s->knee[i], dirv(p->sh[i]), SHIN); }
    }
    s->hang = p->lean + p->htilt;
    s->hc = (V){ s->neck.x - sin(s->hang) * 15.5, s->neck.y - cos(s->hang) * 15.5 + p->hdy };
}
/* head-local (x right, y down, front = -x) -> world */
static V HL(const Skel *s, double lx, double ly) { lx *= HK; ly *= HK; double c = cos(s->hang), sn = sin(s->hang); V r = { s->hc.x + c * lx + sn * ly, s->hc.y - sn * lx + c * ly }; return r; }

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
#define HAIR 0x0b0a0d
#define SKIN 0xcf9468
#define SKIN2 0xa9724c
#define PURP 0x8a3fb8
#define PURP2 0x6f2f98
#define PINK 0xff86dc
#define NAVY 0x383164
#define NAVY2 0x2b254e
static void draw_head(const Pose *P, const Skel *s)
{
    if (ONLY >= 0 && ONLY != P_HEAD) return;
    int e = P->expr;
    CGContextSaveGState(C); CGContextTranslateCTM(C, s->hc.x, s->hc.y); CGContextRotateCTM(C, -s->hang); CGContextScaleCTM(C, HK, HK);
    CGContextSetLineJoin(C, kCGLineJoinRound);
    block((V){ 0.4, 8 }, (V){ 0.4, 14 }, 5, 1.4, SKIN2, 0.8);                                  /* the neck */
    /* the hair: one big shape, open below the chin, with ends that curl out to a point */
    for (int pass = 0; pass < 2; pass++) { CGContextBeginPath(C);
      CGContextMoveToPoint(C, -7, 9);
      CGContextAddCurveToPoint(C, -7, 14, -7, 17, -8, 20); CGContextAddLineToPoint(C, -13, 19.4);
      CGContextAddCurveToPoint(C, -14, 24, -18, 27.4, -24.6, 24); CGContextAddCurveToPoint(C, -20.4, 23.4, -18.4, 21, -18.6, 17.4);
      CGContextAddCurveToPoint(C, -21, 17.6, -24.4, 15, -24.2, 10); CGContextAddCurveToPoint(C, -22.4, 12.6, -20, 13, -18.4, 12);
      CGContextAddCurveToPoint(C, -19, 7, -19.4, 3, -18.4, -1); CGContextAddCurveToPoint(C, -21, -2.4, -22.8, -5, -22.6, -8.6);
      CGContextAddCurveToPoint(C, -21.6, -7.4, -20.6, -7, -19.8, -7.4); CGContextAddCurveToPoint(C, -21.6, -7.6, -23, -8.6, -25.6, -9.4);
      CGContextAddCurveToPoint(C, -20, -11.6, -15, -17, -5.6, -18); CGContextAddCurveToPoint(C, -3, -20, -3.4, -22, -4.6, -24.6);
      CGContextAddCurveToPoint(C, 1.4, -23.4, 4, -20.4, 6, -17.6); CGContextAddCurveToPoint(C, 13, -17, 18, -12.4, 25.4, -15.4);
      CGContextAddCurveToPoint(C, 23.6, -10.4, 21.4, -8.4, 18.6, -7.6); CGContextAddCurveToPoint(C, 20.8, -6.4, 21, -4.4, 20.4, -1.6);
      CGContextAddCurveToPoint(C, 19.4, -3, 18.6, -3.4, 17.6, -3.4); CGContextAddCurveToPoint(C, 18.8, 4, 17.4, 10, 18.4, 16.4);
      CGContextAddCurveToPoint(C, 20.6, 20, 22.6, 19.6, 24.6, 17.6); CGContextAddCurveToPoint(C, 24.4, 23, 20.8, 26.4, 16.4, 25.6);
      CGContextAddCurveToPoint(C, 13.4, 24.6, 12.2, 22.4, 11.6, 19.4); CGContextAddLineToPoint(C, 8.4, 20);
      CGContextAddCurveToPoint(C, 7.6, 16, 7.8, 13, 7.8, 9); CGContextClosePath(C);
      if (!pass) { CGContextSetLineWidth(C, 1.6); strokec(0x2a2630); CGContextStrokePath(C); } else { fillc(HAIR); CGContextFillPath(C); } }
    /* the face */
    { CGContextBeginPath(C); CGContextMoveToPoint(C, -11.4, -5); CGContextAddCurveToPoint(C, -12.2, 3, -9.6, 8.6, -2.6, 10.6); CGContextAddCurveToPoint(C, 5.4, 10.4, 11, 6, 11.6, -5); CGContextClosePath(C);
      fillc(SKIN); CGContextFillPath(C); }
    { static const V w[] = { { -2.6, -4 }, { -1, -12 }, { 1.2, -4 } }; path_poly(w, 3); fillc(SKIN); CGContextFillPath(C); }              /* the forehead between the fringe */
    for (int i = 0; i < 2; i++) {
        double x = i ? 5.4 : -6.6, y = -0.8, rx = i ? 4.9 : 4.3, ry = 4.3;
        if (e == 2 || e == 4 || e == 6) line((V){ x - rx, y + 1.2 }, (V){ x + rx, y + 1.2 }, 1.7, HAIR);
        else if (e == 5) strand(x - rx, y + 2, x, y - 3.4, x + rx, y + 2, 1.7, HAIR);
        else {
            double lid = e == 1 ? -3.6 : -1.9;
            CGContextSaveGState(C); { V cl[4] = { { x - rx - 1, y + lid }, { x + rx + 1, y + lid }, { x + rx + 1, y + 12 }, { x - rx - 1, y + 12 } }; path_poly(cl, 4); CGContextClip(C); }
            oval(x, y, rx, ry, 0xffffff, 0.5);
            oval(x - 0.9, y + 0.4, 1.7, e == 1 ? 2.1 : 3, 0xff3f8c, 0); oval(x - 0.9, y + 0.4, 0.75, e == 1 ? 1.2 : 2, 0xffd3e6, 0);        /* a pink ring, narrow like a cat's */
            CGContextRestoreGState(C);
            line((V){ x - rx - 0.4, y + lid }, (V){ x + rx + 0.4, y + lid }, 1.9, HAIR);
        }
        { V m[3] = { { x - 1.3 + (i ? 1.4 : -0.6), y + 3.9 }, { x + 1.3 + (i ? 1.4 : -0.6), y + 3.9 }, { x + (i ? 1.4 : -0.6), y + 7.4 } }; path_poly(m, 3); fillc(HAIR); CGContextFillPath(C); }        /* the marks */
    }
    { static const double q[][2] = { { -9.6, 4.8 }, { -8.6, 6.2 }, { -5, 5 }, { 3.4, 5.4 }, { 4.8, 6.8 }, { 8.8, 4.8 } }; for (int i = 0; i < 6; i++) oval(q[i][0], q[i][1], 0.42, 0.42, SKIN2, 0); }
    strand(-0.6, 1.8, -3, 3.8, -0.9, 4, 0.8, 0x3a2016);
    if (e == 1) oval(-1.4, 7.6, 1.5, 1.7, 0x5a1a22, 0.5);
    else if (e == 2) line((V){ -3.4, 7.8 }, (V){ 1.4, 7.6 }, 0.9, 0x3a2016);
    else strand(-4.8, 6.6, -1.6, 9.4, 2.4, 7.2, 0.95, 0x3a2016);                              /* the smirk */
    /* the fringe over it */
    { static const V l[] = { { -13, -8 }, { -4, -14 }, { -0.8, -12.6 }, { -2.2, -3.2 }, { -7, -2.8 }, { -12.2, -3 } }, r[] = { { -0.8, -12.6 }, { 6, -14 }, { 13, -8 }, { 12.4, -3 }, { 6.6, -2.8 }, { 1, -3.2 } };
      path_poly(l, 6); fillc(HAIR); CGContextFillPath(C); path_poly(r, 6); CGContextFillPath(C); }
    strand(-14, -11, -9, -15.4, -3, -15.8, 0.7, 0x35303c); strand(5, -15, 11, -13.6, 14.6, -8.6, 0.7, 0x35303c); strand(-15.6, 2, -16.2, 9, -14.6, 16, 0.7, 0x35303c); strand(14.4, 2, 14, 9, 14.8, 16, 0.7, 0x35303c);
    CGContextRestoreGState(C);
}
static void draw_torso(const Pose *P, const Skel *s)
{
    (void)s; if (ONLY >= 0 && ONLY != P_TORSO) return;
    CGContextSaveGState(C); CGContextTranslateCTM(C, P->hip.x, P->hip.y); CGContextRotateCTM(C, -P->lean);
    static const double hp[][2] = { { -8.4, -5 }, { 9, -5 }, { 10.6, 1.4 }, { 7, 5.4 }, { -6, 5.4 }, { -10, 1.4 } }; blob(hp, 6, NAVY, OL);
    static const double b[][2] = { { -6, -30 }, { 0.4, -31.4 }, { 7, -30 }, { 12.6, -26 }, { 11.4, -18 }, { 9, -11 }, { 9.8, -4.4 }, { 0.4, -3.4 }, { -9, -4.4 }, { -8.8, -11 }, { -12.6, -17.6 }, { -11.8, -26 } };
    blob(b, 12, PURP, OL);
    CGContextSaveGState(C); CGContextBeginPath(C); CGContextMoveToPoint(C, -12, -26);
    { static const V o[] = { { -11.8, -26 }, { -6, -30 }, { 7, -30 }, { 12.6, -26 }, { 11.4, -18 }, { 9, -11 }, { 9.8, -4.4 }, { -9, -4.4 }, { -8.8, -11 }, { -12.4, -17.6 } }; path_poly(o, 10); } CGContextClip(C);
    { static const V sh[] = { { 7.6, -30 }, { 14, -30 }, { 14, -3 }, { 6.8, -3 }, { 6, -11 }, { 8.6, -18 } }; path_poly(sh, 6); fillc(PURP2); CGContextFillPath(C); }
    { static const double st[][2] = { { -13, -23.4 }, { -5, -24.4 }, { 3, -23.4 }, { 13, -24.6 }, { 13, -20 }, { 3, -18.8 }, { -5, -19.6 }, { -13, -18.8 } }; blob(st, 8, PINK, 0.45); }        /* the stripe */
    CGContextRestoreGState(C);
    strand(-5.4, -14.6, -1, -15.4, 3.4, -16.8, 0.8, C_OUT); strand(-5.6, -8, -3.4, -8.6, -1.6, -10, 0.7, C_OUT);
    block((V){ -9, -3.4 }, (V){ 9.8, -3.4 }, 3, 0.8, 0x5d4023, 0.7); block((V){ -3, -3.4 }, (V){ 2.2, -3.4 }, 4, 0.8, 0xf6c834, 0.7); block((V){ -1.6, -3.4 }, (V){ 0.8, -3.4 }, 1.6, 0.4, 0x5d4023, 0);        /* belt, buckle */
    block((V){ 0.4, -35.4 }, (V){ 0.4, -28.8 }, 10.4, 2, PURP, OL); strand(-4.4, -31.8, 0.4, -30.4, 5.2, -31.8, 0.7, C_OUT); line((V){ -3.6, -35 }, (V){ 4.4, -35 }, 1.2, PURP2);        /* the collar */
    CGContextRestoreGState(C);
}
static void draw_arm(const Pose *P, const Skel *s, int i)
{
    if (ONLY >= 0 && ONLY != P_ARMF + i) return;
    V u = dirv(P->arm[i][0]), f = dirv(P->arm[i][1]), q = { f.y, -f.x };
    uint32_t c = i ? PURP : PURP2, sk = i ? SKIN : 0xc0875d;
    line(s->wr[i], s->glove[i], 5.4 + 2 * OL, C_OUT);
    for (int k = -1; k <= 1; k++) line(s->glove[i], vadd(vadd(s->glove[i], f, 2.2), q, k * 1.8), 2 + 2 * OL, C_OUT);
    line(s->wr[i], s->glove[i], 5.4, sk); for (int k = -1; k <= 1; k++) line(s->glove[i], vadd(vadd(s->glove[i], f, 2.2), q, k * 1.8), 2, sk);
    for (int k = 0; k < 2; k++) line(vadd(vadd(s->glove[i], f, 0.8), q, k * 1.9 - 0.95), vadd(vadd(s->glove[i], f, 3), q, k * 1.9 - 0.95), 0.6, C_OUT);
    line(s->sh[i], s->el[i], 7.4 + 2 * OL, C_OUT); line(s->el[i], s->wr[i], 7.8 + 2 * OL, C_OUT);
    line(s->sh[i], s->el[i], 7.4, c); line(s->el[i], s->wr[i], 7.8, c);
    { V m = vadd(s->sh[i], u, 7), v = { u.y, -u.x }; CGContextSetLineCap(C, kCGLineCapButt); block(vadd(m, v, -3.7), vadd(m, v, 3.7), 4, 0.2, PINK, 0); line(vadd(vadd(m, v, -3.6), u, -2.2), vadd(vadd(m, v, 3.6), u, -2.2), 0.7, C_OUT); line(vadd(vadd(m, v, -3.6), u, 2.2), vadd(vadd(m, v, 3.6), u, 2.2), 0.7, C_OUT); }
    block(vadd(s->wr[i], f, -2.4), vadd(s->wr[i], f, 2), 9.2, 1.4, PINK, 0.9);                /* the cuff */
}
static void draw_leg(const Pose *P, const Skel *s, int i)
{
    if (ONLY >= 0 && ONLY != P_LEGF + i) return;
    V a = s->hipj[i], k = s->knee[i], n = s->ank[i], d = { n.x - k.x, n.y - k.y }; double ld = hypot(d.x, d.y); d.x /= ld; d.y /= ld; V p = { d.y, -d.x };
    double f = P->foot[i], cf = cos(f), sf = sin(f); uint32_t c = i ? NAVY : NAVY2;
    CGContextSaveGState(C); CGContextTranslateCTM(C, n.x, n.y + 1.2); CGContextRotateCTM(C, f);                 /* the shoe */
    { static const double sh[][2] = { { -7.8, 1.8 }, { -5.6, -2.6 }, { 0, -3.8 }, { 5.4, -2.6 }, { 6, 1.8 }, { 4.4, 3.6 }, { -6, 3.6 } }; blob(sh, 7, 0xf4f4f4, OL);
      static const double t[][2] = { { -7.8, 1.8 }, { -6.6, 0.4 }, { -0.6, -0.4 }, { 4.8, 0.4 }, { 5.6, 1.8 }, { 4, 3.4 }, { -6, 3.4 } }; blob(t, 7, 0x4a4a4c, 0.3); }
    CGContextRestoreGState(C); (void)cf; (void)sf;
    V t[6] = { vadd(k, p, 5), vadd(vadd(n, d, -2), p, 8), vadd(vadd(n, d, -1), p, 3), vadd(vadd(n, d, -3.4), p, -2), vadd(vadd(n, d, -2.2), p, -8), vadd(k, p, -5) };
    line(a, k, 11 + 2 * OL, C_OUT); poly(t, 6, c, OL); line(a, k, 11, c); circle(k, 3.6, c); line(k, vadd(k, d, 2), 9.6, c);
    path_poly(t, 6); fillc(c); CGContextFillPath(C);
    line(vadd(vadd(k, d, 5), p, -2.4), vadd(vadd(k, d, 10), p, 0.6), 0.7, C_OUT); line(vadd(vadd(n, d, -8), p, 5), vadd(vadd(n, d, -3), p, 4), 0.7, C_OUT);
}
static void draw_all(const Pose *P)
{
    Skel s; skel(P, &s);
    if (!P->wave) draw_arm(P, &s, 0);
    draw_leg(P, &s, 0); draw_leg(P, &s, 1); draw_torso(P, &s); if (P->wave) draw_arm(P, &s, 0); draw_head(P, &s); draw_arm(P, &s, 1);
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
static const double ANK_Y = GH - 4 - 5.0 - 0;      /* feet rest at the same line as the others (ground 146, shoe is 4 thick) */
static void base_stand(Pose *p)
{
    memset(p, 0, sizeof *p);
    p->hip = (V){ 60, 100.2 }; p->lean = D2R(-1.5); p->pivy = 28;
    p->arm[0][0] = D2R(-6); p->arm[0][1] = D2R(-20); p->arm[1][0] = D2R(8); p->arm[1][1] = D2R(24); p->wave = 1;        /* hands together in front of her */
    p->leg_ik[0] = p->leg_ik[1] = 1; p->ank[0] = (V){ 51.5, ANK_Y }; p->ank[1] = (V){ 68.5, ANK_Y };
}
static void frame_pose(int f, Pose *p)
{
    base_stand(p); if (f > F_IDLE2) p->wave = 0;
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
        fprintf(o, "/* generated by tools/sarah_render.m: Sarah's frames, ragdoll parts and joint tables (run-length words, like frames_z.c) */\n#pragma once\n");
        fprintf(o, "static const uint32_t SARAH_W[%d] = {", NW);
        for (int i = 0; i < NW; i++) fprintf(o, "%s0x%x,", i % 14 ? "" : "\n", W_[i]);
        fprintf(o, "\n};\nstatic const FrameSet SARAH_FS = {\n  .words = %d,\n  .off = {", NW);
        for (int fi = 0; fi < 2; fi++) { fprintf(o, "{"); for (int f = 0; f < FCOUNT; f++) fprintf(o, "%d,", off[fi][f]); fprintf(o, "},"); }
        fprintf(o, "},\n  .head = {");
        for (int fi = 0; fi < 2; fi++) { fprintf(o, "{"); for (int f = 0; f < FCOUNT; f++) fprintf(o, "{%d,%d},", head[fi][f][0], head[fi][f][1]); fprintf(o, "},"); }
        fprintf(o, "},\n  .grab_y10 = 310, .head_r10 = 185, .head_top10 = 205, .half_w = 20,\n  .joint = {");
        for (int fi = 0; fi < 2; fi++) { fprintf(o, "{"); for (int f = 0; f < FCOUNT; f++) { fprintf(o, "{"); for (int k = 0; k < J_COUNT; k++) fprintf(o, "{%d,%d},", jt[fi][f][k][0], jt[fi][f][k][1]); fprintf(o, "},"); } fprintf(o, "},"); }
        fprintf(o, "},\n  .loff = {");
        for (int r = 0; r < 6; r++) { fprintf(o, "{"); for (int l = 0; l < P_COUNT; l++) fprintf(o, "%d,", loff[r][l]); fprintf(o, "},"); }
        fprintf(o, "},\n  .ljoint = {");
        for (int r = 0; r < 6; r++) { fprintf(o, "{"); for (int j = 0; j < 5; j++) fprintf(o, "{%d,%d},", lj[r][j][0], lj[r][j][1]); fprintf(o, "},"); }
        fprintf(o, "},\n  .rigid = 0, .legs_under = 1, .acc_r10 = 165, .acc_top10 = 185, .acc_eye10 = 0,\n};\n");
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
