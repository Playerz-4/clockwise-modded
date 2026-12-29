/* skulldude_render: draws Skull Dude from his Roblox avatar: a black skull with candy corn in its eyes, big antlers with more of it
   hanging off them, a black robe that is still glowing at every torn edge, red hands.
   Same skeleton, poses and output as the other tools/_render.m files; writes src/skulldude_data.h.
     sh tools/render.sh skulldude   (Linux or Mac) */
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
#define C_OUT    0x0b090c
#define C_BONE   0x2c2a30
#define C_ROBE   0x322f35
#define C_ROBE2  0x242227
#define C_SASH   0x3f3c43
#define C_EMBER  0xe2541a
#define C_EMBER2 0xff9a2e
#define C_RED    0xd8150f
#define C_RED2   0xa00e0c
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
static const double TORSO = 35, UARM = 14, FARM = 11, THIGH = 20.5, SHIN = 20.5, HK = 1.1;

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
    s->sh[0] = vadd(base, s->perp, -15.5); s->sh[1] = vadd(base, s->perp, 16.5);
    for (int i = 0; i < 2; i++) {
        s->el[i] = vadd(s->sh[i], dirv(p->arm[i][0]), UARM);
        s->wr[i] = vadd(s->el[i], dirv(p->arm[i][1]), FARM);
        s->glove[i] = vadd(s->wr[i], dirv(p->arm[i][1]), 4.5);
    }
    s->hipj[0] = vadd(p->hip, s->perp, -6.6); s->hipj[1] = vadd(p->hip, s->perp, 6.6);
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
/* his right antler (as we see it); the other one is the same thing mirrored */
static void candy(double x, double y, double k)               /* a candy corn, hung up by its white end */
{
    static const V o[] = { { -0.9, 0 }, { 0.9, 0 }, { 2.5, 4.6 }, { 1.9, 5.6 }, { -1.9, 5.6 }, { -2.5, 4.6 } }; V q[6];
    for (int i = 0; i < 6; i++) q[i] = (V){ x + o[i].x * k, y + o[i].y * k };
    poly(q, 6, 0xff8a1c, 0.75);
    CGContextSaveGState(C); path_poly(q, 6); CGContextClip(C);
    fillc(0xfff6e6); CGContextFillRect(C, CGRectMake(x - 4, y - 1, 8, 1 + 1.7 * k)); fillc(0xffd23a); CGContextFillRect(C, CGRectMake(x - 4, y + 3.9 * k, 8, 4));
    CGContextRestoreGState(C);
}
static void antler(void)
{
    static const double tine[][6] = { { 13, -12, 16.6, -11.6, 19.6, -14 }, { 15.8, -18.6, 19.4, -18.8, 22.6, -22 }, { 15.6, -26.6, 19.4, -28, 22.8, -32 }, { 14, -23, 10.6, -24.4, 8.2, -29.6 }, { 10, -13.4, 7, -15, 5.4, -20.4 }, { 14, -33.6, 16.6, -34.4, 17.8, -37 } };
    for (int pass = 0; pass < 2; pass++) for (int k = 0; k < 6; k++) { const double *t = tine[k]; strand(t[0], t[1], t[2], t[3], t[4], t[5], (k == 5 ? 1.6 : 2.5) + (pass ? 0 : 1.9), pass ? 0xa2480f : C_OUT); }
    for (int k = 0; k < 5; k++) { const double *t = tine[k]; line((V){ t[4] * 0.8 + t[2] * 0.2, t[5] * 0.8 + t[3] * 0.2 }, (V){ t[4], t[5] }, 1.9, C_EMBER2); }
    static const double beam[][2] = { { 7.4, -6.6 }, { 13, -10.4 }, { 17.2, -18.6 }, { 17.4, -28 }, { 14.6, -35.4 }, { 10.4, -41 }, { 12.2, -34 }, { 13, -27 }, { 11.8, -19.4 }, { 8, -14 }, { 3.6, -11 } };
    blob(beam, 11, 0x8c3a0c, 0.95);
    strand(9.6, -10.4, 14, -15, 15, -22, 1.7, 0x5a2208); strand(14.8, -20, 16, -28, 11.4, -39.4, 1.5, 0xd8741a); strand(13.4, -35, 12.6, -37.4, 10.8, -40, 1.5, 0xf2a62c);
    candy(19.6, -13, 0.8); candy(22.6, -21, 1); candy(22.8, -31, 1); candy(8.2, -28.6, 1);
}
static void draw_head(const Pose *P, const Skel *s)
{
    if (ONLY >= 0 && ONLY != P_HEAD) return;
    int e = P->expr;
    CGContextSaveGState(C); CGContextTranslateCTM(C, s->hc.x, s->hc.y); CGContextRotateCTM(C, -s->hang); CGContextScaleCTM(C, HK, HK);
    CGContextSetLineJoin(C, kCGLineJoinRound);
    CGContextSaveGState(C); CGContextScaleCTM(C, -1, 1); antler(); CGContextRestoreGState(C); antler();
    /* the skull: wide on top, a narrower jaw */
    static const double sk[][2] = { { -9, -12 }, { 0, -13 }, { 9, -12 }, { 13, -6 }, { 12.8, 3 }, { 10.8, 6 }, { 9.6, 11 }, { 5, 13.6 }, { -5.6, 13.6 }, { -10.4, 11 }, { -11.4, 6 }, { -13, 3 }, { -13, -6 } };
    blob(sk, 13, C_BONE, 0.95);
    CGContextSetAlpha(C, 0.8); oval(-4, 5.2, 7, 2.6, 0x5c5960, 0); oval(-4.6, -9, 5.6, 1.9, 0x4d4a51, 0); CGContextSetAlpha(C, 1);
    /* sockets with an ember rim; what looks out of them are two more candy corns */
    for (int k = 0; k < 2; k++) {
        double x = k ? 5 : -7.2, w = k ? 4.4 : 4.7, h = e == 1 ? 4.6 : e == 3 ? 4 : 3.6;
        if (e == 4 || e == 6 || e == 2) { strand(x - w * 0.8, e == 2 ? -2.6 : -1.4, x, e == 2 ? -0.4 : 1.2, x + w * 0.8, e == 2 ? -2.6 : -1.4, 1.5, C_EMBER); continue; }
        if (e == 5) { strand(x - w * 0.8, 0, x, -5, x + w * 0.8, 0, 1.6, C_EMBER2); continue; }
        oval(x, -1.4, w, h, C_EMBER, 0); oval(x, -1.4, w - 0.9, h - 0.9, 0x050405, 0);
        double g = e == 1 ? 0.62 : 0.8; candy(x - 0.6, -1.4 - 2.8 * g, g);
    }
    { static const V n[] = { { -2.4, 5 }, { -1.3, 1.8 }, { 0.4, 5 } }; path_poly(n, 3); CGContextSetLineWidth(C, 1.1); strokec(C_EMBER); fillc(0x050405); CGContextDrawPath(C, kCGPathFillStroke); }
    /* the mouth: a glowing slit full of stitches */
    if (e == 1) { oval(-1.2, 9.4, 5.2, 2.9, C_EMBER, 0); oval(-1.2, 9.4, 4.2, 2, 0x050405, 0); for (int k = 0; k < 4; k++) line((V){ -4 + k * 1.9, 7 }, (V){ -4 + k * 1.9, 8.4 }, 0.9, C_EMBER2); }
    else {
        double up = e == 3 ? 1.6 : e == 4 ? -0.4 : e == 5 ? -3 : -1.8;
        strand(-10.2, 8.6 + up, -1, 11.6 - up * 0.4, 9, 8.6 + up, 2.6, C_EMBER); strand(-9.6, 8.6 + up, -1, 11.6 - up * 0.4, 8.4, 8.6 + up, 0.9, 0x050405);
        for (int k = 0; k < 8; k++) { double t = (k + 0.7) / 8.4, y = (1 - t) * (1 - t) * (8.6 + up) + 2 * t * (1 - t) * (11.6 - up * 0.4) + t * t * (8.6 + up), x = -10.2 + 19.2 * t; line((V){ x, y - 1.3 }, (V){ x + 0.3, y + 1.3 }, 0.65, 0x1a0a04); }
    }
    CGContextRestoreGState(C);
}
static void rag(double x0, double x1, double y, double d, uint32_t c)          /* a torn, glowing edge */
{
    CGContextBeginPath(C); CGContextMoveToPoint(C, x0, y); int n = 6;
    for (int i = 1; i <= n; i++) { double x = x0 + (x1 - x0) * i / n; CGContextAddLineToPoint(C, x - (x1 - x0) / n * 0.5, y + (i & 1 ? d : d * 0.5)); CGContextAddLineToPoint(C, x, y); }
    CGContextSetLineWidth(C, 1.2); CGContextSetLineJoin(C, kCGLineJoinRound); strokec(c); CGContextStrokePath(C);
}
static void draw_torso(const Pose *P, const Skel *s)
{
    (void)s; if (ONLY >= 0 && ONLY != P_TORSO) return;
    CGContextSaveGState(C); CGContextTranslateCTM(C, P->hip.x, P->hip.y); CGContextRotateCTM(C, -P->lean);
    double top = -TORSO + 0.5, bot = 2.5;
    CGPathRef b = CGPathCreateWithRoundedRect(CGRectMake(-14, top, 29, bot - top), 2.6, 2.6, NULL);
    CGContextAddPath(C, b); CGContextSetLineWidth(C, 2 * OL); strokec(C_OUT); CGContextStrokePath(C);
    CGContextAddPath(C, b); fillc(C_ROBE); CGContextFillPath(C);
    CGContextSaveGState(C); CGContextAddPath(C, b); CGContextClip(C);
    fillc(C_ROBE2); CGContextFillRect(C, CGRectMake(11.4, top, 5, 40));
    { static const V in[] = { { -7, -32 }, { 5.6, -32 }, { 3.6, -6 }, { -4.6, -6 } }; path_poly(in, 4); fillc(0x241310); CGContextFillPath(C); }
    strokec(C_EMBER); CGContextSetLineWidth(C, 1.1); CGContextStrokeEllipseInRect(C, CGRectMake(-3.8, -25.4, 6.4, 10)); line((V){ -0.6, -24 }, (V){ -0.6, -17 }, 0.9, C_EMBER2); line((V){ -2.4, -20.4 }, (V){ 1.2, -20.4 }, 0.8, C_EMBER);
    line((V){ -0.6, -12.6 }, (V){ -0.6, -9.6 }, 1.2, C_EMBER); line((V){ -3.6, -12 }, (V){ -4, -9 }, 0.9, C_EMBER); line((V){ 2.4, -12 }, (V){ 2.6, -9 }, 0.9, C_EMBER);
    line((V){ -8, -33 }, (V){ -5.6, -6 }, 3, 0x6d4630); line((V){ 6.6, -33 }, (V){ 4.6, -6 }, 2.6, 0x54341f); line((V){ -8, -29 }, (V){ -6, -8 }, 0.8, 0xa06c48);
    strand(-12.4, -22, -10.6, -16, -12, -9, 1.1, C_EMBER); strand(9.8, -23, 8.4, -17, 10.4, -10, 1.1, C_EMBER);
    CGContextRestoreGState(C); CGPathRelease(b);
    /* a wide sash with a wooden toggle, and the scarf */
    block((V){ -15, -3 }, (V){ 16, -3 }, 7, 1.8, C_SASH, OL); line((V){ -13, -4 }, (V){ 13, -4.6 }, 0.9, 0x5a565d); line((V){ -12, -1.4 }, (V){ 12, -1.8 }, 0.8, 0x1c1a1d);
    oval(4.4, -2.6, 1.6, 2.4, 0x7a5236, 0.7);
    { static const double sc[][2] = { { -13, -35 }, { 0, -37 }, { 13.6, -35 }, { 13, -30.6 }, { 6, -28 }, { -1, -25.8 }, { -8, -28.4 }, { -13.4, -31 } }; blob(sc, 8, C_SASH, 0.8); }
    strand(-11, -32.4, -2, -27, 9, -32, 0.9, 0x5a565d); strand(-12, -34, -9, -31.6, -5, -30.6, 0.9, C_EMBER);
    { static const V tail[] = { { 5, -30 }, { 10.4, -31 }, { 10.6, -21 }, { 8.6, -22.6 }, { 7.4, -19.6 }, { 5.6, -22 } }; poly(tail, 6, C_SASH, 0.6); strand(5.8, -22, 7.6, -20.4, 10.4, -21.6, 0.9, C_EMBER); }
    CGContextRestoreGState(C);
}
static void draw_arm(const Pose *P, const Skel *s, int i)
{
    if (ONLY >= 0 && ONLY != P_ARMF + i) return;
    V u = dirv(P->arm[i][0]), f = dirv(P->arm[i][1]), q = { f.y, -f.x };
    uint32_t c = i ? C_ROBE : C_ROBE2;
    V hand = vadd(s->glove[i], f, 1.2);
    block(vadd(s->wr[i], f, -2), vadd(hand, f, 3.4), 9, 3.6, i ? C_RED : C_RED2, OL);                      /* red hands */
    capsule(vadd(vadd(s->wr[i], f, 2.4), q, 3.2), vadd(vadd(s->wr[i], f, 5.4), q, 5), 2.6, i ? C_RED : C_RED2); line(vadd(vadd(hand, f, -3), q, -2.4), vadd(vadd(hand, f, 1), q, -2.4), 1.3, 0xff5a48);
    block(vadd(s->sh[i], u, -5.2), vadd(s->el[i], u, 2), 10.8, 2.4, c, OL);
    /* the sleeve gets wide toward the hand and ends in embers */
    V a = vadd(s->el[i], f, -3), b = vadd(s->wr[i], f, 0.6), k[7] = { vadd(a, q, -5.2), vadd(b, q, -7), vadd(vadd(b, f, 1.8), q, -3.6), vadd(b, q, -1.4), vadd(vadd(b, f, 1.9), q, 1.8), vadd(b, q, 7), vadd(a, q, 5.2) };
    poly(k, 7, c, OL); block(vadd(s->el[i], u, -3), vadd(s->el[i], f, 2), 9.6, 2, c, 0);
    for (int m = 1; m < 5; m++) line(vadd(k[m], f, -0.9), vadd(k[m + 1], f, -0.9), 1.3, m & 1 ? C_EMBER : C_EMBER2);
    line(vadd(vadd(s->el[i], f, 2), q, -2.6), vadd(vadd(s->el[i], f, 6.6), q, -3.6), 1.1, C_EMBER); line(vadd(vadd(s->el[i], f, 1), q, 2), vadd(vadd(s->el[i], f, 7), q, 2.6), 1.1, C_EMBER);
    line(vadd(vadd(s->sh[i], u, 4), (V){ 1, 0 }, -2.4), vadd(vadd(s->sh[i], u, 10), (V){ 1, 0 }, -1.4), 1.0, C_EMBER);
}
static void draw_leg(const Pose *P, const Skel *s, int i)
{
    if (ONLY >= 0 && ONLY != P_LEGF + i) return;
    V a = s->hipj[i], k = s->knee[i], n = s->ank[i];
    V t = { k.x - a.x, k.y - a.y }, d = { n.x - k.x, n.y - k.y }; double lt = hypot(t.x, t.y), ld = hypot(d.x, d.y); t.x /= lt; t.y /= lt; d.x /= ld; d.y /= ld;
    V pd = { d.y, -d.x }, pt = { t.y, -t.x };
    double f = P->foot[i], cf = cos(f), sf = sin(f); uint32_t c = i ? C_ROBE : C_ROBE2;
    V heel = { n.x + 6.4 * cf, n.y + 1.7 + 6.4 * sf }, toe = { n.x - 9 * cf, n.y + 1.7 - 9 * sf };
    block(heel, toe, 7.4, 3, 0x17151a, OL); line(vadd(toe, (V){ 3.4 * cf, 3.4 * sf }, 1), vadd(toe, (V){ 6 * cf, 6 * sf }, 1), 1.3, 0x8d8a94);
    block(vadd(k, d, -3.5), vadd(n, d, -1), 13, 2.4, c, OL);
    block(vadd(a, t, i ? 3.2 : -2), vadd(k, t, 2), 12.6, 2.6, c, OL);
    block(vadd(k, d, -1), vadd(k, d, 6), 11.6, 2, c, 0);
    line(vadd(vadd(a, t, 6), pt, 3.4), vadd(vadd(k, t, -3), pt, 3.8), 1.1, 0x4a464d);
    /* torn over the knee, glowing underneath, and an ember hem */
    CGContextSaveGState(C); CGContextTranslateCTM(C, k.x, k.y); CGContextRotateCTM(C, atan2(d.y, d.x) - M_PI / 2); rag(-5.4, 5.4, i ? -2.4 : -0.6, 3.4, C_EMBER); CGContextRestoreGState(C);
    line(vadd(vadd(n, d, -4.6), pd, -5.4), vadd(vadd(n, d, -4.6), pd, 5.4), 1.4, C_EMBER);
    line(vadd(vadd(k, d, 7), pd, 2.4), vadd(vadd(k, d, 11), pd, 1.6), 1.0, C_EMBER); line(vadd(vadd(k, d, 9), pd, -3), vadd(vadd(k, d, 12), pd, -2.4), 0.9, C_EMBER);
}
static void draw_all(const Pose *P)
{
    Skel s; skel(P, &s);
    draw_arm(P, &s, 0); draw_leg(P, &s, 0); draw_torso(P, &s); draw_leg(P, &s, 1); draw_head(P, &s); draw_arm(P, &s, 1);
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
    p->arm[0][0] = D2R(9); p->arm[0][1] = D2R(11); p->arm[1][0] = D2R(-8); p->arm[1][1] = D2R(-5);
    p->leg_ik[0] = p->leg_ik[1] = 1; p->ank[0] = (V){ 51.5, ANK_Y }; p->ank[1] = (V){ 68.5, ANK_Y };
}
static void frame_pose(int f, Pose *p)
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
        fprintf(o, "/* generated by tools/skulldude_render.m: Skull Dude's frames, ragdoll parts and joint tables (run-length words, like frames_z.c) */\n#pragma once\n");
        fprintf(o, "static const uint32_t SKULLDUDE_W[%d] = {", NW);
        for (int i = 0; i < NW; i++) fprintf(o, "%s0x%x,", i % 14 ? "" : "\n", W_[i]);
        fprintf(o, "\n};\nstatic const FrameSet SKULLDUDE_FS = {\n  .words = %d,\n  .off = {", NW);
        for (int fi = 0; fi < 2; fi++) { fprintf(o, "{"); for (int f = 0; f < FCOUNT; f++) fprintf(o, "%d,", off[fi][f]); fprintf(o, "},"); }
        fprintf(o, "},\n  .head = {");
        for (int fi = 0; fi < 2; fi++) { fprintf(o, "{"); for (int f = 0; f < FCOUNT; f++) fprintf(o, "{%d,%d},", head[fi][f][0], head[fi][f][1]); fprintf(o, "},"); }
        fprintf(o, "},\n  .grab_y10 = 310, .head_r10 = 145, .head_top10 = 460, .half_w = 20,\n  .joint = {");
        for (int fi = 0; fi < 2; fi++) { fprintf(o, "{"); for (int f = 0; f < FCOUNT; f++) { fprintf(o, "{"); for (int k = 0; k < J_COUNT; k++) fprintf(o, "{%d,%d},", jt[fi][f][k][0], jt[fi][f][k][1]); fprintf(o, "},"); } fprintf(o, "},"); }
        fprintf(o, "},\n  .loff = {");
        for (int r = 0; r < 6; r++) { fprintf(o, "{"); for (int l = 0; l < P_COUNT; l++) fprintf(o, "%d,", loff[r][l]); fprintf(o, "},"); }
        fprintf(o, "},\n  .ljoint = {");
        for (int r = 0; r < 6; r++) { fprintf(o, "{"); for (int j = 0; j < 5; j++) fprintf(o, "{%d,%d},", lj[r][j][0], lj[r][j][1]); fprintf(o, "},"); }
        fprintf(o, "},\n  .rigid = 0, .acc_r10 = 135, .acc_top10 = 150, .acc_eye10 = 10,\n};\n");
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
