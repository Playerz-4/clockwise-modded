/* ruby_render: draws Ruby Rose of RWBY: short black hair that turns red at the tips, silver eyes, a long red hooded cloak, a black corset laced in
   red over long pale sleeves, a dark red skirt with a belt, black stockings and boots. Same skeleton, poses and output as the others; writes src/ruby_data.h.
     sh tools/render.sh ruby   (Linux or Mac) */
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
#define C_OUT   0x170d12
#define C_SKIN  0xfbe3d8
#define C_SKIN2 0xe9bfb4
#define C_HAIR  0x261a22
#define C_TIP   0xa81c2c
#define C_EYE   0xb4bcc8
#define C_CLOAK 0xcc1a28
#define C_CLOAK2 0x8e1020
#define C_CORS  0x2a2027
#define C_SLEEVE 0xe6e2ea
#define C_SLEEVE2 0xc6c0cf
#define C_SKIRT 0x8a1322
#define C_SKIRT2 0x650c18
#define C_LEG   0x33262d
#define C_LEG2  0x271c22
#define C_STRAP 0x7a4038
#define C_METAL 0xc9ccd4
static const double OL = 1.4;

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
static const double TORSO = 35, UARM = 14, FARM = 11, THIGH = 20.5, SHIN = 20.5, HK = 1.2;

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
    s->sh[0] = vadd(base, s->perp, -9.8); s->sh[1] = vadd(base, s->perp, 10.4);
    for (int i = 0; i < 2; i++) {
        s->el[i] = vadd(s->sh[i], dirv(p->arm[i][0]), UARM);
        s->wr[i] = vadd(s->el[i], dirv(p->arm[i][1]), FARM);
        s->glove[i] = vadd(s->wr[i], dirv(p->arm[i][1]), 4.5);
    }
    s->hipj[0] = vadd(p->hip, s->perp, -4.8); s->hipj[1] = vadd(p->hip, s->perp, 5);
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
static void clip_blob(const double (*p)[2], int n)
{
    CGContextSaveGState(C); CGContextBeginPath(C); CGContextMoveToPoint(C, p[0][0], p[0][1]);
    for (int i = 0; i < n; i++) { const double *a = p[(i + n - 1) % n], *b = p[i], *d = p[(i + 1) % n], *e = p[(i + 2) % n]; CGContextAddCurveToPoint(C, b[0] + (d[0] - a[0]) / 6, b[1] + (d[1] - a[1]) / 6, d[0] - (e[0] - b[0]) / 6, d[1] - (e[1] - b[1]) / 6, d[0], d[1]); }
    CGContextClosePath(C); CGContextClip(C);
}

