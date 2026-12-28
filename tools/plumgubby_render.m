/* plumgubby_render: draws Plum Gubby from the picture: a big plum-purple furry thing on four short legs, tall blunt ears, small bat wings,
   a stub of a tail, two shiny black eyes and a wide worried mouth. He has his own four-legged skeleton.
   Same skeleton, poses and output as the other tools/_render.m files; writes src/plumgubby_data.h.
     clang -fobjc-arc -framework Cocoa tools/plumgubby_render.m -o /tmp/plumgubby_render && /tmp/plumgubby_render src/plumgubby_data.h [sheet.png] */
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
#define C_OUT   0x1f0a38
#define C_SKIN  0x8238ea
#define C_SKIN2 0x6423c2
#define C_FUR   0x8238ea
#define C_FUR2  0x6423c2
#define C_FUR3  0xa766fb
#define C_WING  0x5a1fb0
#define C_WING2 0x43148a
#define C_SHOE  0x8238ea
#define C_SHOE2 0x6423c2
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
static const double TORSO = 35, UARM = 16, FARM = 11.6, THIGH = 13, SHIN = 13, HK = 1;

static void ik(V hip, V t, V *knee)
{
    double dx = t.x - hip.x, dy = t.y - hip.y, d = hypot(dx, dy), mx = THIGH + SHIN - 0.3;
    if (d > mx) { dx *= mx / d; dy *= mx / d; d = mx; }
    double a = (THIGH * THIGH - SHIN * SHIN + d * d) / (2 * d), h = sqrt(fmax(0, THIGH * THIGH - a * a));
    V m = { hip.x + dx / d * a, hip.y + dy / d * a }, k1 = { m.x - dy / d * h, m.y + dx / d * h }, k2 = { m.x + dy / d * h, m.y - dx / d * h };
    *knee = k1.x < k2.x ? k1 : k2;                                   /* knee points to the front (left) */
}
static void skel(const Pose *p, Skel *s)                                    /* four legs: the "arms" are the front pair */
{
    double c = cos(p->lean), sn = sin(p->lean);
    s->axis = (V){ -sn, -c }; s->perp = (V){ c, -sn };
#define BODY(X, Y) (V){ p->hip.x + c * (X) + sn * (Y), p->hip.y - sn * (X) + c * (Y) }
    s->neck = BODY(-23, -29); s->sh[0] = BODY(-30, -4); s->sh[1] = BODY(-14, -1); s->hipj[0] = BODY(-2, 6); s->hipj[1] = BODY(10, 5);
    for (int i = 0; i < 2; i++) {
        if (p->leg_ik[i]) { ik(s->hipj[i], p->ank[i], &s->knee[i]); s->ank[i] = p->ank[i]; }
        else { s->knee[i] = vadd(s->hipj[i], dirv(p->th[i]), THIGH); s->ank[i] = vadd(s->knee[i], dirv(p->sh[i]), SHIN); }
        s->el[i] = vadd(s->sh[i], dirv(p->arm[i][0]), UARM); s->wr[i] = vadd(s->el[i], dirv(p->arm[i][1]), FARM); s->glove[i] = vadd(s->wr[i], dirv(p->arm[i][1]), 4.5);
    }
    s->hang = p->lean * 0.6 + p->htilt;
    s->hc = (V){ s->neck.x - sin(s->hang) * 12 - 1, s->neck.y - cos(s->hang) * 12 + p->hdy };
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
static double FLAP;                      /* wing angle of this picture */
static void tuft(double x, double y, double dx, double dy, uint32_t c) { strand(x, y, x + dx * 0.5 + dy * 0.2, y + dy * 0.5 - dx * 0.2, x + dx, y + dy, 1.0, c); }
static void wing(V at_, double d, double ang, double k, uint32_t c, uint32_t c2)      /* bat wing opening to the side d */
{
    CGContextSaveGState(C); CGContextTranslateCTM(C, at_.x, at_.y); CGContextScaleCTM(C, d * k, k); CGContextRotateCTM(C, -ang);
    CGContextBeginPath(C); CGContextMoveToPoint(C, -2, 3); CGContextAddQuadCurveToPoint(C, 5, -4, 6, -17); CGContextAddQuadCurveToPoint(C, 22, -14, 27, 14);
    CGContextAddQuadCurveToPoint(C, 21, 6.4, 15.6, 11.4); CGContextAddQuadCurveToPoint(C, 12, 4.6, 6.4, 7.6); CGContextAddQuadCurveToPoint(C, 3, 4.4, -2, 3); CGContextClosePath(C);
    CGContextSetLineJoin(C, kCGLineJoinRound); CGContextSetLineWidth(C, 2.3); strokec(C_OUT); fillc(c); CGContextDrawPath(C, kCGPathFillStroke);
    strand(6.4, -14, 13.4, -4, 15.2, 9, 1.1, c2); strand(6, -14, 8, -4, 6.6, 6, 1.1, c2);
    strand(-1, 2, 5.4, -4, 6.2, -16, 2.6, C_FUR); strand(6.2, -16, 20.4, -13, 26, 10, 2.4, C_FUR);
    CGContextRestoreGState(C);
}
static V body_at(const Pose *P, double x, double y) { double c = cos(P->lean), sn = sin(P->lean); return (V){ P->hip.x + c * x + sn * y, P->hip.y - sn * x + c * y }; }
static void draw_back(const Pose *P, const Skel *s)
{
    if (ONLY >= 0 && ONLY != P_TORSO) return;
    wing(body_at(P, -27, -21), -1, FLAP, 0.92, C_WING2, 0x2f0c66);
    V t = body_at(P, 12, -13); oval(t.x, t.y, 6.6, 6.2, C_FUR2, 1.05); tuft(t.x - 2, t.y - 3, 4, -1.6, C_FUR3); tuft(t.x + 1, t.y, 3.4, 1.4, C_FUR);
}
static void draw_head(const Pose *P, const Skel *s)
{
    if (ONLY >= 0 && ONLY != P_HEAD) return;
    at(s->hc, s->hang);
    int e = P->expr;
    static const double ef[][2] = { { -17, -10 }, { -14.6, -20 }, { -7.6, -34 }, { -3.6, -36 }, { 0.8, -34.6 }, { 1.6, -24 }, { 1, -13 }, { -8, -8 } }, en[][2] = { { 1.4, -13 }, { 5.6, -21 }, { 12.4, -34 }, { 17, -36 }, { 21.4, -33.4 }, { 21.6, -21 }, { 16.4, -17.4 }, { 14, -8 }, { 6, -7 } };
    blob(ef, 8, C_FUR2, 1.05); blob(en, 9, C_FUR, 1.05);
    strand(-10.6, -17, -9, -24, -5.8, -30, 2.2, C_WING); strand(7, -18, 10, -25, 14, -30.4, 2.2, C_FUR3);
    static const double hd[][2] = { { -18.4, -8 }, { -11, -15.8 }, { 0, -17.4 }, { 11, -15 }, { 18.6, -6 }, { 21.4, 6 }, { 17, 17 }, { 3, 21.4 }, { -11, 20 }, { -19.6, 12 }, { -20.6, 1 } };
    blob(hd, 11, C_FUR, 1.05);
    /* light on the brow, shade on the cheek, fur ticks */
    tuft(-6, -12.6, 5, -1, C_FUR3); tuft(1, -13, 5, 0.6, C_FUR3); tuft(-11, -9.6, 4, -1.8, C_FUR3); tuft(9, -9, 3.6, 2.4, C_FUR3);
    tuft(14.4, 4, 1.4, 5, C_FUR2); tuft(11, 11, -2.4, 4, C_FUR2); tuft(16, -2, 1, 4, C_FUR2);
    /* muzzle */
    static const double mz[][2] = { { -14.4, 3.4 }, { -9, 0.6 }, { -4.6, 2 }, { 0.6, 1.6 }, { 5, 4.6 }, { 5.6, 9 }, { -1, 11.6 }, { -10, 11.4 }, { -15.4, 8.4 } };
    blob(mz, 9, 0x8f49f2, 0);
    /* shiny black eyes, close together */
    for (int k = 0; k < 2; k++) {
        double x = k ? 1.6 : -9.6, y = -3.2;
        if (e == 4 || e == 6 || e == 5) { int up = e == 5; strand(x - 2.4, y + (up ? 1 : -0.6), x, y + (up ? -1.8 : 1.6), x + 2.4, y + (up ? 1 : -0.6), 1.4, C_OUT); continue; }
        double r = e == 1 ? 1.25 : 1;
        CGContextSaveGState(C); CGContextTranslateCTM(C, x, y); CGContextRotateCTM(C, k ? -0.35 : 0.35); oval(0, 0, 2.5 * r, 3 * r, 0x0c0610, 0.4); CGContextRestoreGState(C);
        oval(x - 0.5, y - 1.2, 0.95, 0.95, 0xffffff, 0); oval(x + 0.9, y + 1.1, 0.45, 0.45, 0xb9a6d8, 0);
    }
    oval(-4.6, 2.8, 1.3, 0.8, C_OUT, 0); strand(-4.6, 3.4, -4.7, 4.6, -4.6, 6, 0.9, C_OUT);
    if (e == 1) { static const double mo[][2] = { { -11, 9 }, { -5, 6.2 }, { 2, 8.4 }, { 1, 14 }, { -5, 16 }, { -10.4, 14 } }; blob(mo, 6, 0x3a0a2a, 0.9); static const double tg[][2] = { { -8, 14 }, { -4, 12 }, { -0.6, 14 }, { -4.6, 15.4 } }; blob(tg, 4, 0xe0607c, 0); }
    else if (e == 5) { strand(-13, 7, -9, 12, -4.6, 8, 1.5, C_OUT); strand(-4.6, 8, 1, 12.4, 8.4, 5.4, 1.5, C_OUT); }
    else { strand(-13.4, 10.6, -10, 6, -4.8, 6.8, 1.5, C_OUT); strand(-4.8, 6.8, -1, 11.6, 9.4, 7.4, 1.5, C_OUT); strand(9.4, 7.4, 11.4, 6.2, 11.6, 4, 1.1, C_FUR2); strand(-11, 13.4, -6, 14.6, -1, 13.4, 1.0, C_FUR2); }
    CGContextRestoreGState(C);
}
static void draw_torso(const Pose *P, const Skel *s)
{
    if (ONLY >= 0 && ONLY != P_TORSO) return;
    at(P->hip, P->lean);
    static const double b[][2] = { { -40, -26 }, { -34, -40 }, { -16, -42 }, { -2, -31 }, { 11, -19 }, { 21, -6 }, { 20.4, 9 }, { 9, 16.4 }, { -8, 15.6 }, { -23, 14.4 }, { -37, 5 }, { -42, -10 } };
    blob(b, 12, C_FUR, 1.15);
    static const double sd[][2] = { { 18, 0 }, { 17, 9 }, { 7, 13.8 }, { -8, 13 }, { -22, 10.6 }, { -31, 3 }, { -20, 6 }, { -4, 7.4 }, { 9, 6 } }; blob(sd, 9, C_FUR2, 0);
    tuft(-28, -12, -1, 6, C_FUR3); tuft(-22, -8, 0, 6, C_FUR3); tuft(-31, -5, 1.4, 5, C_FUR3); tuft(-16, -12, 1, 6, C_FUR3);
    tuft(-4, -20, 5, 2.4, C_FUR3); tuft(3, -14, 4.4, 3, C_FUR3); tuft(9, -4, 2, 5, C_FUR2); tuft(2, -2, 2, 5, C_FUR2); tuft(-7, -5, 1.4, 5, C_FUR2); tuft(12, 3, 1, 4.4, C_WING);
    CGContextRestoreGState(C);
    wing(body_at(P, 2, -21), 1, FLAP, 1.05, C_WING, C_WING2);
}
static void paw(V a, V k, V n, double w, uint32_t c, uint32_t c2, double foot)
{
    capsule(a, k, w, c); capsule(k, n, w - 1.6, c); line(a, k, w, c); line(k, vadd(k, (V){ n.x - k.x, n.y - k.y }, 0.8), w - 1.6, c);
    double cf = cos(foot), sf = sin(foot); V f = { n.x - 2 * cf, n.y + 1.4 - 2 * sf };
    CGContextSaveGState(C); CGContextTranslateCTM(C, f.x, f.y); CGContextRotateCTM(C, foot);
    oval(0, 0, 6.8, 3.5, c, 1.1); oval(1, -1.6, 5, 3, c, 0); strand(-3.6, 0, -3.8, 1.6, -3.4, 2.8, 0.9, c2); strand(-0.4, 0.2, -0.6, 1.8, -0.2, 3, 0.9, c2);
    CGContextRestoreGState(C);
}
static void draw_arm(const Pose *P, const Skel *s, int i)                 /* a front leg */
{
    if (ONLY >= 0 && ONLY != P_ARMF + i) return;
    double a = P->arm[i][1]; paw(s->sh[i], s->el[i], s->glove[i], i ? 11.6 : 11, i ? C_FUR : C_FUR2, i ? C_FUR2 : C_WING2, -a);
    if (i) { V q = s->sh[i]; line(vadd(q, (V){ -2.6, 2 }, 1), vadd(s->el[i], (V){ -2.6, 0 }, 1), 1.2, C_FUR3); if (ONLY < 0) oval(q.x + 0.6, q.y - 2.6, 6.2, 5, C_FUR, 0); }
}
static void draw_leg(const Pose *P, const Skel *s, int i)                 /* a back leg */
{
    if (ONLY >= 0 && ONLY != P_LEGF + i) return;
    paw(s->hipj[i], s->knee[i], s->ank[i], i ? 11.4 : 10.4, i ? C_FUR : C_FUR2, i ? C_FUR2 : C_WING2, P->foot[i]);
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
static void frame_pose0(int f, Pose *p)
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

static void frame_pose(int f, Pose *p)                                      /* the usual poses, on four legs */
{
    frame_pose0(f, p); FLAP = 0;
    int walk = f >= F_WALK0 && f <= F_WALK5, sit = f == F_SIT || f == F_SIT_BLINK || f == F_SLEEP;
    for (int i = 0; i < 2; i++) p->arm[i][0] = p->arm[i][1] = 0;
    p->hip.x = 72; p->hip.y += 11; p->lean *= 0.5; p->ank[0].x += 18; p->ank[1].x += 15;
    if (walk) { double sw = sin(2 * M_PI * (f - F_WALK0) / 6.0); for (int i = 0; i < 2; i++) { double q = i ? sw : -sw; p->arm[i][0] = D2R(20 * q); p->arm[i][1] = D2R(20 * q - (q < 0 ? 0 : 12)); } FLAP = 0.18 * sw; }
    if (sit) { p->hip = (V){ 78, 122 }; p->lean = D2R(-32); p->htilt = f == F_SLEEP ? D2R(30) : D2R(16); for (int i = 0; i < 2; i++) { p->arm[i][0] = D2R(i ? 44 : 14); p->arm[i][1] = D2R(i ? 26 : 6); p->th[i] = D2R(68); p->sh[i] = D2R(84); p->foot[i] = D2R(30); } }
    if (f == F_FALL0 || f == F_FALL1 || f == F_POP) { p->hip.y = 112; p->lean = D2R(-6); p->arm[0][0] = D2R(62); p->arm[0][1] = D2R(50); p->arm[1][0] = D2R(-34); p->arm[1][1] = D2R(-20); p->th[0] = D2R(24); p->th[1] = D2R(-34); p->sh[0] = D2R(30); p->sh[1] = D2R(-24); FLAP = f == F_FALL1 ? -0.35 : 0.5; }
    if (f == F_LAND) { p->hip.y = 117; p->lean = D2R(3); p->arm[0][0] = D2R(40); p->arm[0][1] = D2R(14); p->arm[1][0] = D2R(-30); p->arm[1][1] = D2R(6); FLAP = 0.4; }
    if (f >= F_DANGLE0 && f <= F_DANGLE4) { p->hip = (V){ 68, 95 }; p->lean = D2R(-24); p->arm[0][0] = D2R(16); p->arm[0][1] = D2R(6); p->arm[1][0] = D2R(8); p->arm[1][1] = D2R(-2); FLAP = 0.12 * (f - F_DANGLE2); }
    if (f == F_WAVE0 || f == F_WAVE1) { p->arm[1][0] = D2R(84); p->arm[1][1] = D2R(f == F_WAVE0 ? 140 : 104); FLAP = f == F_WAVE0 ? 0.3 : 0; }
    if (f == F_SURPRISED) { p->lean = D2R(-10); p->arm[0][0] = D2R(30); p->arm[0][1] = D2R(10); FLAP = 0.6; }
    if (f == F_PET0 || f == F_PET1) FLAP = f == F_PET1 ? 0.25 : 0;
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
        fprintf(o, "/* generated by tools/plumgubby_render.m: Plumgubby's frames, ragdoll parts and joint tables (run-length words, like frames_z.c) */\n#pragma once\n");
        fprintf(o, "static const uint32_t PLUMGUBBY_W[%d] = {", NW);
        for (int i = 0; i < NW; i++) fprintf(o, "%s0x%x,", i % 14 ? "" : "\n", W_[i]);
        fprintf(o, "\n};\nstatic const FrameSet PLUMGUBBY_FS = {\n  .words = %d,\n  .off = {", NW);
        for (int fi = 0; fi < 2; fi++) { fprintf(o, "{"); for (int f = 0; f < FCOUNT; f++) fprintf(o, "%d,", off[fi][f]); fprintf(o, "},"); }
        fprintf(o, "},\n  .head = {");
        for (int fi = 0; fi < 2; fi++) { fprintf(o, "{"); for (int f = 0; f < FCOUNT; f++) fprintf(o, "{%d,%d},", head[fi][f][0], head[fi][f][1]); fprintf(o, "},"); }
        fprintf(o, "},\n  .grab_y10 = 310, .head_r10 = 150, .head_top10 = 190, .half_w = 30,\n  .joint = {");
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
