/* gurt_render: draws Gurt from the picture: a fluffy orange and white cat with round tortoiseshell glasses, a dark checked tie over a
   big white chest, white paws and an enormous dark-tipped tail.
   Same skeleton, poses and output as the other tools/_render.m files; writes src/gurt_data.h.
   With -DLOOK=1 it is Evil Gurt: no tie and red eyes (src/gurtb_data.h).
     sh tools/render.sh gurt gurtb   (Linux or Mac) */
#ifndef LOOK
#define LOOK 0
#endif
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
#define C_OUT   0x1f1714
#define C_SKIN  0xd9955a
#define C_SKIN2 0xb06f3b
#define C_ORG3  0xf0b983
#define C_WHITE 0xfffaf2
#define C_WHT2  0xe3d8cb
#define C_DARK  0x5a4437
#define C_DARK2 0x3c2d26
#define C_GLAS  0x4a2616
#define C_GLAS2 0xa8602c
#define C_PINK  0xeba79c
#define C_TIE   0x353a3c
#define C_TIE2  0x7c8583
#define C_SHOE  0xfffaf2
#define C_SHOE2 0xe3d8cb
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
static const double TORSO = 35, UARM = 14, FARM = 11, THIGH = 20.5, SHIN = 20.5, HK = 1.24;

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
    s->sh[0] = vadd(base, s->perp, -14); s->sh[1] = vadd(base, s->perp, 14.8);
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
/* locks of hair: root, tip, width at the root, bend. Outlines go down first so they melt into one head of hair */
typedef struct { double x, y, tx, ty, w, bend; uint32_t col; } Lock;
static void lock_path(const Lock *l)
{
    double dx = l->tx - l->x, dy = l->ty - l->y, d = hypot(dx, dy), nx = -dy / d, ny = dx / d, h = l->w / 2;
    double mx = l->x + dx * 0.55 + nx * l->bend, my = l->y + dy * 0.55 + ny * l->bend;
    CGContextBeginPath(C); CGContextMoveToPoint(C, l->x + nx * h, l->y + ny * h);
    CGContextAddQuadCurveToPoint(C, mx + nx * h * 0.95, my + ny * h * 0.95, l->tx, l->ty);
    CGContextAddQuadCurveToPoint(C, mx - nx * h * 0.95, my - ny * h * 0.95, l->x - nx * h, l->y - ny * h);
    CGContextClosePath(C);
}
static void locks(const Lock *l, int n, double ol)
{
    CGContextSetLineJoin(C, kCGLineJoinRound); strokec(C_OUT); CGContextSetLineWidth(C, 2 * ol);
    for (int i = 0; i < n; i++) { lock_path(&l[i]); CGContextStrokePath(C); CGContextStrokeEllipseInRect(C, CGRectMake(l[i].x - l[i].w / 2, l[i].y - l[i].w / 2, l[i].w, l[i].w)); }
    for (int i = 0; i < n; i++) { lock_path(&l[i]); fillc(l[i].col); CGContextFillPath(C); CGContextFillEllipseInRect(C, CGRectMake(l[i].x - l[i].w / 2, l[i].y - l[i].w / 2, l[i].w, l[i].w)); }
}
static void strand(double x0, double y0, double cx, double cy, double x1, double y1, double w, uint32_t col)
{
    CGContextBeginPath(C); CGContextMoveToPoint(C, x0, y0); CGContextAddQuadCurveToPoint(C, cx, cy, x1, y1);
    CGContextSetLineCap(C, kCGLineCapRound); CGContextSetLineWidth(C, w); strokec(col); CGContextStrokePath(C);
}
static void curl(double x, double y, double r, int up)     /* a closed eye: a curved lash line */
{ strand(x - r, y + (up ? 1.2 : -0.6), x, y + (up ? -2.4 : 2.6), x + r, y + (up ? 1.2 : -0.6), 1.35, C_OUT); }
static void face(uint32_t blush)
{
    CGPathRef rr = CGPathCreateWithRoundedRect(CGRectMake(-11.6, -12, 23.2, 24.6), 8, 8, NULL);
    CGContextAddPath(C, rr); CGContextSetLineWidth(C, 1.9); strokec(C_OUT); CGContextStrokePath(C);
    CGContextAddPath(C, rr); fillc(C_SKIN); CGContextFillPath(C);
    CGContextSaveGState(C); CGContextAddPath(C, rr); CGContextClip(C);
    fillc(C_SKIN2); CGContextSetAlpha(C, 0.5); CGContextFillRect(C, CGRectMake(9, -12, 4, 26)); CGContextFillRect(C, CGRectMake(-12, 11.2, 24, 3));
    CGContextSetAlpha(C, 0.55); fillc(blush); CGContextFillEllipseInRect(C, CGRectMake(-11, 3, 5.4, 3.2)); CGContextFillEllipseInRect(C, CGRectMake(3.6, 3, 5.4, 3.2)); CGContextSetAlpha(C, 1);
    CGContextRestoreGState(C); CGPathRelease(rr);
}
static void in_head(const Skel *s) { CGContextSaveGState(C); CGContextTranslateCTM(C, s->hc.x, s->hc.y); CGContextRotateCTM(C, -s->hang); CGContextScaleCTM(C, HK, HK); }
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
static void at(V p, double ang) { CGContextSaveGState(C); CGContextTranslateCTM(C, p.x, p.y); CGContextRotateCTM(C, -ang); }
static void shag(const double (*p)[2], int n, int per, double amp, uint32_t c, double o)      /* a closed shape with a tufted, furry edge */
{
    V v[400]; int m = 0;
    for (int i = 0; i < n; i++) for (int k = 0; k < per; k++) {
        const double *a = p[(i + n - 1) % n], *b = p[i], *d = p[(i + 1) % n], *e = p[(i + 2) % n]; double t = (double)k / per, t2 = t * t, t3 = t2 * t, q[2], g[2];
        for (int z = 0; z < 2; z++) { q[z] = 0.5 * (2 * b[z] + (d[z] - a[z]) * t + (2 * a[z] - 5 * b[z] + 4 * d[z] - e[z]) * t2 + (3 * b[z] - a[z] - 3 * d[z] + e[z]) * t3); g[z] = 0.5 * ((d[z] - a[z]) + 2 * (2 * a[z] - 5 * b[z] + 4 * d[z] - e[z]) * t + 3 * (3 * b[z] - a[z] - 3 * d[z] + e[z]) * t2); }
        double l = hypot(g[0], g[1]); if (l < 1e-6) l = 1; double s = m & 1 ? amp : 0; v[m++] = (V){ q[0] + g[1] / l * s, q[1] - g[0] / l * s + (m & 1 ? 0 : amp * 0.35) };
    }
    poly(v, m, c, o);
}
static void daisy(double x, double y, double r, int back)
{
    for (int pass = 0; pass < 2; pass++) for (int k = 0; k < 9; k++) { double a = k * 2 * M_PI / 9 + 0.2; line((V){ x + cos(a) * r * 0.3, y + sin(a) * r * 0.3 }, (V){ x + cos(a) * r * 0.8, y + sin(a) * r * 0.8 }, pass ? r * 0.42 : r * 0.42 + 1.4, pass ? (back ? 0xdedbd6 : 0xffffff) : C_OUT); }
    oval(x, y, r * 0.36, r * 0.36, 0xf4b92a, 0.4);
}
static void draw_back(const Pose *P, const Skel *s)                    /* the tail: orange at the root, dark and shaggy at the end */
{
    if (ONLY >= 0 && ONLY != P_TORSO) return;
    int sit = !P->leg_ik[0] && P->th[0] > 1.3;
    at(P->hip, P->lean); if (sit) CGContextTranslateCTM(C, 0, -7);
    static const double tl[][2] = { { 5, -10 }, { 15, -17 }, { 26, -25 }, { 36, -22 }, { 38, -9 }, { 31, 3 }, { 18, 7 }, { 6, 2 } }; shag(tl, 8, 4, 2.6, C_SKIN, OL);
    static const double td[][2] = { { 21, -18 }, { 28, -22.4 }, { 35, -19 }, { 36, -9 }, { 29.6, 1.4 }, { 22, 3.4 }, { 26, -7 } }; blob(td, 7, C_DARK, 0);
    strand(24, -17, 30, -19, 32.4, -13, 1.4, 0x7d6250); strand(28, -9, 31, -6, 28, 0, 1.2, C_DARK2); strand(10, -9, 16, -13, 20, -15, 1.6, C_ORG3); strand(12, -2, 18, 1, 22, -2, 1.2, C_SKIN2);
    CGContextRestoreGState(C);
}
static void draw_head(const Pose *P, const Skel *s)
{
    if (ONLY >= 0 && ONLY != P_HEAD) return;
    in_head(s);
    int e = P->expr;
    for (int k = 0; k < 2; k++) {                                       /* ears, pink inside with pale tufts */
        double m = k ? 1 : -1; V o[] = { { m * 14, -5 }, { m * 13.4, -20.6 }, { m * 9.6, -20 }, { m * 2.4, -10 } }, in[] = { { m * 12, -8.6 }, { m * 11.8, -17.4 }, { m * 5.6, -10.4 } };
        poly(o, 4, C_SKIN, 0.95); path_poly(in, 3); fillc(C_PINK); CGContextFillPath(C); line((V){ m * 7, -10 }, (V){ m * 9.4, -15 }, 1.1, C_WHITE); line((V){ m * 9.6, -9.4 }, (V){ m * 11, -13.6 }, 1.1, C_WHITE);
    }
    static const double hd[][2] = { { -14, -4 }, { -8, -11.6 }, { 0, -12.8 }, { 8.4, -11.6 }, { 14.4, -4 }, { 16, 4.4 }, { 11, 12 }, { 0, 14.4 }, { -11, 12 }, { -15.6, 4.4 } }; shag(hd, 10, 4, 1.5, C_SKIN, 0.95);
    static const double sd[][2] = { { 12, -6 }, { 14.6, 3 }, { 10.6, 10.4 }, { 4, 13 }, { 10, 4 } }; blob(sd, 5, C_SKIN2, 0);
    static const double wh[][2] = { { -1.4, -12 }, { 1.2, -12 }, { 2.8, -3 }, { 7, 3 }, { 10.4, 8 }, { 6, 12.4 }, { -1, 13.8 }, { -8, 12.4 }, { -12, 8 }, { -8, 3 }, { -3.6, -3 } }; blob(wh, 11, C_WHITE, 0);
    line((V){ -7.6, -10.4 }, (V){ -6.4, -7.4 }, 1.5, C_DARK); line((V){ -4.6, -11.6 }, (V){ -4, -8.6 }, 1.5, C_DARK); line((V){ 6, -11.4 }, (V){ 5, -8.4 }, 1.5, C_DARK); line((V){ 9, -10 }, (V){ 7.6, -7.2 }, 1.5, C_DARK);
    /* whiskers */
    for (int k = -1; k <= 1; k++) { strand(-9, 7.4 + k * 1.4, -14, 6.6 + k * 2.2, -19.6, 7 + k * 3.6, 0.6, C_WHT2); strand(9, 7.4 + k * 1.4, 14, 6.6 + k * 2.2, 19.6, 7 + k * 3.6, 0.6, C_WHT2); }
    /* eyes behind round tortoiseshell glasses */
    for (int k = 0; k < 2; k++) {
        double x = k ? 5.6 : -6.6, y = 0.8;
        oval(x, y, 5.6, 5.4, 0xf6e6d2, 0);
        if (e == 4 || e == 6) strand(x - 3, y, x, y + 2.2, x + 3, y, 1.4, C_OUT);
        else if (e == 5) strand(x - 3, y + 1.6, x, y - 2.6, x + 3, y + 1.6, 1.4, C_OUT);
        else { double r = e == 1 ? 3.9 : 3.4; oval(x - 0.3, y, r, r, LOOK ? 0xff2230 : 0x9c7a33, 0.6); oval(x - 0.3, y, e == 1 || LOOK ? 1.5 : 2.7, e == 1 ? 1.9 : 2.8, 0x15100e, 0); oval(x - 1.4, y - 1.3, 1, 1, LOOK ? 0xffb0a0 : 0xffffff, 0); if (!LOOK) oval(x + 0.8, y + 1.2, 0.5, 0.5, 0xffffff, 0);
            if (e == 2 || e == 3) line((V){ x - 3.6, y - 3.4 + (k ? 1.8 : -0.4) }, (V){ x + 3.6, y - 3.4 + (k ? -0.4 : 1.8) }, 1.6, C_DARK2); }
        CGContextBeginPath(C); CGContextAddEllipseInRect(C, CGRectMake(x - 6, y - 5.8, 12, 11.6)); strokec(C_GLAS); CGContextSetLineWidth(C, 1.8); CGContextStrokePath(C);
        for (int z = 0; z < 5; z++) { double a = z * 1.26 + k; oval(x + 6 * cos(a), y + 5.8 * sin(a), 0.75, 0.75, C_GLAS2, 0); }
        strand(x - 3.6, y - 2.4, x - 2.8, y - 3.8, x - 1.2, y - 4.2, 0.8, 0xffffff);
    }
    strand(-1.2, -0.4, -0.4, -1.8, 0.2, -0.4, 1.7, C_GLAS); line((V){ 11.4, 0 }, (V){ 14.6, -1 }, 1.7, C_GLAS); line((V){ -12.4, 0 }, (V){ -14.4, -0.8 }, 1.7, C_GLAS);
    static const V no[] = { { -2, 6 }, { 1.2, 6 }, { -0.4, 7.8 } }; poly(no, 3, C_PINK, 0.4);
    if (e == 1) oval(-0.4, 10.6, 1.7, 2, 0x5a2626, 0.4);
    else { double d = e == 5 || e == 0 ? 1.4 : -1.2, y = 9.4; if (e == 2 || e == 3) y = 10.8; line((V){ -0.4, 7.8 }, (V){ -0.4, 9.2 }, 0.8, C_OUT); strand(-3.8, y, -2, y + d * 1.4, -0.4, 9.2, 1.0, C_OUT); strand(-0.4, 9.2, 1.2, y + d * 1.4, 3, y, 1.0, C_OUT); }
    if (e == 5) { oval(-10.6, 6.8, 1.7, 1, 0xf2a08c, 0); oval(9.6, 6.8, 1.7, 1, 0xf2a08c, 0); }
    CGContextRestoreGState(C);
}
static void draw_torso(const Pose *P, const Skel *s)
{
    if (ONLY >= 0 && ONLY != P_TORSO) return;
    at(P->hip, P->lean);
    static const double b[][2] = { { -7, -36 }, { 7.4, -36 }, { 13.4, -30 }, { 14.4, -16 }, { 15.6, -3 }, { 11, 4 }, { 0, 5 }, { -11, 4 }, { -15, -3 }, { -13.8, -16 }, { -12.8, -30 } }; shag(b, 11, 3, 1.3, C_SKIN, OL);
    static const double sd[][2] = { { 12.6, -24 }, { 13, -14 }, { 14.2, -2 }, { 9, 3 }, { 8, -10 } }; blob(sd, 5, C_SKIN2, 0);
    static const double ch[][2] = { { -10, -37 }, { 0, -39 }, { 10.4, -37 }, { 11.6, -26 }, { 9, -14 }, { 5.4, -4 }, { 0, -0.6 }, { -5.4, -4 }, { -9.4, -14 }, { -11.6, -26 } }; shag(ch, 10, 3, 1.6, C_WHITE, 0.6);
    strand(-8, -28, -8.4, -20, -6, -13, 1.0, C_WHT2); strand(8.4, -28, 8.6, -20, 6.2, -13, 1.0, C_WHT2); strand(-2.4, -8, -1, -5, 1.6, -7, 1.0, C_WHT2);
    static const V kn[] = { { -3, -35 }, { 3.4, -35 }, { 2.2, -29.6 }, { -1.8, -29.6 } }, ti[] = { { -1.8, -29.6 }, { 2.2, -29.6 }, { 5.2, -16 }, { 0.4, -11 }, { -4.6, -16 } }; if (!LOOK) { poly(ti, 5, C_TIE, 0.9); poly(kn, 4, C_TIE, 0.9);
    CGContextSaveGState(C); path_poly(ti, 5); CGContextClip(C); for (int k = -2; k <= 2; k++) { line((V){ k * 2.6, -30 }, (V){ k * 2.6, -10 }, 0.45, C_TIE2); line((V){ -6, -27 + k * 3.6 + 7 }, (V){ 6, -27 + k * 3.6 + 7 }, 0.45, C_TIE2); } CGContextRestoreGState(C); }
    CGContextRestoreGState(C);
}
static void draw_arm(const Pose *P, const Skel *s, int i)
{
    if (ONLY >= 0 && ONLY != P_ARMF + i) return;
    V u = dirv(P->arm[i][0]), f = dirv(P->arm[i][1]), q = { f.y, -f.x }; uint32_t c = i ? C_SKIN : C_SKIN2, h = i ? C_WHITE : C_WHT2; V g = vadd(s->glove[i], f, 0.4);
    circle(g, 4.8, h); capsule(s->el[i], vadd(s->wr[i], f, 0.4), 8.6, c); capsule(s->sh[i], s->el[i], 9.4, c); line(s->el[i], vadd(s->el[i], f, 5), 8, c);
    for (int k = -1; k <= 1; k += 2) line(vadd(vadd(g, f, 1.6), q, k * 1.6), vadd(vadd(g, f, 4), q, k * 1.6), 0.8, C_OUT);
    if (i) { V up = { u.y, -u.x }; line(vadd(vadd(s->sh[i], u, 2), up, -2.4), vadd(vadd(s->el[i], u, -2), up, -2.4), 1.2, C_ORG3); line(vadd(vadd(s->el[i], f, 3), q, 0.6), vadd(vadd(s->el[i], f, 3), q, 3.6), 1.2, C_SKIN2); line(vadd(vadd(s->el[i], f, 6.4), q, 0.6), vadd(vadd(s->el[i], f, 6.4), q, 3.4), 1.2, C_SKIN2); }
}
static void draw_leg(const Pose *P, const Skel *s, int i)
{
    if (ONLY >= 0 && ONLY != P_LEGF + i) return;
    V a = s->hipj[i], k = s->knee[i], n = s->ank[i];
    V t = { k.x - a.x, k.y - a.y }, d = { n.x - k.x, n.y - k.y }; double lt = hypot(t.x, t.y), ld = hypot(d.x, d.y); t.x /= lt; t.y /= lt; d.x /= ld; d.y /= ld;
    V pd = { d.y, -d.x }, pt = { t.y, -t.x }; (void)pt;
    double f = P->foot[i], cf = cos(f), sf = sin(f);
    V heel = { n.x + 6.4 * cf, n.y + 1.5 + 6.4 * sf }, toe = { n.x - 8.6 * cf, n.y + 1.5 - 8.6 * sf };
    block(heel, toe, 7.2, 2.4, C_SHOE, OL);
    line(vadd(heel, (V){ -0.8 * cf, 1.4 }, 1), vadd(toe, (V){ 1.8 * cf, 1.4 }, 1), 0.9, C_SHOE2);
    uint32_t c = i ? C_SKIN : C_SKIN2, h = i ? C_WHITE : C_WHT2;
    capsule(vadd(k, d, 0), vadd(n, d, -1), 9.4, h); capsule(vadd(a, t, ONLY >= 0 ? 4 : 1), k, 11.4, c); line(k, vadd(k, d, 6), 8.4, c); line(vadd(k, d, 6), vadd(k, d, 7.6), 8.2, c);
    for (int m = -1; m <= 1; m++) { V z = vadd(vadd(k, d, 11), pd, m * 2.8); line(z, vadd(z, d, 2.6), 1.4, c); }
    if (i) { line(vadd(vadd(a, t, 6), pt, -3), vadd(vadd(k, t, -3), pt, -3), 1.3, C_ORG3); line(vadd(vadd(k, t, -7), pt, 1), vadd(vadd(k, t, -7), pt, 4.2), 1.2, C_SKIN2); }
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
        fprintf(o, "/* generated by tools/gurt_render.m: Gurt's frames, ragdoll parts and joint tables (run-length words, like frames_z.c) */\n#pragma once\n");
        fprintf(o, "static const uint32_t %s_W[%d] = {", LOOK ? "GURTB" : "GURT", NW);
        for (int i = 0; i < NW; i++) fprintf(o, "%s0x%x,", i % 14 ? "" : "\n", W_[i]);
        fprintf(o, "\n};\nstatic const FrameSet %s_FS = {\n  .words = %d,\n  .off = {", LOOK ? "GURTB" : "GURT", NW);
        for (int fi = 0; fi < 2; fi++) { fprintf(o, "{"); for (int f = 0; f < FCOUNT; f++) fprintf(o, "%d,", off[fi][f]); fprintf(o, "},"); }
        fprintf(o, "},\n  .head = {");
        for (int fi = 0; fi < 2; fi++) { fprintf(o, "{"); for (int f = 0; f < FCOUNT; f++) fprintf(o, "{%d,%d},", head[fi][f][0], head[fi][f][1]); fprintf(o, "},"); }
        fprintf(o, "},\n  .grab_y10 = 310, .head_r10 = 150, .head_top10 = 190, .half_w = 20,\n  .joint = {");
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
