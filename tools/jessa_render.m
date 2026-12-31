/* jessa_render: draws Jessa Stebbins: long auburn hair with a lock that stands up, green eyes, a red strapless dress, long white gloves, a string of
   pearls and red heels. Same skeleton, poses and output as the others; writes src/jessa_data.h.
     sh tools/render.sh jessa   (Linux or Mac) */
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
#define C_OUT   0x2a1012
#define C_SKIN  0xffe6d8
#define C_SKIN2 0xf0c6b6
#define C_SHADE 0xf3c9b9
#define C_HAIR  0x9a4326
#define C_HAIR2 0x7a2f1a
#define C_HAIR3 0x5f2213
#define C_SHINE 0xc4714a
#define C_RED   0xbd1730
#define C_RED2  0x8f0f24
#define C_RED3  0xe0485c
#define C_GLOVE 0xfafafd
#define C_GLOVE2 0xd6dae6
static const double OL = 1.15;

static CGContextRef C;
static int ONLY = -1, PART, FLIP;            /* FLIP: this picture is mirrored afterwards, so lettering is drawn backwards */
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
static const double TORSO = 35, UARM = 14, FARM = 11, THIGH = 20.5, SHIN = 20.5, HK = 1.13;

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
    s->sh[0] = vadd(base, s->perp, -9.6); s->sh[1] = vadd(base, s->perp, 10.2);
    for (int i = 0; i < 2; i++) {
        s->el[i] = vadd(s->sh[i], dirv(p->arm[i][0]), UARM);
        s->wr[i] = vadd(s->el[i], dirv(p->arm[i][1]), FARM);
        s->glove[i] = vadd(s->wr[i], dirv(p->arm[i][1]), 4.5);
    }
    s->hipj[0] = vadd(p->hip, s->perp, -4.6); s->hipj[1] = vadd(p->hip, s->perp, 4.8);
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
static void spikes(const double (*p)[2], int n, uint32_t c, double o)        /* straight edges, sharp ends */
{ V v[40]; for (int i = 0; i < n; i++) v[i] = (V){ p[i][0], p[i][1] }; if (o > 0) poly(v, n, c, o); else { path_poly(v, n); fillc(c); CGContextFillPath(C); } }
/* one smooth shape, and a shadow that stays inside it */
static void clip_blob(const double (*p)[2], int n)
{
    CGContextSaveGState(C); CGContextBeginPath(C); CGContextMoveToPoint(C, p[0][0], p[0][1]);
    for (int i = 0; i < n; i++) { const double *a = p[(i + n - 1) % n], *b = p[i], *d = p[(i + 1) % n], *e = p[(i + 2) % n]; CGContextAddCurveToPoint(C, b[0] + (d[0] - a[0]) / 6, b[1] + (d[1] - a[1]) / 6, d[0] - (e[0] - b[0]) / 6, d[1] - (e[1] - b[1]) / 6, d[0], d[1]); }
    CGContextClosePath(C); CGContextClip(C);
}
static void draw_back(const Pose *P, const Skel *s)
{
    if ((ONLY >= 0 && ONLY != P_HEAD) || PART == 2) return;
    in_head(s); int sits = !P->leg_ik[0] && P->th[0] > 1.2;                 /* long wavy hair, down to the hips. Sitting it is shorter, or it would go through the floor */
    double b[][2] = { { 0, -14 }, { 12, -9 }, { 16, 2 }, { 17.4, 12 }, { 21, 21 }, { 19.6, 27 }, { 21.4, 34 }, { 15.6, 33 }, { 13, 39 }, { 8, 34.6 }, { 3.6, 39 }, { 1, 33 }, { -4, 34 }, { -6.6, 28 }, { -11.4, 27 }, { -12, 17 }, { -14.4, 8 }, { -13.6, -4 } };
    if (sits) for (int i = 0; i < 18; i++) if (b[i][1] > 12) b[i][1] = 12 + (b[i][1] - 12) * 0.62;
    double k = sits ? 0.7 : 1; blob((const double (*)[2])b, 18, C_HAIR2, OL);
    clip_blob((const double (*)[2])b, 18); static const double d[][2] = { { -14, 4 }, { 8, 6 }, { 10, 20 }, { 5, 42 }, { -16, 40 } }; blob(d, 5, C_HAIR3, 0);
    strand(13, 0, 13.4, 14 * k, 17.6, 31 * k, 3.4, C_HAIR); strand(9, 8, 8.6, 20 * k, 11.6, 35 * k, 1.8, C_HAIR); strand(14.6, 4, 15.4, 14 * k, 18.6, 25 * k, 1.1, C_SHINE); strand(11, 14 * k, 11, 22 * k, 14, 32 * k, 0.8, C_SHINE); CGContextRestoreGState(C);
    CGContextRestoreGState(C);
}
static void draw_head(const Pose *P, const Skel *s)
{
    if (ONLY >= 0 && ONLY != P_HEAD) return;
    if (ONLY == P_HEAD && PART < 2) draw_back(P, s);
    if (PART == 1) return;
    in_head(s); int e = P->expr;
    static const double cap[][2] = { { -13, 2 }, { -13.6, -5 }, { -9.4, -12.4 }, { 0, -15.4 }, { 9.4, -12.8 }, { 13.8, -5.4 }, { 13.4, 3 }, { 0, 6 } }; blob(cap, 8, C_HAIR, OL);
    static const double h[][2] = { { -10.6, -6 }, { 0, -11 }, { 10.8, -6 }, { 11.4, 1.4 }, { 8.6, 7.6 }, { 2.6, 11.4 }, { -1.6, 12.4 }, { -5.6, 10.6 }, { -10, 6 }, { -11.6, 1 } }; blob(h, 10, C_SKIN, OL * 0.9);
    clip_blob(h, 10); static const double sh[][2] = { { -14, -12 }, { 14, -12 }, { 13, -2.4 }, { 5, -5.4 }, { -3, -4.4 }, { -12, 0.6 } }; blob(sh, 6, C_SHADE, 0); CGContextRestoreGState(C);      /* the shadow of the fringe */
    oval(-7.8, 6, 2.5, 1.2, 0xffb3a8, 0); oval(6, 6, 2.7, 1.2, 0xffb3a8, 0);
    for (int k = 0; k < 2; k++) {                       /* tall green eyes under heavy lashes */
        double x = k ? 4.6 : -6.2, w = k ? 3 : 2.6, o = k ? 1 : -1;
        if (e == 4 || e == 6) { strand(x - w, 1.4, x, 4, x + w, 1.4, 1.3, C_OUT); line((V){ x + o * w, 1.4 }, (V){ x + o * (w + 1.1), 0.9 }, 0.9, C_OUT); continue; }
        if (e == 5) { strand(x - w, 3, x, -1.6, x + w, 3, 1.4, C_OUT); continue; }
        if (e == 2) { line((V){ x + o * w, -1.4 }, (V){ x - o * w * 0.8, 1.2 }, 1.3, C_OUT); line((V){ x - o * w * 0.8, 1.2 }, (V){ x + o * w, 3.6 }, 1.3, C_OUT); continue; }
        double g = e == 1 ? 4.5 : 3.9; oval(x, 1.5, w, g, 0xffffff, 0);
        oval(x - 0.2, 1.7, w * 0.84, g * 0.92, 0x0f5a30, 0); oval(x - 0.2, 2.5, w * 0.7, g * 0.7, 0x27a457, 0); oval(x - 0.2, 3.7, w * 0.5, g * 0.34, 0x7deba0, 0); oval(x - 0.2, 1.5, 0.95, 1.6, 0x07301a, 0);
        oval(x - 1, -0.1, 1, 1.15, 0xffffff, 0); oval(x + 0.9, 3.5, 0.5, 0.55, 0xffffff, 0);
        strand(x - w - 0.2, 0.3, x - o * 0.4, -4.2 - (e == 1 ? 0.8 : 0), x + w + 0.2, 0.3, 1.5, C_OUT); line((V){ x + o * (w + 0.1), 0.2 }, (V){ x + o * (w + 1.4), -0.9 }, 1, C_OUT); strand(x - w * 0.6, 5.3, x, 5.9, x + w * 0.6, 5.3, 0.5, 0x8a4a42);
        double by = e == 1 ? -5.8 : -4.7; strand(x - w * 0.9, by + (k ? 0.1 : 0.7), x, by - 0.7, x + w * 0.9, by + (k ? 0.7 : 0.1), 0.8, C_HAIR3);
    }
    line((V){ -1.9, 6.3 }, (V){ -2.2, 6.7 }, 0.7, 0xdc9c8c);
    if (e == 1) oval(-1.2, 9.3, 1.3, 1.5, 0x96283a, 0.6);
    else if (e == 2 || e == 3) strand(-3, 9.4, -1.2, 8.4, 0.8, 9.3, 1.1, 0xc8404e);
    else {      /* :3 */
        if (e == 5) { static const double q[][2] = { { -2.9, 9.4 }, { -1.2, 9 }, { 0.5, 9.4 }, { -0.2, 11.3 }, { -2.2, 11.3 } }; blob(q, 5, 0x96283a, 0.5); }
        double d = e == 4 ? 0.8 : 1.3; strand(-4.4, 8.3, -3, 8.6 + d, -1.2, 8.5, 1.1, 0xb8323f); strand(-1.2, 8.5, 0.5, 8.6 + d, 2, 8.1, 1.1, 0xb8323f);
    }
    /* a lock on each side of the face, a wide swoop over the forehead from the parting, and the one that always stands up */
    static const double ll[][2] = { { -9.6, -11 }, { -13.4, -5 }, { -14.4, 3 }, { -13.6, 10 }, { -15.4, 17 }, { -12.4, 22.6 }, { -11.6, 15 }, { -10.6, 8 }, { -11.4, 1 }, { -9.4, -5 } };
    static const double rl[][2] = { { 8, -12 }, { 13.4, -7 }, { 14.8, 2 }, { 14, 10 }, { 16.8, 18 }, { 13.8, 26 }, { 12, 17 }, { 10.8, 9 }, { 11.2, 1 }, { 8.6, -6 } };
    blob(rl, 10, C_HAIR, 0.8); blob(ll, 10, C_HAIR, 0.8); strand(13, -3, 13, 8, 14.8, 19, 1, C_SHINE); strand(-12.6, -1, -12.6, 8, -13.6, 17, 0.9, C_SHINE);
    static const double fr[][2] = { { 5, -13.6 }, { -1, -14 }, { -8.6, -11.6 }, { -12.6, -5 }, { -13, 1.4 }, { -10.2, -2.4 }, { -5, -4.6 }, { 0.6, -6.6 }, { 4.4, -9.2 }, { 7.4, -5.4 }, { 11.6, -1 }, { 12.6, -6 }, { 10, -11.6 } }; blob(fr, 13, C_HAIR, 0.8);
    static const double cr[][2] = { { -12, -6 }, { -8.4, -12 }, { 0, -14.8 }, { 9, -12.4 }, { 12.8, -6 }, { 8, -10 }, { 0, -10.4 }, { -7, -8 } }; blob(cr, 8, C_HAIR, 0);
    strand(4.4, -12.6, -3, -10.6, -10.4, -3.4, 0.7, C_HAIR3); strand(4, -13, -5, -12.4, -10.6, -6.6, 1.3, C_SHINE); strand(5.4, -12.8, 9.6, -10, 11.2, -4.4, 1.1, C_SHINE); strand(4.8, -12.8, 7, -9.6, 9.6, -5.2, 0.6, C_HAIR3);
    static const double c1[][2] = { { 3.6, -13.6 }, { -1.6, -17.6 }, { -7.4, -18.4 }, { -12, -15.8 }, { -7, -16 }, { -2, -14.6 }, { 1.4, -12.8 } }, c2[][2] = { { 2, -13.4 }, { 3, -17.6 }, { 6.8, -19.6 }, { 10, -18 }, { 7, -16.8 }, { 5.2, -13 } }; blob(c2, 6, C_HAIR2, 0.8); blob(c1, 7, C_HAIR, 0.8); strand(-7, -17.2, -2, -16.8, 1.6, -14.2, 0.6, C_SHINE);
    static const double jn[][2] = { { -1, -13.4 }, { 3, -13.8 }, { 6, -13 }, { 3, -11.8 } }; blob(jn, 4, C_HAIR, 0);
    CGContextRestoreGState(C);
}
static void draw_torso(const Pose *P, const Skel *s)
{
    if (ONLY >= 0 && ONLY != P_TORSO) return;
    at(P->hip, P->lean);
    static const double up[][2] = { { -2.2, -43 }, { 2.4, -43 }, { 2.8, -36 }, { 9.4, -32 }, { 9, -24 }, { -8.6, -24 }, { -9, -32 }, { -2.6, -36 } }; blob(up, 8, C_SKIN, OL);      /* neck and shoulders */
    strand(-2, -37.4, 0, -36, 2.6, -37.6, 1.4, C_SHADE); strand(-6.4, -32.6, -3.6, -31.6, -1.4, -32.4, 0.6, C_SHADE); strand(6.8, -32.6, 4, -31.6, 1.8, -32.4, 0.6, C_SHADE);
    /* the dress: satin, straight across the top, taken in at the waist, down to the knees with a slit at one side */
    double d[][2] = { { -7.8, -27.6 }, { 0, -26.8 }, { 8.2, -27.6 }, { 8, -21 }, { 6.4, -13.6 }, { 8.4, -6 }, { 10, 2 }, { 9.8, 14 }, { 0, 15.2 }, { -9.4, 14 }, { -9.6, 2 }, { -8, -6 }, { -6, -13.6 }, { -7.6, -21 } };
    int sits = !P->leg_ik[0] && P->th[0] > 1.2; if (sits) { static const double q[][2] = { { 9.6, 3 }, { 9, 12.4 }, { -3, 13.2 }, { -17, 12 }, { -18.6, 5 }, { -10, -3 } }; for (int i = 0; i < 6; i++) { d[6 + i][0] = q[i][0]; d[6 + i][1] = q[i][1]; } }      /* sitting: it lies over the knees */
    blob((const double (*)[2])d, 14, C_RED, OL); clip_blob((const double (*)[2])d, 14);
    static const double sd[][2] = { { 12, -30 }, { 6, -26 }, { 5, -14 }, { 6.8, -3 }, { 6, 18 }, { 14, 18 } }; blob(sd, 6, C_RED2, 0);
    strand(-6.4, -25, -5.4, -19, -4.6, -14, 1.5, C_RED3); if (sits) { strand(-7.6, -2, -11, 2.6, -17, 5.6, 1.4, C_RED3); strand(-2, -4, -6, 5, -16, 9.6, 0.8, C_RED2); strand(3, -4, 0, 6, -9, 12, 0.8, C_RED2); } else strand(-6.2, -7, -7.6, 1, -7, 9, 1.4, C_RED3);
    strand(-6, -14.6, 0, -11.6, 6.4, -14, 0.8, C_RED2); strand(-7, -10, 0, -9.4, 6, -12, 0.8, C_RED2); if (!sits) { strand(-2, -8, -3.4, 3, -2.8, 14, 0.8, C_RED2); strand(2.4, -7, 3, 4, 2.4, 14, 0.8, C_RED2); }
    CGContextRestoreGState(C); line((V){ -7, -27 }, (V){ 7.4, -27 }, 0.9, C_RED3); if (!sits) line((V){ 7, 6.6 }, (V){ 7.6, 14 }, 0.9, C_OUT);
    for (int i = 0; i < 7; i++) { double u = i / 3.0 - 1; oval(u * 4.6, -35.4 + (1 - u * u) * 2.8, 1.05, 1.05, 0xfdfaf4, 0.45); oval(u * 4.6 - 0.3, -35.7 + (1 - u * u) * 2.8, 0.35, 0.35, 0xffffff, 0); }      /* pearls */
    CGContextRestoreGState(C);
}
/* a limb that gets thinner towards the end */
static void taper(V a, V b, double w0, double w1, uint32_t c, double o)
{
    double l = hypot(b.x - a.x, b.y - a.y), nx = -(b.y - a.y) / l, ny = (b.x - a.x) / l; V q[] = { { a.x + nx * w0 / 2, a.y + ny * w0 / 2 }, { b.x + nx * w1 / 2, b.y + ny * w1 / 2 }, { b.x - nx * w1 / 2, b.y - ny * w1 / 2 }, { a.x - nx * w0 / 2, a.y - ny * w0 / 2 } };
    if (o > 0) { oval(a.x, a.y, w0 / 2, w0 / 2, c, o); oval(b.x, b.y, w1 / 2, w1 / 2, c, o); poly(q, 4, c, o); }
    path_poly(q, 4); fillc(c); CGContextFillPath(C); oval(a.x, a.y, w0 / 2, w0 / 2, c, 0); oval(b.x, b.y, w1 / 2, w1 / 2, c, 0);
}
static void draw_arm(const Pose *P, const Skel *s, int i)
{
    if (ONLY >= 0 && ONLY != P_ARMF + i) return;
    V u = dirv(P->arm[i][0]), f = dirv(P->arm[i][1]), q = { f.y, -f.x }; uint32_t c = i ? C_SKIN : C_SKIN2, w = i ? C_GLOVE : C_GLOVE2, d = i ? 0xcfd4e2 : 0xaeb5c8; double o = i ? 1 : -1;
    V g = vadd(s->wr[i], f, 2), tip = vadd(g, f, 4.4), th = vadd(vadd(g, f, 0.4), q, o * 1.8), tt = vadd(vadd(th, f, 2.6), q, o * 0.8);
    taper(g, tip, 3.8, 2.6, w, OL); taper(th, tt, 1.5, 1.2, w, OL * 0.8); taper(s->el[i], vadd(s->wr[i], f, 0.6), 4.7, 3.5, w, OL); taper(s->sh[i], s->el[i], 5, 4.4, c, OL);
    V m = vadd(s->sh[i], u, UARM * 0.56); taper(m, s->el[i], 5.3, 4.7, w, OL * 0.9); taper(s->el[i], vadd(s->wr[i], f, 0.6), 4.7, 3.5, w, 0); taper(g, tip, 3.8, 2.6, w, 0); taper(th, tt, 1.5, 1.2, w, 0);      /* long white gloves, well over the elbow */
    V n = { u.y, -u.x }; line(vadd(m, n, -2.5), vadd(m, n, 2.5), 0.7, d); V e = vadd(s->el[i], f, 1); line(vadd(e, q, -1.4), vadd(vadd(e, q, 1.2), f, 0.8), 0.6, d); line(vadd(g, q, -1), vadd(vadd(g, q, 1), f, 0.4), 0.5, d);
}
static void draw_leg(const Pose *P, const Skel *s, int i)
{
    if (ONLY >= 0 && ONLY != P_LEGF + i) return;
    V a = s->hipj[i], k = s->knee[i], n = s->ank[i]; double f = P->foot[i], cf = cos(f), sf = sin(f); uint32_t c = i ? C_SKIN : C_SKIN2, r = i ? C_RED : C_RED2; V b = { n.x + (k.x - n.x) * 0.1, n.y + (k.y - n.y) * 0.1 };
#define FT(X, Y) ((V){ n.x + (X) * cf - (Y) * sf, n.y + (X) * sf + (Y) * cf })
    taper(k, b, 5.4, 3.7, c, OL);
    V in[] = { FT(-1.9, -1.4), FT(2, -1.6), FT(2.4, 1.4), FT(-3.6, 2.6) }; poly(in, 4, c, 0.5);
    V heel[] = { FT(1.8, 0.2), FT(3.6, -0.4), FT(3.5, 4.3), FT(2.6, 4.3) }, shoe[] = { FT(3.4, -2.6), FT(3.9, -0.4), FT(3, 1.5), FT(0.2, 1.6), FT(-3.6, 4.1), FT(-7.6, 4.3), FT(-8.8, 3.4), FT(-6.6, 1.8), FT(-3.6, 0.3), FT(-1.4, 0.5), FT(1.6, -0.4) };
    poly(heel, 4, r, OL * 0.7); poly(shoe, 11, r, OL * 0.9); line(FT(-6.6, 2.7), FT(-4.4, 1.6), 0.7, C_RED3);
#undef FT
    taper(a, k, 6.8, 5.4, c, OL); taper(k, b, 5.4, 3.7, c, 0); if (i) line(vadd(k, (V){ -1.6, 0 }, 1), vadd(k, (V){ -0.2, 0.7 }, 1), 0.6, C_SHADE);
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
    if (only == P_HEAD && !PART) {                       /* the head as a piece of its own: the long hair hangs behind the body, so it is left out where the body is */
        PART = 1; uint32_t *b = render(P, only, mirror); PART = 2; uint32_t *h = render(P, only, mirror); PART = 0; uint32_t *t = render(P, P_TORSO, mirror);
        for (int i = 0; i < PW_ * PH_; i++) { uint32_t k = 255 - (t[i] >> 24), o = 0; uint32_t a = 255 - (h[i] >> 24); for (int j = 0; j < 32; j += 8) { uint32_t v = (b[i] >> j & 255) * k / 255; v = (h[i] >> j & 255) + v * a / 255; o |= (v > 255 ? 255 : v) << j; } h[i] = o; }
        free(b); free(t); return h;
    }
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
        fprintf(o, "/* generated by tools/jessa_render.m: Jessa's frames, ragdoll parts and joint tables (run-length words, like frames_z.c) */\n#pragma once\n");
        fprintf(o, "static const uint32_t JESSA_W[%d] = {", NW);
        for (int i = 0; i < NW; i++) fprintf(o, "%s0x%x,", i % 14 ? "" : "\n", W_[i]);
        fprintf(o, "\n};\nstatic const FrameSet JESSA_FS = {\n  .words = %d,\n  .off = {", NW);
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
