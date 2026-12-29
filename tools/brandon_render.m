/* brandon_render: draws Brandon again, larger and cleaner: long messy brown hair falling over one eye, a tired freckled face, a chunky
   olive turtleneck with sleeves over his hands, and baggy blue-grey jeans over dark sneakers.
   Same skeleton, poses and output as the other tools/_render.m files; writes src/brandon_data.h.
     clang -fobjc-arc -framework Cocoa tools/brandon_render.m -o /tmp/brandon_render && /tmp/brandon_render src/brandon_data.h [sheet.png] */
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
#define C_OUT   0x17120f
#define C_SKIN  0xf5d2b5
#define C_SKIN2 0xdcab8b
#define C_HAIR  0x56392f
#define C_HAIR2 0x3a2520
#define C_HAIR3 0x865c4b
#define C_KNIT  0x74745f
#define C_KNIT2 0x57584a
#define C_KNIT3 0x92927a
#define C_JEAN  0x5b6582
#define C_JEAN2 0x434b64
#define C_JEAN3 0x7e89a8
#define C_WHITE 0xf7f5f0
#define C_SHOE  0x2f3039
#define C_SHOE2 0xd9d9de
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
static const double TORSO = 35, UARM = 14, FARM = 11, THIGH = 20.5, SHIN = 20.5, HK = 1.02;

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
    s->hc = (V){ s->neck.x - sin(s->hang) * 13.4, s->neck.y - cos(s->hang) * 13.4 + p->hdy };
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
static void draw_back(const Pose *P, const Skel *s) { (void)P; (void)s; }
static void draw_head(const Pose *P, const Skel *s)
{
    if (ONLY >= 0 && ONLY != P_HEAD) return;
    in_head(s);
    int e = P->expr;
    /* the long hair behind, ending in uneven points on his shoulders */
    static const V bl[] = { { -11, -6 }, { -15, 4 }, { -14.6, 14 }, { -17, 22 }, { -12.4, 20 }, { -10.6, 25 }, { -7.4, 18.6 }, { -6.6, 12 } }, br[] = { { 11, -6 }, { 16, 4 }, { 15.6, 14 }, { 18, 21.4 }, { 13.4, 20 }, { 11, 25.4 }, { 8, 19 }, { 6.6, 12 } }; poly(bl, 8, C_HAIR2, 0.95); poly(br, 8, C_HAIR2, 0.95);
    static const double fc[][2] = { { -11.6, -5 }, { 0, -9 }, { 11.6, -5 }, { 11.6, 5 }, { 7, 12 }, { -1, 14.4 }, { -8, 12 }, { -11.8, 5 } }; blob(fc, 8, C_SKIN, 0.95);
    static const double sd[][2] = { { 11, -2 }, { 11, 5 }, { 6.6, 11.4 }, { -1, 13.8 }, { 5, 8 }, { 7, 1 } }; blob(sd, 6, C_SKIN2, 0);
    /* tired eyes with bags; the back one hides under the fringe */
    for (int k = 0; k < 2; k++) {
        double x = k ? 4.6 : -5.8, y = 1.6;
        if (e == 4 || e == 6) strand(x - 3, y + 0.4, x, y + 2, x + 3, y + 0.4, 1.3, C_OUT);
        else if (e == 5) strand(x - 3, y + 1.6, x, y - 1.8, x + 3, y + 1.6, 1.3, C_OUT);
        else {
            double r = e == 1 ? 3.5 : 3; oval(x, y, 3, r, C_WHITE, 0.6); oval(x - 0.5, y + 0.3, 1.9, e == 1 ? 1.9 : 2.3, 0x6a4430, 0); oval(x - 0.5, y + 0.3, 1, 1.2, C_OUT, 0); oval(x - 1.2, y - 0.6, 0.65, 0.65, 0xffffff, 0);
            if (e != 1) { static const V ld[] = { { -3.6, -3.8 }, { 3.6, -3.8 }, { 3.4, -0.9 }, { -3.4, -0.9 } }; V q[4]; for (int i = 0; i < 4; i++) q[i] = (V){ ld[i].x + x, ld[i].y + y }; path_poly(q, 4); fillc(C_SKIN); CGContextFillPath(C); }
            strand(x - 3.6, y + (e == 1 ? -2.4 : -0.5), x, y + (e == 1 ? -4.8 : -1.6), x + 3.6, y + (e == 1 ? -2.4 : -0.5), 1.3, C_OUT);
        }
        if (e != 5) strand(x - 2.4, y + 4.4, x, y + 5.4, x + 2.4, y + 4.4, 0.8, 0xc78f78);
        if (e == 2 || e == 3) line((V){ x - 3, y - 5.4 + (k ? 1.4 : 0) }, (V){ x + 3, y - 5.4 + (k ? 0 : 1.4) }, 1.1, C_HAIR2);
    }
    for (int k = 0; k < 7; k++) { static const double fr[7][2] = { { -9.4, 6.6 }, { -7.4, 7.8 }, { -5.2, 7.6 }, { -2.8, 5.6 }, { 1.4, 6.6 }, { 3.4, 7.8 }, { 5.4, 7.2 } }; oval(fr[k][0], fr[k][1], 0.45, 0.45, 0xbf7f60, 0); }
    if (e == 5) { oval(-8, 7, 2, 1, 0xf0a090, 0); oval(5.6, 7, 2, 1, 0xf0a090, 0); }
    strand(-1.8, 4.6, -2.8, 6.2, -1.6, 6.6, 0.8, 0xc08468);
    if (e == 1) oval(-1.4, 10.4, 1.6, 2, 0x5a2626, 0.5);
    else if (e == 5) strand(-4, 9.6, -1.4, 12, 1.4, 9.6, 1.1, 0x5a2c26);
    else strand(-3.6, 10.6, -1.2, 9.6, 1.2, 10.4, 1.1, 0x5a2c26);
    /* the mop: soft crown, choppy fringe, a heavy lock across the back eye */
    static const V hr[] = { { -13, 2 }, { -15.4, 11 }, { -16.4, 0 }, { -15.8, -9 }, { -11.6, -16 }, { -5.4, -19.4 }, { -5.8, -23 }, { -1.4, -20.4 }, { 3.4, -23.4 }, { 4, -20 }, { 10.4, -17.6 }, { 15.4, -10.6 }, { 16.8, -1 }, { 16.4, 9 }, { 13.4, 16 }, { 12.4, 8 }, { 10.2, 12.6 }, { 8.4, 5.6 }, { 6, 10 }, { 4, 3 }, { 2, 6 }, { 0.4, -2 }, { -2.2, 0.6 }, { -3.6, -4.4 }, { -6.4, -0.8 }, { -8, -5 }, { -10.6, 0.6 }, { -11.6, -3 } };
    poly(hr, 28, C_HAIR, 0.95);
    static const double sh[][2] = { { 15.4, -6 }, { 15.8, 4 }, { 13.4, 12 }, { 12, 3 }, { 9, -6 }, { 10, -14 } }; blob(sh, 6, 0x493027, 0);
    strand(-12.8, -7, -9.4, -14.4, -2, -16.4, 1.7, C_HAIR3); strand(-9, -8, -5.4, -12.8, 1, -13.6, 1.2, C_HAIR3); strand(4, -16, 9.4, -13.4, 11.6, -6, 1.3, C_HAIR3);
    strand(0.6, -11, 4, -6, 5.4, 4, 1.0, C_HAIR2); strand(3.6, -11, 8, -5, 8.8, 3, 1.0, C_HAIR2); strand(-3, -11, -4.4, -8, -4, -5, 0.9, C_HAIR2); strand(-8, -10, -9.6, -6, -9.6, -3, 0.9, C_HAIR2); strand(-14, -5, -14.6, 0, -14.4, 5, 0.9, C_HAIR2);
    CGContextRestoreGState(C);
}
static void draw_torso(const Pose *P, const Skel *s)
{
    if (ONLY >= 0 && ONLY != P_TORSO) return;
    at(P->hip, P->lean);
    static const V hp[] = { { -11, -6 }, { 11.4, -6 }, { 12.8, 4 }, { -12.4, 4 } }; poly(hp, 4, C_JEAN2, OL);
    static const double kn[][2] = { { -7, -35 }, { 0, -36 }, { 7.4, -35 }, { 14.4, -32.4 }, { 14.4, -20 }, { 15.6, -6 }, { 14.6, 0 }, { 6, 1 }, { -6, 1 }, { -14.2, 0 }, { -15, -6 }, { -13.8, -20 }, { -14, -32.4 } }; blob(kn, 13, C_KNIT, OL);
    static const double sd[][2] = { { 13.6, -26 }, { 13.6, -18 }, { 14.8, -6 }, { 14, -0.8 }, { 4, 0.2 }, { 8, -8 }, { 9.6, -18 } }; blob(sd, 7, C_KNIT2, 0);
    /* cable knit down the front, ribbed hem */
    for (int k = 0; k < 5; k++) { double y = -28 + k * 4.8; strand(-2, y, 2.6, y + 1.2, 2, y + 4.8, 1.0, C_KNIT3); strand(2, y, -2.6, y + 1.2, -2, y + 4.8, 1.0, C_KNIT2); }
    strand(-6.4, -29, -6, -16, -6.6, -4, 0.8, C_KNIT2); strand(6.6, -29, 6.4, -16, 7, -4, 0.8, 0x4a4b3f); strand(-10.4, -28, -10, -16, -11, -5, 1.0, C_KNIT3);
    strand(-14.4, -3.6, 0, -2.4, 14.8, -3.6, 0.9, 0x4a4b3f); for (int k = -6; k <= 6; k++) line((V){ k * 2.1, -2.2 }, (V){ k * 2.1, 0 }, 0.7, 0x4a4b3f);
    /* the rolled neck */
    block((V){ 0.2, -38.4 }, (V){ 0.2, -34.4 }, 13, 2, C_KNIT, OL); for (int k = -2; k <= 2; k++) line((V){ 0.2 + k * 2.4, -38 }, (V){ 0.2 + k * 2.4, -33.8 }, 0.8, C_KNIT2);
    CGContextRestoreGState(C);
}
static void draw_arm(const Pose *P, const Skel *s, int i)
{
    if (ONLY >= 0 && ONLY != P_ARMF + i) return;
    V u = dirv(P->arm[i][0]), f = dirv(P->arm[i][1]), q = { f.y, -f.x };
    uint32_t c = i ? C_KNIT : C_KNIT2, c2 = i ? C_KNIT2 : 0x424339; V g = vadd(s->glove[i], f, 1.6);
    for (int k = -1; k <= 1; k++) capsule(vadd(g, q, k * 2), vadd(vadd(g, f, 2), q, k * 2), 1.8, i ? C_SKIN : C_SKIN2);         /* fingertips under a long sleeve */
    capsule(s->el[i], vadd(s->wr[i], f, 0.6), 10.4, c); block(vadd(s->wr[i], f, 0.4), vadd(s->wr[i], f, 3.6), 9.4, 1.6, c, OL);
    for (int k = -1; k <= 1; k++) line(vadd(vadd(s->wr[i], f, 1), q, k * 2.6), vadd(vadd(s->wr[i], f, 4), q, k * 2.6), 0.7, c2);
    capsule(s->sh[i], s->el[i], 10.6, c); line(s->el[i], vadd(s->el[i], f, 5), 9.4, c);
    line(vadd(vadd(s->sh[i], u, 2), q, -2.8), vadd(vadd(s->el[i], u, -1), q, -2.8), 1.0, i ? C_KNIT3 : C_KNIT); strand(s->el[i].x + q.x * 3.6, s->el[i].y + q.y * 3.6, s->el[i].x + q.x, s->el[i].y + q.y + 1, s->el[i].x - q.x * 1.6 + f.x * 2, s->el[i].y - q.y * 1.6 + f.y * 2, 0.8, c2);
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
    uint32_t c = i ? C_JEAN : C_JEAN2, c2 = i ? C_JEAN2 : 0x323950;
    V fl[] = { vadd(k, pd, -5.6), vadd(k, pd, 5.6), vadd(vadd(n, d, 1.6), pd, 8), vadd(vadd(n, d, 0.4), pd, 2.6), vadd(vadd(n, d, 1.8), pd, -2), vadd(vadd(n, d, 1), pd, -7.8) }; poly(fl, 6, c, OL);
    block(vadd(a, t, ONLY >= 0 ? 3 : i ? 2 : -1), vadd(k, t, 2), 12.2, 3.2, c, OL);
    block(vadd(k, d, -2.6), vadd(k, d, 5), 11, 2.2, c, 0);
    line(vadd(vadd(k, d, 9), pd, -4), vadd(vadd(k, d, 11), pd, 1.4), 0.9, c2); line(vadd(vadd(k, d, 13), pd, 5), vadd(vadd(k, d, 14.6), pd, 0), 0.9, c2); line(vadd(k, pd, -3.4), vadd(vadd(k, d, 1.6), pd, 1), 0.9, c2);
    if (i) { line(vadd(vadd(a, t, 7), pt, -3.6), vadd(vadd(k, t, -3), pt, -3.4), 1.3, C_JEAN3); line(vadd(vadd(k, d, 3), pd, -3.2), vadd(vadd(k, d, 8), pd, -3.8), 1.2, C_JEAN3); }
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
        fprintf(o, "/* generated by tools/brandon_render.m: Brandon's frames, ragdoll parts and joint tables (run-length words, like frames_z.c) */\n#pragma once\n");
        fprintf(o, "static const uint32_t BRANDON_W[%d] = {", NW);
        for (int i = 0; i < NW; i++) fprintf(o, "%s0x%x,", i % 14 ? "" : "\n", W_[i]);
        fprintf(o, "\n};\nstatic const FrameSet BRANDON_FS = {\n  .words = %d,\n  .off = {", NW);
        for (int fi = 0; fi < 2; fi++) { fprintf(o, "{"); for (int f = 0; f < FCOUNT; f++) fprintf(o, "%d,", off[fi][f]); fprintf(o, "},"); }
        fprintf(o, "},\n  .head = {");
        for (int fi = 0; fi < 2; fi++) { fprintf(o, "{"); for (int f = 0; f < FCOUNT; f++) fprintf(o, "{%d,%d},", head[fi][f][0], head[fi][f][1]); fprintf(o, "},"); }
        fprintf(o, "},\n  .grab_y10 = 310, .head_r10 = 123, .head_top10 = 156, .half_w = 20,\n  .joint = {");
        for (int fi = 0; fi < 2; fi++) { fprintf(o, "{"); for (int f = 0; f < FCOUNT; f++) { fprintf(o, "{"); for (int k = 0; k < J_COUNT; k++) fprintf(o, "{%d,%d},", jt[fi][f][k][0], jt[fi][f][k][1]); fprintf(o, "},"); } fprintf(o, "},"); }
        fprintf(o, "},\n  .loff = {");
        for (int r = 0; r < 6; r++) { fprintf(o, "{"); for (int l = 0; l < P_COUNT; l++) fprintf(o, "%d,", loff[r][l]); fprintf(o, "},"); }
        fprintf(o, "},\n  .ljoint = {");
        for (int r = 0; r < 6; r++) { fprintf(o, "{"); for (int j = 0; j < 5; j++) fprintf(o, "{%d,%d},", lj[r][j][0], lj[r][j][1]); fprintf(o, "},"); }
        fprintf(o, "},\n  .rigid = 0, .acc_r10 = 111, .acc_top10 = 123, .acc_eye10 = 10,\n};\n");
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