/* an arm or a leg that gets slimmer */
static void taper(V a, V b, double wa, double wb, uint32_t c, double o)
{
    double dx = b.x - a.x, dy = b.y - a.y, l = hypot(dx, dy); if (l < 0.01) return; double nx = -dy / l, ny = dx / l;
    for (int pass = o > 0 ? 0 : 1; pass < 2; pass++) { double g = pass ? 0 : o, p = wa / 2 + g, q = wb / 2 + g; V v[4] = { { a.x + nx * p, a.y + ny * p }, { b.x + nx * q, b.y + ny * q }, { b.x - nx * q, b.y - ny * q }, { a.x - nx * p, a.y - ny * p } }; path_poly(v, 4); fillc(pass ? c : C_OUT); CGContextFillPath(C);
        CGContextFillEllipseInRect(C, CGRectMake(a.x - p, a.y - p, 2 * p, 2 * p)); CGContextFillEllipseInRect(C, CGRectMake(b.x - q, b.y - q, 2 * q, 2 * q)); }
}
/* locks of hair that turn red towards the end */
static void tipped(const Lock *k, int n, double ol, double from)
{
    locks(k, n, ol);
    for (int i = 0; i < n; i++) {
        double dx = k[i].tx - k[i].x, dy = k[i].ty - k[i].y, d = hypot(dx, dy); dx /= d; dy /= d; static const uint32_t G[4] = { 0x43151f, 0x641620, 0x861824, 0xa81c2c };
        CGContextSaveGState(C); lock_path(&k[i]); CGContextClip(C);
        for (int g = 0; g < 4; g++) { double t = d * (from + (1 - from) * g * 0.2); V a = { k[i].x + dx * t, k[i].y + dy * t }, v[4] = { { a.x - dy * 9, a.y + dx * 9 }, { a.x - dy * 9 + dx * 20, a.y + dx * 9 + dy * 20 }, { a.x + dy * 9 + dx * 20, a.y - dx * 9 + dy * 20 }, { a.x + dy * 9, a.y - dx * 9 } }; path_poly(v, 4); fillc(G[g]); CGContextFillPath(C); }
        CGContextRestoreGState(C);
    }
}
static void draw_back(const Pose *P, const Skel *s)
{
    if (ONLY < 0 || ONLY == P_TORSO) {                  /* the cloak: it blows back a little, torn at the bottom */
        int sits = !P->leg_ik[0] && P->th[0] > 1.2; at(P->hip, P->lean * 0.4);
        if (sits) { static const double c[][2] = { { -7, -36 }, { 8, -36 }, { 15, -20 }, { 20, -4 }, { 29, 5 }, { 31, 9.4 }, { 24, 9 }, { 10, 9.4 }, { -4, 8 }, { -9, -10 } }; blob(c, 10, C_CLOAK2, OL); strand(12, -20, 15, -6, 25, 6, 1.6, 0xae1624); strand(8, -14, 10, 0, 17, 7, 1.2, 0x6c0c18); }
        else {
            static const double c[][2] = { { -7, -37 }, { 8, -37 }, { 13, -26 }, { 16, -10 }, { 20.6, 6 }, { 27, 20 }, { 29.4, 26 }, { 24, 24.4 }, { 24.4, 30 }, { 18.6, 26 }, { 17, 32 }, { 11.6, 26.4 }, { 7.6, 31 }, { 3, 25 }, { -2, 28.4 }, { -6, 22 }, { -11, 24 }, { -13.4, 15 }, { -12, -4 }, { -10, -24 } }; spikes(c, 20, C_CLOAK2, OL);
            static const double l1[][2] = { { 10, -28 }, { 13, -12 }, { 17, 6 }, { 22.4, 21 }, { 18, 18 }, { 12.6, 0 } }, l2[][2] = { { -9, -14 }, { -9.6, 4 }, { -9.4, 20 }, { -11.6, 14 }, { -11, -2 } }; blob(l1, 6, 0xb11826, 0); blob(l2, 5, 0xb11826, 0);
            strand(3, 6, 4, 14, 8, 26, 1.4, 0x660b17); strand(12, 8, 14, 16, 17.4, 25, 1.2, 0x660b17); strand(-4, 8, -4.6, 14, -4, 21, 1.1, 0x660b17);
        }
        CGContextRestoreGState(C);
    }
    if (ONLY >= 0 && ONLY != P_HEAD) return;
    in_head(s);                                         /* chin-length, choppy, and the ends flick out */
    static const Lock k[] = { { 9.6, -3, 21.4, 4.4, 8, 2, C_HAIR }, { 9.4, 0, 20.6, 9.8, 8, 2, C_HAIR }, { 8, 3, 17, 14.6, 8, 1.6, C_HAIR }, { 4, 6, 10, 16.4, 8, 1, C_HAIR }, { -9.4, -1, -19.4, 7, 7, -2, C_HAIR }, { -8.6, 2, -17, 12.4, 7.6, -1.6, C_HAIR }, { -5, 6, -11, 15.6, 7.6, -1, C_HAIR } };
    static const double nape[][2] = { { -12, -4 }, { 12.6, -4 }, { 11.6, 7 }, { 5, 11.6 }, { -5, 11.6 }, { -11, 7 } }; blob(nape, 6, C_HAIR, OL);
    tipped(k, 7, OL, 0.5); blob(nape, 6, 0x1c1219, 0); CGContextRestoreGState(C);
}
static void draw_head(const Pose *P, const Skel *s)
{
    if (ONLY >= 0 && ONLY != P_HEAD) return;
    if (ONLY == P_HEAD) draw_back(P, s);
    in_head(s); int e = P->expr; const uint32_t shine = 0x4d3542;
    static const double cap[][2] = { { -13, 2 }, { -13.8, -5 }, { -10, -12.2 }, { -1, -15.6 }, { 8.8, -13.6 }, { 13.8, -6.4 }, { 13.2, 3 }, { 0, 6 } }; blob(cap, 8, C_HAIR, OL);
    static const double h[][2] = { { -10.8, -6 }, { 0, -11 }, { 10.8, -6 }, { 11.2, 1.6 }, { 8.2, 7.6 }, { 2.4, 11.6 }, { -1.6, 12.6 }, { -5.6, 10.8 }, { -10, 6 }, { -11.4, 1 } }; blob(h, 10, C_SKIN, OL * 0.9);
    clip_blob(h, 10); static const double sh[][2] = { { -14, -12 }, { 14, -12 }, { 13.4, -0.6 }, { 6, -3.4 }, { -2, -2.6 }, { -13, 2 } }; blob(sh, 6, C_SKIN2, 0); CGContextRestoreGState(C);      /* the shadow of the fringe */
    oval(-7.6, 6.4, 2.4, 1, 0xf9c3b9, 0); oval(6, 6.4, 2.6, 1, 0xf9c3b9, 0);
    for (int k = 0; k < 2; k++) {                       /* big, soft, silver */
        double x = k ? 4.6 : -6.1, w = k ? 3 : 2.6, o = k ? 1 : -1;
        if (e == 4 || e == 6) { strand(x - w, 1.6, x, 4.2, x + w, 1.6, 1.2, C_OUT); line((V){ x + o * w, 1.6 }, (V){ x + o * (w + 1), 1 }, 0.9, C_OUT); continue; }
        if (e == 5) { strand(x - w, 3.2, x, -1.4, x + w, 3.2, 1.3, C_OUT); continue; }
        if (e == 2) { line((V){ x + o * w, -1.2 }, (V){ x - o * w * 0.8, 1.4 }, 1.2, C_OUT); line((V){ x - o * w * 0.8, 1.4 }, (V){ x + o * w, 3.8 }, 1.2, C_OUT); continue; }
        double g = e == 1 ? 4.4 : 3.7; oval(x, 1.8, w, g, 0xffffff, 0);
        oval(x - 0.2, 2, w * 0.86, g * 0.94, 0x3c434f, 0); oval(x - 0.2, 2.8, w * 0.72, g * 0.72, 0x8b95a6, 0); oval(x - 0.2, 4, w * 0.52, g * 0.36, 0xdfe6ef, 0); oval(x - 0.2, 1.8, 0.95, 1.5, 0x171a22, 0);
        oval(x - 1, 0.2, 1, 1.1, 0xffffff, 0); oval(x + 0.9, 3.7, 0.5, 0.55, 0xffffff, 0);
        strand(x - w - 0.2, 0.8, x - o * 0.4, -3.6 - (e == 1 ? 0.9 : 0), x + w + 0.2, 0.8, 1.4, C_OUT); line((V){ x + o * (w + 0.1), 0.7 }, (V){ x + o * (w + 1.2), -0.2 }, 1, C_OUT); strand(x - w * 0.6, 5.5, x, 6, x + w * 0.6, 5.5, 0.5, 0x8a5a58);
        double by = e == 1 ? -5.4 : -4.1; strand(x - w * 0.9, by + (k ? 0.1 : 0.7) + (e == 3 && k ? 0 : 0), x, by - 0.7 - (e == 3 ? 0.6 : 0), x + w * 0.9, by + (k ? 0.7 : 0.1), 0.8, C_HAIR);
    }
    line((V){ -1.9, 6.7 }, (V){ -2.2, 7.1 }, 0.7, 0xdc9f94);
    if (e == 1) oval(-1.2, 9.5, 1.3, 1.4, 0x8a2433, 0.6);
    else if (e == 5) { static const double q[][2] = { { -3.8, 8.4 }, { -1.2, 8.8 }, { 1.6, 8.2 }, { 0, 10.8 }, { -2.2, 10.9 } }; blob(q, 5, 0x8a2433, 0.6); }
    else { double c = e == 2 || e == 3 ? -0.8 : e == 4 ? 0.3 : 0.9; strand(-3.4, 9.1 - c * 0.3, -1.2, 9.4 + c, 1.2, 8.9 - c * 0.4, 0.95, 0x9c3f48); }
    /* parted on one side; it falls past the cheeks */
    static const Lock side[] = { { -11.4, -5, -12.8, 11.4, 5, 1.5, C_HAIR }, { 11.6, -5, 13.6, 11, 5, -1.5, C_HAIR } }; tipped(side, 2, 0.8, 0.5);
    static const Lock f[] = { { 2.4, -11, -12.8, 4.4, 7, 4, C_HAIR }, { 3, -11.4, -9, 0.4, 7, 3, C_HAIR }, { 3.6, -11.8, -4, -0.8, 6.4, 2, C_HAIR }, { 5, -11.4, 12.8, 2.8, 7, -3.4, C_HAIR }, { 4.8, -11.8, 9, -1.8, 5.4, -1.6, C_HAIR } }; tipped(f, 5, 0.8, 0.72);
    static const double cr[][2] = { { -12.4, -5.4 }, { -9.4, -11.6 }, { -1, -14.8 }, { 8.4, -13 }, { 12.8, -6.6 }, { 9.4, -8.6 }, { 4.4, -10.6 }, { -2, -8.6 }, { -8, -5 } }; blob(cr, 9, C_HAIR, 0);
    static const Lock top[] = { { 1, -13.4, -6.4, -17.4, 4.6, 1.2, C_HAIR }, { 4, -13, 9.8, -17, 4.4, -1.2, C_HAIR } }; locks(top, 2, 0.8); static const double jn[][2] = { { -3, -13 }, { 2, -14.6 }, { 7, -13 }, { 4, -10.8 }, { -1, -11 } }; blob(jn, 5, C_HAIR, 0);
    strand(4, -13, -4, -11, -9.6, -4.6, 0.6, 0x120a0f); strand(4.6, -13, 9, -10, 11, -4.6, 0.6, 0x120a0f); strand(1, -13.2, -6.4, -11.6, -10.4, -6.4, 1.3, shine); strand(6.6, -12.4, 9.6, -10.6, 11.4, -7, 1.1, shine); strand(0, -10.4, -4, -8.6, -6.4, -5, 0.8, shine);
    CGContextRestoreGState(C);
}
static void draw_torso(const Pose *P, const Skel *s)
{
    if (ONLY >= 0 && ONLY != P_TORSO) return;
    if (ONLY == P_TORSO) draw_back(P, s);
    at(P->hip, P->lean); int sits = !P->leg_ik[0] && P->th[0] > 1.2;
    double sk[][2] = { { -6.4, -11 }, { 6.8, -11 }, { 10.4, -2 }, { 14.6, 7.4 }, { 9.6, 9.4 }, { 5, 8.6 }, { 0, 10 }, { -5, 8.6 }, { -9.4, 9.4 }, { -14, 7.4 }, { -10, -2 } };
    if (sits) { static const double q[][2] = { { 11, 6 }, { 6, 8.6 }, { 0, 9 }, { -6, 8.6 }, { -12.4, 7 }, { -16, 1 }, { -9.4, -6 } }; for (int i = 0; i < 7; i++) { sk[4 + i][0] = q[i][0]; sk[4 + i][1] = q[i][1]; } sk[3][0] = 11; sk[3][1] = 2; }
    blob((const double (*)[2])sk, 11, 0x9c1626, OL); clip_blob((const double (*)[2])sk, 11);      /* a pleated skirt */
    if (!sits) for (int i = 0; i < 4; i++) { double t = -1.05 + i * 0.7, x = t * 13; V v[3] = { { t * 5, -10 }, { x - 0.6, 12 }, { x + 3, 12 } }; path_poly(v, 3); fillc(0x6e0e1b); CGContextFillPath(C); }
    strand(-9, -8, 0, -4.4, 10, -5.4, 3, 0x5a0a16); CGContextRestoreGState(C);
    /* neck, the dark mesh above it, and the corset: taken in at the waist */
    line((V){ 0, -40 }, (V){ 0, -34 }, 5 + 2 * OL, C_OUT); line((V){ 0, -40 }, (V){ 0, -34 }, 5, C_SKIN2);
    static const double up[][2] = { { -7.6, -34.6 }, { 0, -35.6 }, { 8, -34.6 }, { 8.8, -29 }, { 8, -23 }, { -7.8, -23 }, { -8.6, -29 } }; blob(up, 7, 0x6b474f, OL);
    static const double b[][2] = { { -8.4, -28.6 }, { -4.4, -30.4 }, { 0, -27.6 }, { 4.6, -30.4 }, { 8.8, -28.6 }, { 8, -22 }, { 6.4, -15 }, { 7.2, -9.6 }, { 0, -8.4 }, { -6.8, -9.6 }, { -6, -15 }, { -7.6, -22 } }; blob(b, 12, C_CORS, OL * 0.9); clip_blob(b, 12);
    strand(8.6, -28, 6.6, -18, 7.6, -9, 3, 0x1a1218); strand(-6.4, -27, -5, -19, -5.2, -13, 1, 0x4a3843); CGContextRestoreGState(C);
    static const double r[][2] = { { -2.4, -28.6 }, { 0, -27.2 }, { 2.6, -28.6 }, { 2, -10.6 }, { -1.8, -10.6 } }; spikes(r, 5, C_CLOAK, 0);
    for (int i = 0; i < 4; i++) { double y = -26 + i * 3.9; line((V){ -2.2, y }, (V){ 2.4, y + 2.8 }, 0.75, C_OUT); line((V){ 2.4, y }, (V){ -2.2, y + 2.8 }, 0.75, C_OUT); oval(-3.4, y, 0.5, 0.5, C_METAL, 0); oval(3.6, y, 0.5, 0.5, C_METAL, 0); }
    /* the belt sits askew, with a buckle and the silver rose */
    strand(-7.4, -12.4, 0, -7.6, 9.6, -6.4, 3.2 + 1.6, C_OUT); strand(-7.4, -12.4, 0, -7.6, 9.6, -6.4, 3.2, C_STRAP); strand(-7.2, -13, 0, -8.4, 9.4, -7.2, 0.7, 0x9d5f50);
    at((V){ -0.6, -9 }, D2R(-20)); CGContextSetLineWidth(C, 1); strokec(C_METAL); { V v[4] = { { -1.7, -1.9 }, { 1.7, -1.9 }, { 1.7, 1.9 }, { -1.7, 1.9 } }; path_poly(v, 4); CGContextStrokePath(C); } CGContextRestoreGState(C);
    oval(7.4, -6.4, 2.7, 2.7, C_METAL, 0.7); strand(5.8, -6.4, 7.2, -9.2, 9, -6.6, 0.6, 0x747986); strand(6.2, -5.4, 8, -3.8, 9, -5.6, 0.6, 0x747986); oval(7.4, -6.5, 0.8, 0.8, 0x747986, 0);
    /* the hood lies round her neck in folds */
    static const double hd[][2] = { { -10.4, -33.4 }, { -9.6, -37 }, { -4, -39 }, { 4, -39.2 }, { 10, -37.4 }, { 11.6, -33.6 }, { 8, -30.6 }, { 1, -30 }, { -6, -30.4 } }; blob(hd, 9, C_CLOAK, OL * 0.9); clip_blob(hd, 9);
    strand(-10, -31.4, 0, -28.6, 11, -31.6, 2.2, 0xa01421); strand(-10.4, -35.6, -2, -31.8, 8, -35.8, 0.9, C_CLOAK2); strand(-6, -38, 3, -33.8, 11.6, -35, 0.9, C_CLOAK2); strand(-8, -36.6, -2, -34, 3, -34.6, 0.9, 0xe64350); CGContextRestoreGState(C);
    CGContextRestoreGState(C);
}
static void draw_arm(const Pose *P, const Skel *s, int i)
{
    if (ONLY >= 0 && ONLY != P_ARMF + i) return;
    V u = dirv(P->arm[i][0]), f = dirv(P->arm[i][1]), q = { f.y, -f.x }; uint32_t c = i ? C_SLEEVE : C_SLEEVE2, g0 = i ? C_CORS : 0x20171d; V g = vadd(s->wr[i], f, 4.4), th = vadd(vadd(g, f, -0.8), q, i ? 1.9 : -1.9), a = vadd(s->sh[i], u, -1), el = s->el[i], w = vadd(s->wr[i], f, -4);
    line(g, vadd(g, f, 2.2), 4.2 + 2 * OL, C_OUT); line(th, vadd(th, f, 2), 1.7 + 2 * OL * 0.7, C_OUT); line(g, vadd(g, f, 2.2), 4.2, C_SKIN); line(th, vadd(th, f, 2), 1.7, C_SKIN);
    taper(a, el, 6.4, 5.4, c, OL); taper(el, w, 5.4, 5.2, c, OL); taper(a, el, 6.4, 5.4, c, 0); V o = vadd(el, q, -1.4); strand(vadd(a, q, 0).x + 1.4, a.y + 3, o.x + 1, o.y, w.x + 1.4, w.y, 1.1, i ? 0xc9c3d2 : 0xaca5b8);
    taper(vadd(s->wr[i], f, -5.4), vadd(s->wr[i], f, 3.6), 6.8, 5, g0, OL * 0.9); V p1 = vadd(vadd(s->wr[i], f, 0.8), q, 2.8), p2 = vadd(vadd(s->wr[i], f, 0.8), q, -2.8); line(p1, p2, 1.3, C_STRAP);      /* long black gloves without fingers */
}
static void draw_leg(const Pose *P, const Skel *s, int i)
{
    if (ONLY >= 0 && ONLY != P_LEGF + i) return;
    V a = s->hipj[i], k = s->knee[i], n = s->ank[i], t = { k.x - a.x, k.y - a.y }, d = { n.x - k.x, n.y - k.y }; double lt = hypot(t.x, t.y), ld = hypot(d.x, d.y); t.x /= lt; t.y /= lt; d.x /= ld; d.y /= ld; V q = { d.y, -d.x };
    double f = P->foot[i], cf = cos(f), sf = sin(f); V heel = { n.x + 1.6 * cf + 1.2 * sf, n.y + 1.2 + 1.6 * sf }, toe = { n.x - 5.4 * cf, n.y + 1.6 - 5.4 * sf }, dn = { -sf, cf }; uint32_t c = i ? 0x6b474f : 0x583a42, bt = i ? C_LEG : C_LEG2;
    taper(k, vadd(n, d, -1), 6.8, 5.4, bt, OL); taper(heel, toe, 6, 4.4, bt, OL); line(vadd(vadd(heel, dn, 2.6), (V){ cf, sf }, 1), vadd(vadd(toe, dn, 1.8), (V){ -cf, -sf }, 1), 1.5, C_CLOAK);
    taper(vadd(a, t, ONLY >= 0 ? 4 : 1), vadd(k, t, -1), 7.6, 6.6, c, OL); taper(k, vadd(n, d, 0), 6.8, 5.4, bt, 0); V b1 = vadd(k, t, -3.4); taper(b1, k, 6.8, 6.8, bt, 0);
    strand(k.x + q.x * -1.8, k.y + q.y * -1.8, (k.x + n.x) / 2 - q.x * 1.8, (k.y + n.y) / 2 - q.y * 1.8, n.x - q.x * 1.3, n.y - q.y * 1.3 - 2, 0.8, 0x5c4650);
    V m = vadd(k, t, -4.6), tq = { t.y, -t.x }; line(vadd(m, tq, 3.4), vadd(m, tq, -3.4), 2.8 + 1.4, C_OUT); line(vadd(m, tq, 3.4), vadd(m, tq, -3.4), 2.8, C_STRAP); oval(m.x, m.y, 1.3, 1.1, C_METAL, 0); oval(m.x, m.y, 0.6, 0.5, C_STRAP, 0);
    V z = vadd(n, d, -3.4); line(vadd(z, q, 2.6), vadd(z, q, -2.6), 1, 0x54404a); z = vadd(n, d, -5.4); line(vadd(z, q, 2.6), vadd(z, q, -2.6), 0.8, 0x54404a);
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
    p->leg_ik[0] = p->leg_ik[1] = 1; p->ank[0] = (V){ 54.4, ANK_Y }; p->ank[1] = (V){ 66.4, ANK_Y };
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
        fprintf(o, "/* generated by tools/ruby_render.m: Ruby's frames, ragdoll parts and joint tables (run-length words, like frames_z.c) */\n#pragma once\n");
        fprintf(o, "static const uint32_t RUBY_W[%d] = {", NW);
        for (int i = 0; i < NW; i++) fprintf(o, "%s0x%x,", i % 14 ? "" : "\n", W_[i]);
        fprintf(o, "\n};\nstatic const FrameSet RUBY_FS = {\n  .words = %d,\n  .off = {", NW);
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
