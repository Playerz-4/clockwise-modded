/* trey_render: draws Trey from their Roblox avatar: a blocky body turned three-quarters, green leafy hair, two tall black
   crown spikes, a neon visor band over silver shades, a black jacket with neon trim over a green shirt, and green flame
   gloves. Same skeleton, poses and output as the other tools/_render.m files; writes src/trey_data.h.
     clang -fobjc-arc -framework Cocoa tools/trey_render.m -o /tmp/trey_render && /tmp/trey_render src/trey_data.h [sheet.png] */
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
#define C_OUT   0x0a0c0e
#define C_SKIN  0x744a2c
#define C_SKIN2 0x57351e
#define C_BLACK 0x1d2024
#define C_BLK2  0x33383e
#define C_BLK3  0x121417
#define C_NEON  0x35ee35
#define C_NEON2 0x1fae2a
#define C_SHIRT 0x19b52c
#define C_SHIRT2 0x0f8a20
#define C_LEAF  0x23b32c
#define C_LEAF2 0x0f7a1c
#define C_LEAF3 0x5ff05a
#define C_FIRE  0x0f8a30
#define C_FIRE2 0x0a5f22
#define C_FIRE3 0x2ed654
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
__attribute__((unused)) static void star4(double x, double y, double r, double w, uint32_t col, double ol)
{
    CGContextBeginPath(C);
    for (int i = 0; i < 8; i++) { double a = i * M_PI / 4, q = i & 1 ? w : r; if (i) CGContextAddLineToPoint(C, x + q * sin(a), y - q * cos(a)); else CGContextMoveToPoint(C, x, y - q); }
    CGContextClosePath(C); CGPathRef p = CGContextCopyPath(C);
    if (ol > 0) { CGContextSetLineJoin(C, kCGLineJoinMiter); CGContextSetLineWidth(C, 2 * ol); strokec(C_OUT); CGContextStrokePath(C); CGContextAddPath(C, p); }
    fillc(col); CGContextFillPath(C); CGPathRelease(p);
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
__attribute__((unused)) static void bud(double x, double y)
{
    block((V){ x, y }, (V){ x + 0.4, y + 7.5 }, 2.2, 1.0, 0xffffff, 0.8);
    CGContextBeginPath(C); CGContextAddEllipseInRect(C, CGRectMake(x - 2, y - 2, 4.2, 4.2)); CGContextSetLineWidth(C, 0.8); strokec(C_OUT); fillc(0xffffff); CGContextDrawPath(C, kCGPathFillStroke);
}
static void draw_head(const Pose *P, const Skel *s)
{
    if (ONLY >= 0 && ONLY != P_HEAD) return;
    CGContextSaveGState(C);
    CGContextTranslateCTM(C, s->hc.x, s->hc.y); CGContextRotateCTM(C, -s->hang); CGContextScaleCTM(C, HK, HK);
    static const Lock back[] = { { 9, -5, 14.4, 4.5, 9, -2, C_LEAF2 }, { -9, -5, -13.6, 2.5, 8, 1.6, C_LEAF2 } };
    locks(back, 2, 0.95);
    /* the face */
    CGPathRef rr = CGPathCreateWithRoundedRect(CGRectMake(-12, -12, 24, 25), 6.5, 6.5, NULL);
    CGContextAddPath(C, rr); CGContextSetLineWidth(C, 1.9); strokec(C_OUT); CGContextStrokePath(C);
    CGContextAddPath(C, rr); fillc(C_SKIN); CGContextFillPath(C);
    CGContextSaveGState(C); CGContextAddPath(C, rr); CGContextClip(C);
    fillc(C_SKIN2); CGContextSetAlpha(C, 0.55); CGContextFillRect(C, CGRectMake(9.4, -12, 4, 26)); CGContextFillRect(C, CGRectMake(-12, 11.4, 24, 3)); CGContextSetAlpha(C, 1);
    CGContextRestoreGState(C); CGPathRelease(rr);
    /* leafy hair, a pile of pointed leaves */
    static const Lock mop[] = { { 0, -9.6, 0.1, -9.7, 17, 0, C_LEAF }, { -5, -9, -5.1, -9.1, 13, 0, C_LEAF }, { 5, -9, 5.1, -9.1, 13, 0, C_LEAF },
        { -9.5, -9, -15.8, -13, 5.6, 0.8, C_LEAF2 }, { -6, -13, -10.6, -19.6, 5.6, -0.8, C_LEAF }, { -2, -15, -3.8, -22, 5.6, -0.6, C_LEAF2 }, { 2.4, -15, 3.6, -22.4, 5.6, 0.6, C_LEAF },
        { 6.6, -13.6, 10.8, -19.6, 5.6, 0.8, C_LEAF2 }, { 10, -10, 16.4, -13.8, 5.6, -0.8, C_LEAF }, { 11.4, -6, 17.4, -5.4, 5.2, 0.8, C_LEAF2 }, { -11, -6, -16.6, -5.2, 5, -0.8, C_LEAF },
        { 11.6, -3, 15.6, 2.4, 5, -0.6, C_LEAF } };
    locks(mop, 12, 0.9);
    strand(-6.6, -13.6, -8.2, -16, -9.6, -18, 0.8, C_LEAF3); strand(2.6, -15.4, 3, -18, 3.4, -20.4, 0.8, C_LEAF3); strand(10.6, -10.4, 13, -12, 14.8, -13, 0.8, C_LEAF3);
    strand(-2.4, -15.4, -3, -18, -3.6, -20, 0.8, C_LEAF); strand(7, -14, 8.6, -16.6, 10, -18.4, 0.8, C_LEAF); strand(-12, -6, -14, -5.8, -15.4, -5.4, 0.8, C_LEAF3);
    /* the crown: two tall thin spikes, in front of the hair */
    for (int k = 0; k < 2; k++) {
        double d = k ? 1 : -1, x = k ? 11.6 : -12.2;
        CGContextBeginPath(C); CGContextMoveToPoint(C, x - d * 2.4, -7); CGContextAddQuadCurveToPoint(C, x - d * 0.4, -20, x + d * 2.6, -34);
        CGContextAddQuadCurveToPoint(C, x + d * 3.4, -18, x + d * 2.4, -5); CGContextClosePath(C);
        CGContextSetLineJoin(C, kCGLineJoinRound); CGContextSetLineWidth(C, 1.6); strokec(C_OUT); fillc(C_BLK2); CGContextDrawPath(C, kCGPathFillStroke);
        strand(x + d * 1.4, -9, x + d * 2.2, -18, x + d * 2.5, -29, 0.8, k ? C_NEON2 : C_NEON);
    }
    /* the shades: one dark lens swept out to a point at each temple */
    static const V sh[] = { { -17, -4.6 }, { -1.3, -1 }, { 15.6, -4.6 }, { 11, 4.8 }, { 5.6, 5.4 }, { -1.3, 3 }, { -8.4, 5.4 }, { -12.6, 4.8 } };
    path_poly(sh, 8); CGContextSetLineJoin(C, kCGLineJoinRound); CGContextSetLineWidth(C, 1.7); strokec(C_OUT); fillc(0x1a1f23); CGContextDrawPath(C, kCGPathFillStroke);
    CGContextSaveGState(C); path_poly(sh, 8); CGContextClip(C);
    static const double gl[][3] = { { -11.4, 3.0, 0xc9d2d8 }, { -7, 1.1, 0x8d989f }, { 4.4, 3.0, 0xc9d2d8 }, { 8.8, 1.1, 0x8d989f } };
    for (int k = 0; k < 4; k++) { double x = gl[k][0], w = gl[k][1]; V v[4] = { { x + 3.2, -4 }, { x + 3.2 + w, -4 }, { x + w - 0.8, 7 }, { x - 0.8, 7 } }; path_poly(v, 4); fillc((uint32_t)gl[k][2]); CGContextFillPath(C); }
    CGContextRestoreGState(C);
    /* the visor: dark band, a neon panel each side, and the neon gem with its black three-pointed mark */
    static const V band[] = { { -14, -9.4 }, { -5.6, -12.6 }, { 3, -12.6 }, { 12.8, -9.4 }, { 12.2, -4 }, { 3, -0.2 }, { -5.6, -0.2 }, { -13.6, -4 } };
    path_poly(band, 8); CGContextSetLineWidth(C, 1.6); strokec(C_OUT); fillc(C_BLK2); CGContextDrawPath(C, kCGPathFillStroke);
    static const V pl[] = { { -13.2, -8.6 }, { -8.2, -10.4 }, { -9.7, -6.4 }, { -8.2, -2.4 }, { -12.9, -4.4 } }, pr[] = { { 12, -8.6 }, { 5.6, -10.4 }, { 7.1, -6.4 }, { 5.6, -2.4 }, { 11.6, -4.4 } };
    path_poly(pl, 5); fillc(C_NEON); CGContextFillPath(C); path_poly(pr, 5); CGContextFillPath(C);
    static const V gem[] = { { -4.8, -11.6 }, { 2.2, -11.6 }, { 5.7, -6.4 }, { 2.2, -1.2 }, { -4.8, -1.2 }, { -8.3, -6.4 } };
    path_poly(gem, 6); fillc(0x5cff50); CGContextFillPath(C);
    CGContextBeginPath(C); CGContextMoveToPoint(C, -5.6, -9.4); CGContextAddQuadCurveToPoint(C, -1.3, -8, 3, -9.4); CGContextAddQuadCurveToPoint(C, 0, -7, -1.3, -2.6); CGContextAddQuadCurveToPoint(C, -2.6, -7, -5.6, -9.4); CGContextClosePath(C);
    fillc(0x0d1012); CGContextFillPath(C);
    /* mouth */
    strokec(C_OUT); CGContextSetLineCap(C, kCGLineCapRound); CGContextSetLineWidth(C, 1.1); CGContextBeginPath(C);
    switch (P->expr) {
        case 1: CGContextAddEllipseInRect(C, CGRectMake(-6, 5.4, 6.4, 5.8)); fillc(0x5a2530); CGContextDrawPath(C, kCGPathFillStroke); break;
        case 3: strand(-7, 9, -3, 7.2, 2, 8.8, 1.2, C_OUT); break;
        case 4: strand(-5, 8.6, -3, 9.6, -0.6, 8.6, 1.2, C_OUT); break;
        case 2: strand(-6.4, 9.2, -2, 9.2, 1.8, 9.2, 1.4, C_OUT); break;
        case 5: CGContextMoveToPoint(C, -7, 7.4); CGContextAddLineToPoint(C, 3, 7.4); CGContextAddQuadCurveToPoint(C, 2, 12.4, -2, 12.4); CGContextAddQuadCurveToPoint(C, -6, 12.4, -7, 7.4); CGContextClosePath(C);
                fillc(0xffffff); CGContextDrawPath(C, kCGPathFillStroke); break;
        default: strand(-6.2, 7.6, -2, 12.6, 2.2, 7.6, 1.5, C_OUT);
    }
    CGContextRestoreGState(C);
}
static void draw_torso(const Pose *P, const Skel *s)
{
    if (ONLY >= 0 && ONLY != P_TORSO) return;
    /* torso-local: x across (front = -x), y up from the hip */
    CGContextSaveGState(C); CGContextTranslateCTM(C, P->hip.x, P->hip.y); CGContextRotateCTM(C, -P->lean); CGContextScaleCTM(C, 1, 1);
    double top = -TORSO + 0.5, bot = 2.5;
    CGPathRef b = CGPathCreateWithRoundedRect(CGRectMake(-14.5, top, 30, bot - top), 2.6, 2.6, NULL);
    CGContextAddPath(C, b); CGContextSetLineWidth(C, 2 * OL); strokec(C_OUT); CGContextStrokePath(C);
    CGContextAddPath(C, b); fillc(C_BLACK); CGContextFillPath(C);
    CGContextSaveGState(C); CGContextAddPath(C, b); CGContextClip(C);
    /* the green shirt in the open jacket */
    static const V sh[] = { { -7.4, -36 }, { 5.2, -36 }, { 3.6, -24 }, { 4.2, 4 }, { -5.8, 4 }, { -5.6, -24 } };
    path_poly(sh, 6); fillc(C_SHIRT); CGContextFillPath(C);
    strand(-3.6, -28, -2.6, -20, -3.8, -12, 1.1, C_SHIRT2); strand(1.4, -24, 0.2, -16, 1.8, -7, 1.1, C_SHIRT2); strand(-6, -35.4, -1, -31.6, 4, -35.4, 1.1, C_SHIRT2);
    fillc(C_BLK3); CGContextFillRect(C, CGRectMake(12.4, top, 4, 40));
    /* neon hem */
    fillc(C_NEON); CGContextFillRect(C, CGRectMake(-15, -3.4, 9.2, 2.2)); CGContextFillRect(C, CGRectMake(4.2, -3.4, 8.2, 2.2)); fillc(C_NEON2); CGContextFillRect(C, CGRectMake(12.4, -3.4, 4, 2.2));
    CGContextRestoreGState(C); CGPathRelease(b);
    strand(-5.7, -22, -5.7, -10, -5.8, 2, 1.1, C_OUT); strand(4, -22, 4, -10, 4.2, 2, 1.1, C_OUT);
    /* lapels edged in neon */
    static const V l1[] = { { -9.2, -34.4 }, { -5.4, -34.4 }, { -5.5, -20 }, { -10.2, -27 }, { -8.6, -29.4 } }, l2[] = { { 7.6, -34.4 }, { 3.8, -34.4 }, { 3.9, -20 }, { 9, -27 }, { 7.2, -29.4 } };
    poly(l1, 5, C_BLK2, 0.5); poly(l2, 5, C_BLK2, 0.5);
    strand(-9.2, -34, -8.9, -31, -8.7, -29.4, 0.9, C_NEON); strand(-8.7, -29.4, -9.4, -28.2, -10.2, -27, 0.9, C_NEON); strand(-10.2, -27, -8, -23.6, -5.7, -20.2, 0.9, C_NEON);
    strand(7.6, -34, 7.3, -31, 7.3, -29.4, 0.9, C_NEON); strand(7.3, -29.4, 8.1, -28.2, 9, -27, 0.9, C_NEON); strand(9, -27, 6.4, -23.6, 4.1, -20.2, 0.9, C_NEON);
    /* chest pocket flaps and slanted side pockets */
    static const V p1[] = { { -13, -20.4 }, { -7.4, -19.6 }, { -7.6, -17.6 }, { -10.2, -15.8 }, { -12.8, -18.2 } }, p2[] = { { 11.4, -20.4 }, { 5.8, -19.6 }, { 6, -17.6 }, { 8.6, -15.8 }, { 11.2, -18.2 } };
    path_poly(p1, 5); fillc(C_NEON2); CGContextFillPath(C); path_poly(p2, 5); CGContextFillPath(C);
    line((V){ -12.8, -20 }, (V){ -7.6, -19.3 }, 0.9, C_NEON); line((V){ 11.2, -20 }, (V){ 6, -19.3 }, 0.9, C_NEON);
    line((V){ -11.8, -7 }, (V){ -8.6, -12 }, 1.2, C_NEON2); line((V){ 10.2, -7 }, (V){ 7, -12 }, 1.2, C_NEON2);
    CGContextRestoreGState(C);
}
static void flames(CGMutablePathRef p, double w, double k)      /* a glove along +y (the hand) with fire licking back up the arm; k = size */
{
    double h = w / 2;
    CGPathMoveToPoint(p, NULL, -h, 10 * k); CGPathAddQuadCurveToPoint(p, NULL, -h * 1.12, 2, -h * 1.02, -4 * k);
    CGPathAddQuadCurveToPoint(p, NULL, -h * 1.1, -8 * k, -h * 0.72, -13.4 * k); CGPathAddQuadCurveToPoint(p, NULL, -h * 0.62, -8 * k, -h * 0.34, -5.4 * k);
    CGPathAddQuadCurveToPoint(p, NULL, -h * 0.22, -9 * k, h * 0.08, -11 * k); CGPathAddQuadCurveToPoint(p, NULL, h * 0.02, -7 * k, h * 0.36, -5 * k);
    CGPathAddQuadCurveToPoint(p, NULL, h * 0.62, -9.4 * k, h * 0.92, -14.6 * k); CGPathAddQuadCurveToPoint(p, NULL, h * 1.16, -7 * k, h * 1.04, -2 * k);
    CGPathAddQuadCurveToPoint(p, NULL, h * 1.12, 4, h, 10 * k); CGPathAddQuadCurveToPoint(p, NULL, h * 0.96, 12.6 * k, h * 0.6, 12.6 * k); CGPathAddLineToPoint(p, NULL, -h * 0.6, 12.6 * k);
    CGPathAddQuadCurveToPoint(p, NULL, -h * 0.96, 12.6 * k, -h, 10 * k); CGPathCloseSubpath(p);
}
static void draw_arm(const Pose *P, const Skel *s, int i)
{
    if (ONLY >= 0 && ONLY != P_ARMF + i) return;
    V u = dirv(P->arm[i][0]), f = dirv(P->arm[i][1]), pu = { u.y, -u.x };
    uint32_t c = i ? C_BLACK : C_BLK3;
    block(vadd(s->el[i], f, -3), vadd(s->el[i], f, 6), 10.8, 2.2, c, OL);
    block(vadd(s->sh[i], u, -5.2), vadd(s->el[i], u, 1.5), 11.4, 2.6, c, OL);
    block(vadd(s->el[i], f, -2), vadd(s->el[i], f, 5), 10.2, 1.8, c, 0);
    line(vadd(vadd(s->sh[i], u, -3.4), pu, -4.2), vadd(vadd(s->sh[i], u, -3.4), pu, 4.2), 1.8, i ? C_NEON : C_NEON2);      /* neon shoulder seam */
    V g = vadd(s->wr[i], f, -1.6);
    CGContextSaveGState(C); CGContextTranslateCTM(C, g.x, g.y); CGContextRotateCTM(C, atan2(f.y, f.x) - M_PI / 2);
    CGMutablePathRef o = CGPathCreateMutable(); flames(o, 14.4, 0.82);
    CGContextAddPath(C, o); CGContextSetLineJoin(C, kCGLineJoinRound); CGContextSetLineWidth(C, 2 * OL); strokec(C_OUT); CGContextStrokePath(C);
    CGContextAddPath(C, o); fillc(i ? C_FIRE : C_FIRE2); CGContextFillPath(C); CGPathRelease(o);
    CGContextTranslateCTM(C, 0, 3.4); o = CGPathCreateMutable(); flames(o, 8.6, 0.5); CGContextAddPath(C, o); fillc(i ? C_FIRE3 : C_FIRE); CGContextFillPath(C); CGPathRelease(o);
    CGContextTranslateCTM(C, 0, 1.8); o = CGPathCreateMutable(); flames(o, 4.2, 0.27); CGContextAddPath(C, o); fillc(i ? 0xb8ffb0 : C_FIRE3); CGContextFillPath(C); CGPathRelease(o);
    CGContextRestoreGState(C);
}
static void draw_leg(const Pose *P, const Skel *s, int i)
{
    if (ONLY >= 0 && ONLY != P_LEGF + i) return;
    V a = s->hipj[i], k = s->knee[i], n = s->ank[i];
    V t = { k.x - a.x, k.y - a.y }, d = { n.x - k.x, n.y - k.y }; double lt = hypot(t.x, t.y), ld = hypot(d.x, d.y); t.x /= lt; t.y /= lt; d.x /= ld; d.y /= ld;
    V pd = { d.y, -d.x }, pt = { t.y, -t.x };
    double f = P->foot[i], cf = cos(f), sf = sin(f);
    V heel = { n.x + 6.4 * cf, n.y + 1.7 + 6.4 * sf }, toe = { n.x - 9 * cf, n.y + 1.7 - 9 * sf };
    block(heel, toe, 7.0, 2.2, (i ? C_BLACK : C_BLK3), OL);
    block(vadd(k, d, -3.5), vadd(n, d, 1), 12.4, 2.4, (i ? C_BLACK : C_BLK3), OL);
    block(vadd(a, t, i ? 3.2 : -2), vadd(k, t, 2), 13, 2.6, (i ? C_BLACK : C_BLK3), OL);
    block(vadd(k, d, -1), vadd(k, d, 6), 11.6, 2, (i ? C_BLACK : C_BLK3), 0);
    line(vadd(vadd(k, d, 3), pd, -4.6), vadd(vadd(k, d, 3), pd, 4.6), 1.7, C_BLK2);                      /* the lit edge under the knee */
    line(vadd(vadd(a, t, 5), pt, 4.2), vadd(vadd(k, t, -4), pt, 4.2), 1.4, C_BLK2);
    line(vadd(vadd(n, d, -4), pd, -5.2), vadd(vadd(n, d, -4), pd, 5.2), 2.4, i ? C_NEON : C_NEON2);
    line(vadd(heel, (V){ -1 * cf, 2.3 }, 1), vadd(toe, (V){ 2 * cf, 2.3 }, 1), 1.0, C_BLK2);
}
static void draw_all(const Pose *P)
{
    Skel s; skel(P, &s);
    draw_arm(P, &s, 0); draw_leg(P, &s, 0); draw_torso(P, &s); draw_leg(P, &s, 1); draw_head(P, &s); draw_arm(P, &s, 1);
    if (P->heart && ONLY < 0) {
        V h = vadd(s.hc, (V){ 1, 0 }, 24 + 0); h.y = s.hc.y - 30 - 3 * (P->heart - 1);
        fillc(0xff3a6a);
        CGContextBeginPath(C); CGContextMoveToPoint(C, h.x, h.y + 6); CGContextAddCurveToPoint(C, h.x - 10, h.y - 1, h.x - 5, h.y - 8, h.x, h.y - 3);
        CGContextAddCurveToPoint(C, h.x + 5, h.y - 8, h.x + 10, h.y - 1, h.x, h.y + 6); fillc(C_NEON); CGContextFillPath(C);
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
    if (f == F_STAND_BLINK) p->hdy = 0.6;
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
        fprintf(o, "/* generated by tools/trey_render.m: Trey's frames, ragdoll parts and joint tables (run-length words, like frames_z.c) */\n#pragma once\n");
        fprintf(o, "static const uint32_t TREY_W[%d] = {", NW);
        for (int i = 0; i < NW; i++) fprintf(o, "%s0x%x,", i % 14 ? "" : "\n", W_[i]);
        fprintf(o, "\n};\nstatic const FrameSet TREY_FS = {\n  .words = %d,\n  .off = {", NW);
        for (int fi = 0; fi < 2; fi++) { fprintf(o, "{"); for (int f = 0; f < FCOUNT; f++) fprintf(o, "%d,", off[fi][f]); fprintf(o, "},"); }
        fprintf(o, "},\n  .head = {");
        for (int fi = 0; fi < 2; fi++) { fprintf(o, "{"); for (int f = 0; f < FCOUNT; f++) fprintf(o, "{%d,%d},", head[fi][f][0], head[fi][f][1]); fprintf(o, "},"); }
        fprintf(o, "},\n  .grab_y10 = 310, .head_r10 = 150, .head_top10 = 215, .half_w = 20,\n  .joint = {");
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
