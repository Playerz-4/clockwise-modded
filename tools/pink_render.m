/* pink_render: draws Pink from their pixel picture: pink hair with two big feathery bunches held by yellow bows, fluffy white-tipped cat ears,
   a raspberry dress with a gold bell and a frilly pale apron skirt, raspberry tights and white boots with gold buckles.
   Same skeleton, poses and output as the other tools/_render.m files; writes src/pink_data.h.
     clang -fobjc-arc -framework Cocoa tools/pink_render.m -o /tmp/pink_render && /tmp/pink_render src/pink_data.h [sheet.png] */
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
#define C_OUT   0x1a0c14
#define C_SKIN  0xffd9bd
#define C_SKIN2 0xf0b498
#define C_HAIR  0xff8a90
#define C_HAIR2 0xd9607a
#define C_HAIR3 0xffc4c6
#define C_RASP  0xa83a5c
#define C_RASP2 0x7c2645
#define C_RASP3 0xcf5c7c
#define C_PALE  0xffeaea
#define C_PALE2 0xf2bcc4
#define C_GOLD  0xffe04a
#define C_GOLD2 0xd49a1e
#define C_SHOE  0xfff2f0
#define C_SHOE2 0xf08a98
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
static int sitting(const Pose *P) { return !P->leg_ik[0] && P->th[0] > 1.3; }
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
static void path_again(double d, const double (*p)[2], int n)
{
    CGContextBeginPath(C); CGContextMoveToPoint(C, d * p[0][0], p[0][1]);
    for (int i = 1; i + 1 < n; i += 2) CGContextAddQuadCurveToPoint(C, d * p[i][0], p[i][1], d * p[i + 1][0], p[i + 1][1]);
    CGContextClosePath(C);
}
static void shp(double d, const double (*p)[2], int n, uint32_t c, double o)      /* rounded shape through points, mirrored by d */
{
    CGContextBeginPath(C); CGContextMoveToPoint(C, d * p[0][0], p[0][1]);
    for (int i = 1; i + 1 < n; i += 2) CGContextAddQuadCurveToPoint(C, d * p[i][0], p[i][1], d * p[i + 1][0], p[i + 1][1]);
    CGContextClosePath(C); CGContextSetLineJoin(C, kCGLineJoinRound); fillc(c);
    if (o > 0) { CGContextSetLineWidth(C, o * 2); strokec(C_OUT); CGContextDrawPath(C, kCGPathFillStroke); path_again(d, p, n); fillc(c); CGContextFillPath(C); } else CGContextFillPath(C);
}
static void draw_back(const Pose *P, const Skel *s)
{
    if (ONLY >= 0 && ONLY != P_HEAD) return;
    in_head(s);
    for (int k = 0; k < 2; k++) {
        double d = k ? 1 : -1;
        /* a bunch: a wing of loose feathery locks, thrown out to the side */
        static const double w[][2] = { { 12, -7 }, { 14, -15 }, { 21, -21 }, { 21.6, -16.4 }, { 24, -13.6 }, { 31, -14.4 }, { 36.4, -11.6 }, { 35.4, -6.4 }, { 30.6, -3.6 }, { 32.6, -1.6 }, { 33, 1 }, { 30.4, 3.4 }, { 26.8, 3.2 }, { 27.6, 5.6 }, { 26.6, 8 }, { 18, 9.6 }, { 13, 4 }, { 11, -1 }, { 12, -7 } };
        shp(d, w, 19, k ? C_HAIR : C_HAIR2, 0.95);
        strand(d * 17, -3, d * 24, -5.6, d * 31, -8.4, 1.0, k ? C_HAIR2 : C_RASP); strand(d * 17, -0.4, d * 23, 0, d * 28.4, 0.6, 1.0, k ? C_HAIR2 : C_RASP); strand(d * 16, 2, d * 20, 4.4, d * 24.6, 5.8, 1.0, k ? C_HAIR2 : C_RASP);
        strand(d * 18, -9, d * 19.6, -12, d * 20.2, -15.4, 1.0, C_HAIR3);
        /* thin loose lock hanging in front of the shoulder */
        const Lock l[] = { { d * 11, 2, d * 12.6, 19, 4.6, d * 2, k ? C_HAIR : C_HAIR2 } }; locks(l, 1, 0.9);
    }
    CGContextRestoreGState(C);
}
static void draw_head(const Pose *P, const Skel *s)
{
    if (ONLY >= 0 && ONLY != P_HEAD) return;
    in_head(s);
    for (int k = 0; k < 2; k++) {                                        /* cat ears, white fluff at the outer edge */
        double d = k ? 1 : -1;
        static const double fl[][2] = { { 12.6, -20 }, { 16, -21.6 }, { 19.4, -20.6 }, { 17.6, -18 }, { 17, -16.6 }, { 18.6, -15.4 }, { 19.6, -13.2 }, { 15, -11 }, { 10.6, -10.4 }, { 10, -15 }, { 12.6, -20 } };
        static const double er[][2] = { { 2.4, -15.4 }, { 7, -21 }, { 12.4, -28.6 }, { 15.8, -21 }, { 14, -10.4 }, { 8, -10 }, { 2.4, -15.4 } };
        static const double in[][2] = { { 8, -17 }, { 10.6, -21 }, { 12.4, -24.4 }, { 13.8, -19 }, { 12.6, -12.6 }, { 10, -13 }, { 8, -17 } };
        shp(d, fl, 11, C_PALE, 0.95); shp(d, er, 7, C_HAIR, 0.95); shp(d, in, 7, C_RASP, 0);
    }
    face(0xff6f7c);
    int e = P->expr;
    if (e == 4 || e == 6) { curl(-6.6, 1.6, 2.8, 0); curl(4.8, 1.6, 2.8, 0); }
    else if (e == 5) { curl(-6.6, 1.4, 2.8, 1); curl(4.8, 1.4, 2.8, 1); }
    else for (int k = 0; k < 2; k++) {                                    /* tall eyes: white, with one dark slab of a pupil */
        double x = k ? 4.8 : -6.6;
        fillc(C_OUT); CGContextFillEllipseInRect(C, CGRectMake(x - 3.1, -3.6, 6.2, 8.8)); fillc(0xffffff); CGContextFillEllipseInRect(C, CGRectMake(x - 2.3, -2.2, 4.6, 6.8));
        double px = x + (k ? -0.7 : 0.5); fillc(C_OUT); CGContextFillEllipseInRect(C, CGRectMake(px - 1.5, -2.4, 3, 6.6)); fillc(C_RASP3); CGContextFillEllipseInRect(C, CGRectMake(px - 0.9, 1.4, 1.8, 2)); fillc(0xffffff); CGContextFillEllipseInRect(C, CGRectMake(px - 1, -1.8, 1.4, 1.6));
        strand(x - 3.3, -1.4, x, -6, x + 3.3, -1.4, 1.2, C_OUT);
    }
    if (e == 1) { CGContextBeginPath(C); CGContextAddEllipseInRect(C, CGRectMake(-3, 6.4, 4.2, 4.2)); CGContextSetLineWidth(C, 1); strokec(C_OUT); fillc(0x7c2645); CGContextDrawPath(C, kCGPathFillStroke); }
    else if (e == 2 || e == 3) strand(-3, 9, -0.9, 7, 1.2, 9, 1.1, C_OUT);
    else if (e == 4) strand(-2.4, 8, -0.9, 9, 0.6, 8, 1.1, C_OUT);
    else {                                                               /* a smug cat smile with one fang */
        strand(-4.2, 7.2, -2.8, 9.6, -0.9, 7.8, 1.1, C_OUT); strand(-0.9, 7.8, 1, 9.6, 2.6, 7, 1.1, C_OUT);
        V f[] = { { 0.4, 8.6 }, { 2, 8.4 }, { 1.3, 10.6 } }; poly(f, 3, 0xffffff, 0.45);
    }
    static const Lock mop[] = { { 0, -10.8, 0.1, -10.9, 16, 0, C_HAIR }, { -5.8, -9.8, -5.9, -9.9, 12.8, 0, C_HAIR }, { 5.8, -9.8, 5.9, -9.9, 12.8, 0, C_HAIR },
        { -11.4, -6, -12.4, 7, 5.6, 1.4, C_HAIR }, { 11.4, -6, 12.4, 7, 5.6, -1.4, C_HAIR },
        { -8.4, -9, -10.8, -1.6, 6, 1.4, C_HAIR }, { 8.4, -9, 10.2, -1.6, 6, -1.4, C_HAIR }, { -4, -10, -6.6, -4.4, 5.8, 1.2, C_HAIR }, { 4, -10, 5.2, -4.4, 5.8, -1.2, C_HAIR }, { 0, -10, -0.9, 0.2, 5.6, 0, C_HAIR } };
    locks(mop, 10, 0.95);
    strand(-0.4, -13, -2.8, -9.6, -3.6, -5.4, 1.0, C_RASP3); strand(0, -13, 2.2, -9.6, 2.6, -5.4, 1.0, C_RASP3); strand(-7, -10.4, -8.8, -7, -9.2, -4, 0.9, C_RASP3); strand(7, -10.4, 8.6, -7, 8.8, -4, 0.9, C_RASP3);
    strand(-10.6, -11, -8.6, -12.6, -6, -12.8, 1.7, C_PALE); strand(5, -13.8, 8, -13.6, 10.4, -11.8, 1.7, C_PALE);
    for (int k = 0; k < 2; k++) {                                        /* the yellow bows that hold the bunches */
        double d = k ? 1 : -1, x = d * 14.4, y = -3.4;
        static const double b1[][2] = { { 0, 0 }, { 2, -6 }, { 5, -7 }, { 5.6, -3 }, { 0, 0 } }, b2[][2] = { { 0, 0 }, { 5.6, 2.6 }, { 4.4, 7 }, { 1, 6 }, { 0, 0 } }, b3[][2] = { { 0, 0 }, { -3, -4.6 }, { -4.6, -1 }, { -4, 2.6 }, { 0, 0 } };
        CGContextSaveGState(C); CGContextTranslateCTM(C, x, y);
        shp(d, b3, 5, C_GOLD, 0.8); shp(d, b1, 5, C_GOLD, 0.8); shp(d, b2, 5, C_GOLD, 0.8);
        strand(d * 1.4, -1.6, d * 2.6, -3.6, d * 3.8, -4.8, 0.8, C_GOLD2); strand(d * 1.4, 1.6, d * 2.6, 3, d * 3.2, 4.8, 0.8, C_GOLD2);
        fillc(C_OUT); CGContextFillEllipseInRect(C, CGRectMake(-2.5, -2.5, 5, 5)); fillc(C_RASP); CGContextFillEllipseInRect(C, CGRectMake(-1.7, -1.7, 3.4, 3.4));
        CGContextRestoreGState(C);
    }
    CGContextRestoreGState(C);
}
static void scal(double x0, double x1, double y, int n, double r, uint32_t c)      /* a row of scallops */
{
    for (int pass = 0; pass < 2; pass++) for (int k = 0; k < n; k++) { double x = x0 + (x1 - x0) * (k + 0.5) / n, q = r + (pass ? 0 : 0.9); fillc(pass ? c : C_OUT); CGContextFillEllipseInRect(C, CGRectMake(x - q, y - q, 2 * q, 2 * q)); }
}
static void draw_torso(const Pose *P, const Skel *s)
{
    if (ONLY >= 0 && ONLY != P_TORSO) return;
    CGContextSaveGState(C); CGContextTranslateCTM(C, P->hip.x, P->hip.y); CGContextRotateCTM(C, -P->lean);
    int sit = sitting(P); double hem = sit ? 3.5 : 7, l = sit ? -26 : -23, r = sit ? 17 : 23, m = (l + r) / 2;
    /* the puffed skirt: raspberry frill, pink skirt, pale scalloped apron on top */
    scal(l + 1, r - 1, hem + 0.6, 8, 3.2, C_RASP);
    CGContextBeginPath(C); CGContextMoveToPoint(C, -10.6, -16); CGContextAddQuadCurveToPoint(C, l - 1, -9, l, hem); CGContextAddLineToPoint(C, r, hem); CGContextAddQuadCurveToPoint(C, r + 1, -9, 11, -16); CGContextClosePath(C);
    CGContextSetLineJoin(C, kCGLineJoinRound); CGContextSetLineWidth(C, 1.9); strokec(C_OUT); fillc(C_HAIR); CGContextDrawPath(C, kCGPathFillStroke);
    double ah = hem - 6.4;
    CGContextSaveGState(C); CGContextBeginPath(C); CGContextMoveToPoint(C, -9.6, -15); CGContextAddQuadCurveToPoint(C, l + 4, -9, l + 4, ah); CGContextAddLineToPoint(C, r - 4, ah); CGContextAddQuadCurveToPoint(C, r - 4, -9, 10, -15); CGContextClosePath(C); fillc(C_PALE); CGContextFillPath(C);
    for (int k = 0; k < 5; k++) { double x = l + 4 + (r - l - 8) * (k + 0.5) / 5; fillc(C_PALE); CGContextFillEllipseInRect(C, CGRectMake(x - 3.5, ah - 3, 7, 6)); }
    CGContextRestoreGState(C);
    strand(-5, -12, -7.4, -6, l + 11, ah, 0.9, C_PALE2); strand(5.4, -12, 7.6, -6, r - 11, ah, 0.9, C_PALE2); strand(m, -11, m, -5, m, ah, 0.8, C_PALE2);
    /* bodice, with pink lapels, and the bell at the throat */
    static const V bo[] = { { -12.6, -34.4 }, { 13, -34.4 }, { 10.8, -15 }, { -10.6, -15 } }; poly(bo, 4, C_RASP, OL);
    static const V l1[] = { { -10, -34.2 }, { -3.4, -34.2 }, { -2, -18 }, { -5.8, -18 } }, l2[] = { { 10, -34.2 }, { 3.4, -34.2 }, { 2, -18 }, { 5.8, -18 } };
    path_poly(l1, 4); fillc(C_HAIR); CGContextFillPath(C); path_poly(l2, 4); fillc(C_HAIR); CGContextFillPath(C);
    strand(-3.4, -34, -2.6, -26, -2, -18, 0.9, C_OUT); strand(3.4, -34, 2.6, -26, 2, -18, 0.9, C_OUT);
    block((V){ -10.6, -16 }, (V){ 10.8, -16 }, 3.2, 1, C_RASP2, 0.6);
    line((V){ -8, -33.4 }, (V){ 8.4, -33.4 }, 2.6, C_OUT);
    fillc(C_OUT); CGContextFillEllipseInRect(C, CGRectMake(-3.6, -33.6, 7.4, 7.4)); fillc(C_GOLD); CGContextFillEllipseInRect(C, CGRectMake(-2.7, -32.7, 5.6, 5.6));
    line((V){ -2.2, -29.8 }, (V){ 2.4, -29.8 }, 0.7, C_GOLD2); line((V){ 0.1, -29.4 }, (V){ 0.1, -27.8 }, 0.9, C_OUT); fillc(0xffffff); CGContextFillEllipseInRect(C, CGRectMake(-1.7, -32, 1.6, 1.4));
    CGContextRestoreGState(C);
}
static void draw_arm(const Pose *P, const Skel *s, int i)
{
    if (ONLY >= 0 && ONLY != P_ARMF + i) return;
    V u = dirv(P->arm[i][0]), f = dirv(P->arm[i][1]), q = { f.y, -f.x };
    uint32_t c = i ? C_RASP : C_RASP2;
    block(vadd(s->el[i], f, 4), vadd(s->glove[i], f, 3), 7.6, 3, C_SKIN, OL);
    block(vadd(s->el[i], f, -3), vadd(s->wr[i], f, -1), 9, 2.4, c, OL);
    block(vadd(s->wr[i], f, -3.4), vadd(s->wr[i], f, 1), 11.6, 2, i ? C_PALE : C_PALE2, OL);              /* fluffy cuff */
    block(vadd(s->sh[i], u, 0), vadd(s->el[i], u, 1.5), 9, 3, c, OL);
    block(vadd(s->el[i], f, -2), vadd(s->el[i], f, 3), 7.8, 2, c, 0);
    block(vadd(s->sh[i], u, -5), vadd(s->sh[i], u, 5.4), 12.4, 4.8, i ? C_HAIR : C_HAIR2, OL);             /* puffed shoulder */
    if (i) { line(vadd(s->sh[i], (V){ -2.6, -2 }, 1), vadd(s->sh[i], (V){ 2, -2.6 }, 1), 1.2, C_HAIR3); line(vadd(vadd(s->el[i], f, 1), q, 2.8), vadd(vadd(s->wr[i], f, -5), q, 2.8), 0.9, C_RASP3); }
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
    uint32_t c = i ? C_RASP : C_RASP2;
    block(vadd(k, d, -3), vadd(n, d, 0), 9.8, 2.6, c, OL);
    block(vadd(a, t, ONLY >= 0 ? 9.4 : i ? 4 : 0), vadd(k, t, 1.5), 10.6, 2.6, c, OL);
    block(vadd(k, d, -2), vadd(k, d, 4), 9.2, 2, c, 0);
    if (i) line(vadd(vadd(k, d, -1), pd, 2.8), vadd(vadd(n, d, -8), pd, 2.8), 1.1, C_RASP3);
    block(vadd(n, d, -4), vadd(n, d, 1), 9, 1, C_SHOE2, OL);                                              /* boots: pink ankle, fluffy top, gold buckle */
    block(vadd(n, d, -8.4), vadd(n, d, -4.4), 13, 2, i ? C_SHOE : C_PALE2, OL);
    block(vadd(vadd(n, d, -1.8), pd, -2.6), vadd(vadd(n, d, -1.8), pd, 1), 3.2, 0.6, C_GOLD, 0.6);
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
        fprintf(o, "/* generated by tools/pink_render.m: Pink's frames, ragdoll parts and joint tables (run-length words, like frames_z.c) */\n#pragma once\n");
        fprintf(o, "static const uint32_t PINK_W[%d] = {", NW);
        for (int i = 0; i < NW; i++) fprintf(o, "%s0x%x,", i % 14 ? "" : "\n", W_[i]);
        fprintf(o, "\n};\nstatic const FrameSet PINK_FS = {\n  .words = %d,\n  .off = {", NW);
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
