/* cen_render: draws Cen: a round white helmet with two antennae and a glowing face, a baggy cream shirt, brown trousers with torn ends and big white
   paws with black pads, turned inward. Same skeleton, poses and output as the others; writes src/cen_data.h.
   With -DLOOK=1 the helmet is off (src/cenb_data.h).
     sh tools/render.sh cen cenb   (Linux or Mac) */
#import <Cocoa/Cocoa.h>

#ifndef LOOK
#define LOOK 0
#endif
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
#define C_OUT   0x15151a
#define C_FUR   0xfbfbfd
#define C_FUR2  0xd9dbe4
#define C_SHELL 0xeceef2
#define C_SHEL2 0xc3c7d2
#define C_ANT   0x7d808a
#define C_ANT2  0x5a5d67
#define C_GLOW  0x35dff2
#define C_SHIRT 0xfef5d6
#define C_SHIR2 0xf8dfa2
#define C_SHIR3 0xe6c480
#define C_PANT  0x85633a
#define C_PANT2 0x694c2a
#define C_PANT3 0x9d794b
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
static void soft(uint32_t c, double a, int fill) { double r = ((c >> 16) & 255) / 255.0, g = ((c >> 8) & 255) / 255.0, b = (c & 255) / 255.0; if (fill) CGContextSetRGBFillColor(C, r, g, b, a); else CGContextSetRGBStrokeColor(C, r, g, b, a); }
/* one line of the face: light behind a visor, or ink on fur */
static void trace(double x0, double y0, double cx, double cy, double x1, double y1, double w)
{
    CGContextSetLineCap(C, kCGLineCapRound); if (LOOK) { strand(x0, y0, cx, cy, x1, y1, w, C_OUT); return; }
    static const double W[] = { 4.6, 3, 1.4 }, A[] = { 0.16, 0.3, 1 }; for (int i = 0; i < 3; i++) { CGContextBeginPath(C); CGContextMoveToPoint(C, x0, y0); CGContextAddQuadCurveToPoint(C, cx, cy, x1, y1); CGContextSetLineWidth(C, w * W[i] / 1.4); soft(C_GLOW, A[i], 0); CGContextStrokePath(C); }
    strand(x0, y0, cx, cy, x1, y1, w * 0.35, 0xc9fbff);
}
static void ring(double x, double y, double rx, double ry, double w)        /* the tall hollow eyes */
{
    CGRect r = CGRectMake(x - rx, y - ry, 2 * rx, 2 * ry); if (LOOK) { oval(x, y, rx, ry, 0xffffff, 0); strokec(C_OUT); CGContextSetLineWidth(C, w); CGContextStrokeEllipseInRect(C, r); return; }
    soft(C_GLOW, 0.13, 1); CGContextFillEllipseInRect(C, CGRectMake(x - rx - 2.4, y - ry - 2.4, 2 * rx + 4.8, 2 * ry + 4.8)); soft(C_GLOW, 0.2, 1); CGContextFillEllipseInRect(C, CGRectMake(x - rx - 1.2, y - ry - 1.2, 2 * rx + 2.4, 2 * ry + 2.4));
    oval(x, y, rx, ry, 0xf2feff, 0); strokec(C_GLOW); CGContextSetLineWidth(C, w); CGContextStrokeEllipseInRect(C, r); soft(0xc9fbff, 0.8, 0); CGContextSetLineWidth(C, w * 0.3); CGContextStrokeEllipseInRect(C, r);
}
static void face(int e)
{
    for (int q = 0; q < 2; q++) {
        double x = q ? 2.9 : -6.7, w = q ? 2.1 : 1.8, o = q ? 1 : -1, y = -1.4, l = 1.4;
        if (e == 4 || e == 6) { trace(x - w - 0.3, y + 0.6, x, y + (e == 4 ? 2.2 : 0.8), x + w + 0.3, y + 0.6, l); continue; }
        if (e == 5) { trace(x - w - 0.5, y + 1.6, x, y - 3.4, x + w + 0.5, y + 1.6, l); continue; }
        if (e == 2) { trace(x + o * w, y - 2.4, x, y - 1.2, x - o * w, y, l); trace(x - o * w, y, x, y + 1.2, x + o * w, y + 2.4, l); continue; }
        ring(x, y, w * (e == 1 ? 1.2 : 1), e == 1 ? 4.7 : e == 3 ? 2.9 : 4.1, l);
        if (e == 3) trace(x - o * (w + 0.4), y - 3.4, x, y - 4, x + o * (w + 0.6), y - 5.2, 1.1);
    }
    if (e == 1) ring(-2.3, 7.2, 1.7, 1.5, 1.2); else if (e == 5) { trace(-4.6, 6, -3.5, 8.4, -2.3, 6.3, 1.1); trace(-2.3, 6.3, -1, 8.4, 0.1, 6, 1.1); }
    else if (e == 2 || e == 3) trace(-4.8, 7.4, -2.3, 5.4, 0.3, 7.2, 1.1); else trace(-4.6, 6.7, -2.3, 6.4, 0.1, 6.6, 1.1);
}
/* an antenna: a spike with a light and a dark side */
static void antenna(double x0, double y0, double x1, double y1, double tx, double ty)
{
    double a[][2] = { { x0, y0 }, { tx, ty }, { x1, y1 } }, d[][2] = { { x0 * 0.35 + x1 * 0.65, y0 * 0.35 + y1 * 0.65 }, { tx, ty }, { x1, y1 } }; spikes((const double (*)[2])a, 3, C_ANT, OL); spikes((const double (*)[2])d, 3, C_ANT2, 0);
    line((V){ x0 * 0.72 + tx * 0.28 + 0.4, y0 * 0.72 + ty * 0.28 }, (V){ x0 * 0.35 + tx * 0.65 + 0.2, y0 * 0.35 + ty * 0.65 }, 0.7, 0xa9acb6);
}
static void draw_head(const Pose *P, const Skel *s)
{
    if (ONLY >= 0 && ONLY != P_HEAD) return;
    in_head(s); int e = P->expr;
    if (!LOOK) {                                        /* the helmet */
        antenna(-6.4, -9.6, 0.4, -12.4, 1.6, -26.6);
        oval(0, 0, 13, 13.4, C_SHELL, OL * 1.1);
        CGContextSaveGState(C); CGContextBeginPath(C); CGContextAddEllipseInRect(C, CGRectMake(-13, -13.4, 26, 26.8)); CGContextClip(C);
        static const double sd[][2] = { { 6, -16 }, { 9.6, -8 }, { 10, 1 }, { 6.4, 8.4 }, { -1, 11.6 }, { -9, 10.4 }, { -8, 18 }, { 18, 18 }, { 18, -14 } }; blob(sd, 9, C_SHEL2, 0);
        static const double hi[][2] = { { -10.6, -5.4 }, { -7.6, -10 }, { -2, -11.8 }, { -5, -9.4 }, { -8.6, -5 }, { -9.8, -1.6 } }; blob(hi, 6, 0xffffff, 0); oval(7.4, 7.6, 1.9, 1, 0xf6f8fb, 0);
        strand(8.6, -13, 13, -4, 8.8, 10.6, 0.7, 0xa3a8b5);      /* where the two halves meet */
        CGContextRestoreGState(C);
        antenna(3.8, -9.4, 9.8, -4.6, 17.4, -22.4); face(e);
    } else {                                            /* without it: white fur, soft ears, the hair pressed flat and sticking up */
        static const double e0[][2] = { { -10.6, -5 }, { -9.8, -17.4 }, { -2, -11 } }, e1[][2] = { { 1.4, -11 }, { 9.8, -18.2 }, { 11.4, -5 } }, i0[][2] = { { -8.8, -8 }, { -8.8, -14.2 }, { -4.8, -10.8 } }, i1[][2] = { { 4.4, -10.8 }, { 8.9, -14.8 }, { 9.6, -8 } };
        spikes(e0, 3, C_FUR2, OL); spikes(e1, 3, C_FUR, OL); spikes(i0, 3, 0x3a3a44, 0); spikes(i1, 3, 0x3a3a44, 0);
        static const double h[][2] = { { -11.4, -4 }, { -6.6, -10.6 }, { 0, -12 }, { 7, -10.6 }, { 11.8, -4 }, { 12.2, 3 }, { 13.6, 6.8 }, { 9, 9 }, { 3.6, 11.6 }, { -2.4, 12 }, { -8, 10 }, { -12.6, 7.4 }, { -11.8, 2.4 } }; blob(h, 13, C_FUR, OL);
        clip_blob(h, 13); static const double sd[][2] = { { 9, -12 }, { 9.6, -2 }, { 8, 6 }, { 0, 10 }, { -8, 9 }, { -6, 16 }, { 16, 16 }, { 16, -10 } }; blob(sd, 8, C_FUR2, 0); oval(-9.4, 4.2, 2, 1.2, 0xf6c3c4, 0); oval(6.4, 4.4, 2.3, 1.2, 0xeeb8bc, 0); CGContextRestoreGState(C);
        Lock t[] = { { -4.6, -9.6, -9.8, -5.6, 5, -1.4, C_FUR }, { -0.4, -10.4, -3.6, -4.4, 5.4, -1.2, C_FUR }, { 4, -10, 4.4, -4.8, 5.4, 1, C_FUR }, { 1.2, -11, -2.4, -17.6, 3.8, 1.4, C_FUR }, { 3, -11, 5.4, -17, 3.6, -1.2, C_FUR } }; locks(t, 5, 0.8); oval(0, -9.2, 6.6, 1.9, C_FUR, 0);
        face(e); static const double n[][2] = { { -3.4, 3.4 }, { -1.4, 3.4 }, { -2.4, 4.6 } }; spikes(n, 3, 0x3a3a44, 0.2);
    }
    CGContextRestoreGState(C);
}
static void draw_torso(const Pose *P, const Skel *s)
{
    if (ONLY >= 0 && ONLY != P_TORSO) return;
    at(P->hip, P->lean);
    static const double nk[][2] = { { -3, -42 }, { 3.2, -42 }, { 3.6, -32 }, { -3.4, -32 } }; spikes(nk, 4, C_FUR2, OL);
    static const double hp[][2] = { { -9, -4 }, { 9.4, -4 }, { 9.6, 3 }, { 0, 4.4 }, { -9.2, 3 } }; spikes(hp, 5, C_PANT, OL);
    static const double b[][2] = { { -5, -36.2 }, { -10.6, -33 }, { -11.6, -25 }, { -10.6, -12 }, { -11.6, 0.6 }, { -4, 2.2 }, { 5, 2 }, { 12, 0.4 }, { 11, -12 }, { 12, -25 }, { 11, -33 }, { 5.4, -36.2 }, { 0.2, -34 } }; blob(b, 13, C_SHIRT, OL);
    clip_blob(b, 13); static const double sd[][2] = { { 14, -34 }, { 8.6, -28 }, { 8, -14 }, { 6.6, -4 }, { 8, 6 }, { 16, 6 } }; blob(sd, 6, C_SHIR2, 0);
    static const double hm[][2] = { { -14, -3 }, { -5, -1.6 }, { 5, -1.8 }, { 14, -3.6 }, { 14, 6 }, { -14, 6 } }; blob(hm, 6, C_SHIR2, 0); strand(-7, -31, -8.6, -20, -7.8, -9, 1.8, 0xfffcef);
    strand(-3, -4.4, -2, -7.4, -3.6, -11, 0.7, C_SHIR3); strand(4.6, -4, 4.2, -8, 6.4, -12.6, 0.7, C_SHIR3); CGContextRestoreGState(C);
    static const double cl[][2] = { { -6, -36.4 }, { -3.4, -37.8 }, { 0, -36.6 }, { 3.6, -37.8 }, { 6.4, -36.4 }, { 3.6, -33.4 }, { 0.2, -32.6 }, { -3.2, -33.4 } }; blob(cl, 8, C_SHIR2, 0.8);
    CGContextRestoreGState(C);
}
static void taper(V a, V b, double w0, double w1, uint32_t c, double o)
{
    double l = hypot(b.x - a.x, b.y - a.y), nx = -(b.y - a.y) / l, ny = (b.x - a.x) / l; V q[] = { { a.x + nx * w0 / 2, a.y + ny * w0 / 2 }, { b.x + nx * w1 / 2, b.y + ny * w1 / 2 }, { b.x - nx * w1 / 2, b.y - ny * w1 / 2 }, { a.x - nx * w0 / 2, a.y - ny * w0 / 2 } };
    if (o > 0) { oval(a.x, a.y, w0 / 2, w0 / 2, c, o); oval(b.x, b.y, w1 / 2, w1 / 2, c, o); poly(q, 4, c, o); }
    path_poly(q, 4); fillc(c); CGContextFillPath(C); oval(a.x, a.y, w0 / 2, w0 / 2, c, 0); oval(b.x, b.y, w1 / 2, w1 / 2, c, 0);
}
static void toe(V p, double a, double r, double l, uint32_t c, double o)      /* one finger of a paw, pointing along a */
{ at(p, a); oval(0, l * 0.4, r, l, c, o); CGContextRestoreGState(C); }
static void draw_arm(const Pose *P, const Skel *s, int i)
{
    if (ONLY >= 0 && ONLY != P_ARMF + i) return;
    double a = P->arm[i][1], o = i ? 1 : -1; V f = dirv(a), q = { f.y, -f.x }; uint32_t c = i ? C_FUR : C_FUR2, w = i ? C_SHIRT : 0xf6e6b8, d = i ? C_SHIR2 : C_SHIR3, pad = 0x1d1d24;
    V palm = vadd(s->wr[i], f, 2.2), cuff = vadd(s->el[i], f, 1.6), up = dirv(P->arm[i][0]), uq = { up.y, -up.x };
    /* the paw: four toes and one on each side, the palm turned to the body: only the edge of its pads shows */
    taper(s->el[i], s->wr[i], 5.4, 5.8, c, OL); CGContextSaveGState(C); CGContextTranslateCTM(C, palm.x, palm.y); CGContextScaleCTM(C, 1.42, 1.42); CGContextTranslateCTM(C, -palm.x, -palm.y);
    static const double A[] = { -1.45, 1.45, -0.62, 0.62, -0.21, 0.21 };
    for (int pass = 0; pass < 2; pass++) for (int k = 0; k < 6; k++) { V r = dirv(a + A[k]); toe(vadd(palm, r, k < 2 ? 3.4 : 4), a + A[k], 1.55, k < 2 ? 1.9 : 2.7, c, pass ? 0 : OL * 0.65); }
    for (int k = 0; k < 6; k++) { V r = dirv(a + A[k]); toe(vadd(palm, r, k < 2 ? 3 : 3.6), a + A[k], 1.55, k < 2 ? 1.9 : 2.7, c, 0); } oval(palm.x, palm.y, 4, 3.8, c, 0);
    for (int k = 0; k < 5; k++) if (k != 1 && i) line(vadd(palm, dirv(a + (k == 0 ? -0.42 : k == 2 ? 0 : k == 3 ? 0.42 : 0)), 4.4), vadd(palm, dirv(a + (k == 0 ? -0.42 : k == 2 ? 0 : k == 3 ? 0.42 : 0)), 6.4), 0.55, C_OUT);
    V in = q.x * (i ? -1 : 1) < 0 ? vadd((V){ 0, 0 }, q, -1) : q;          /* toward the body: where the palm is turned */
    if (!i) {                                       /* the far paw shows its front: the pad and four toe beans */
        at(vadd(palm, f, -0.3), a); oval(0, 0, 2.3, 1.8, pad, 0); CGContextRestoreGState(C);
        for (int k = 2; k < 6; k++) { at(vadd(palm, dirv(a + A[k] * 1.25), 4.3), a + A[k] * 1.25); oval(0, 0, 0.68, 0.92, pad, 0); CGContextRestoreGState(C); }
        CGContextRestoreGState(C);
    } else {
    at(vadd(palm, in, 3.7), a); oval(0, 0, 1.0, 2.5, pad, 0); CGContextRestoreGState(C);
    for (int k = 0; k < 2; k++) { at(vadd(vadd(palm, f, k ? 5.6 : 3.8), in, k ? 1.9 : 3.5), a); oval(0, 0, 0.75, 0.9, pad, 0); CGContextRestoreGState(C); }
    CGContextRestoreGState(C);
    }
    /* a wide sleeve down to the elbow */
    V sl[] = { vadd(s->sh[i], uq, -4.2), vadd(vadd(s->el[i], up, -4), uq, -5.6), vadd(cuff, q, -5.4), vadd(vadd(cuff, f, 1.3), q, 0), vadd(cuff, q, 5.4), vadd(vadd(s->el[i], up, -4), uq, 5.6), vadd(s->sh[i], uq, 4.2), vadd(s->sh[i], up, -4) };
    double z[8][2]; for (int k = 0; k < 8; k++) { z[k][0] = sl[k].x; z[k][1] = sl[k].y; } blob((const double (*)[2])z, 8, w, OL); clip_blob((const double (*)[2])z, 8);
    line(vadd(vadd(cuff, f, 0.2), q, -8), vadd(vadd(cuff, f, 0.2), q, 8), 4.6, d); line(vadd(s->sh[i], uq, o * 4), vadd(s->el[i], uq, o * 5), 2, d); CGContextRestoreGState(C);
    line(vadd(vadd(s->el[i], up, -3), uq, o * 1), vadd(vadd(s->el[i], up, -5.6), uq, o * 3), 0.6, C_SHIR3);
}
static void draw_leg(const Pose *P, const Skel *s, int i)
{
    if (ONLY >= 0 && ONLY != P_LEGF + i) return;
    V a = s->hipj[i], k = s->knee[i], n = s->ank[i]; double f = P->foot[i], cf = cos(f), sf = sin(f), l = hypot(n.x - k.x, n.y - k.y); V d = { (n.x - k.x) / l, (n.y - k.y) / l }, q = { d.y, -d.x }, b = vadd(n, d, -4);
    uint32_t c = i ? C_FUR : C_FUR2, w = i ? C_PANT : C_PANT2;
#define FT(X, Y) ((V){ n.x + (X) * cf - (Y) * sf, n.y + (X) * sf + (Y) * cf })
    taper(b, n, 5, 5, c, OL); double ft[][2] = { { 3.6, 4.2 }, { 4, 0.8 }, { 0.6, -1.8 }, { -4.6, -1 }, { -8, 1.4 }, { -8, 4.2 }, { -2, 4.4 } }; for (int j = 0; j < 7; j++) { V v = FT(ft[j][0], ft[j][1]); ft[j][0] = v.x; ft[j][1] = v.y; } blob((const double (*)[2])ft, 7, c, OL);
    line(FT(-7, 3.8), FT(-6.2, 1.6), 0.6, C_OUT); line(FT(-4.6, 4), FT(-4, 1.8), 0.6, C_OUT); line(FT(-2.2, -0.4), FT(2.6, 0), 0.8, i ? 0xffffff : C_FUR);
    /* wide trousers, torn at the ends */
    V h[] = { vadd(k, q, -4.6), vadd(b, q, -5), vadd(vadd(b, d, 2.8), q, -4.2), vadd(vadd(b, d, 0.7), q, -2.4), vadd(vadd(b, d, 3.4), q, -0.6), vadd(vadd(b, d, 1), q, 1.2), vadd(vadd(b, d, 3), q, 3), vadd(vadd(b, d, 0.8), q, 4), vadd(vadd(b, d, 1.6), q, 5), vadd(k, q, 4.6) };
    taper(a, k, 9.6, 9.2, w, OL); poly(h, 10, w, OL); taper(a, k, 9.6, 9.2, w, 0);
    line(vadd(k, q, i ? 3.2 : 2.6), vadd(b, q, 3.6), 1.6, i ? C_PANT2 : 0x553c20); line(vadd(a, q, -2.6), vadd(k, q, -2.8), 1.2, i ? C_PANT3 : C_PANT); line(vadd(k, q, -2.8), vadd(b, q, -3), 1, i ? C_PANT3 : C_PANT); line(vadd(k, q, -1), vadd(vadd(k, q, 2), d, -1), 0.7, i ? C_PANT2 : 0x553c20);
#undef FT
}
static void draw_all(const Pose *P)
{
    Skel s; skel(P, &s);
    draw_arm(P, &s, 0); draw_leg(P, &s, 0); draw_leg(P, &s, 1); draw_torso(P, &s); draw_head(P, &s); draw_arm(P, &s, 1);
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
        fprintf(o, "/* generated by tools/cen_render.m: Cen' frames, ragdoll parts and joint tables (run-length words, like frames_z.c) */\n#pragma once\n");
        fprintf(o, "static const uint32_t %s_W[%d] = {", LOOK ? "CENB" : "CEN", NW);
        for (int i = 0; i < NW; i++) fprintf(o, "%s0x%x,", i % 14 ? "" : "\n", W_[i]);
        fprintf(o, "\n};\nstatic const FrameSet %s_FS = {\n  .words = %d,\n  .off = {", LOOK ? "CENB" : "CEN", NW);
        for (int fi = 0; fi < 2; fi++) { fprintf(o, "{"); for (int f = 0; f < FCOUNT; f++) fprintf(o, "%d,", off[fi][f]); fprintf(o, "},"); }
        fprintf(o, "},\n  .head = {");
        for (int fi = 0; fi < 2; fi++) { fprintf(o, "{"); for (int f = 0; f < FCOUNT; f++) fprintf(o, "{%d,%d},", head[fi][f][0], head[fi][f][1]); fprintf(o, "},"); }
        fprintf(o, "},\n  .grab_y10 = 310, .head_r10 = 150, .head_top10 = 190, .half_w = 20,\n  .joint = {");
        for (int fi = 0; fi < 2; fi++) { fprintf(o, "{"); for (int f = 0; f < FCOUNT; f++) { fprintf(o, "{"); for (int k = 0; k < J_COUNT; k++) fprintf(o, "{%d,%d},", jt[fi][f][k][0], jt[fi][f][k][1]); fprintf(o, "},"); } fprintf(o, "},"); }
        fprintf(o, "},\n  .loff = {");
        for (int r = 0; r < 6; r++) { fprintf(o, "{"); for (int l = 0; l < P_COUNT; l++) fprintf(o, "%d,", loff[r][l]); fprintf(o, "},"); }
        fprintf(o, "},\n  .ljoint = {");
        for (int r = 0; r < 6; r++) { fprintf(o, "{"); for (int j = 0; j < 5; j++) fprintf(o, "{%d,%d},", lj[r][j][0], lj[r][j][1]); fprintf(o, "},"); }
        fprintf(o, "},\n  .rigid = 0, .acc_r10 = 145, .acc_top10 = 150, .acc_eye10 = 10,\n};\n");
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
