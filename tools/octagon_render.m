/* octagon_render: draws Elite Octagon from the picture: a purple eight-sided fortress seen from above, with a ring of cannons round the
   middle and a turret on each corner. No arms, no legs; it hovers over a small shadow.
   Same skeleton, poses and output as the other tools/_render.m files; writes src/octagon_data.h.
     clang -fobjc-arc -framework Cocoa tools/octagon_render.m -o /tmp/octagon_render && /tmp/octagon_render src/octagon_data.h [sheet.png] */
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
#define C_OUT   0x2c2833
#define C_SKIN  0xa179ff
#define C_SKIN2 0x7d5bc6
#define C_GREY  0xa4a5ad
#define C_GREY2 0x84858e
#define C_GREY3 0x55565f
#define C_TEAL  0x2a86a8
#define C_SHOE  0xa4a5ad
#define C_SHOE2 0xa4a5ad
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
static void draw_back(const Pose *P, const Skel *s) { (void)P; (void)s; }
static void draw_head(const Pose *P, const Skel *s) { (void)P; (void)s; }
/* everything below is in pixels of the 588 px picture; draw_all scales it */
static void barrel(double x, double y, double deg, double r0, double r1, double w0, double w1, uint32_t c)
{
    double a = deg * M_PI / 180, ca = cos(a), sa = sin(a);
    V q[] = { { x + ca * r0 - sa * w0, y + sa * r0 + ca * w0 }, { x + ca * r1 - sa * w1, y + sa * r1 + ca * w1 }, { x + ca * r1 + sa * w1, y + sa * r1 - ca * w1 }, { x + ca * r0 + sa * w0, y + sa * r0 - ca * w0 } }; poly(q, 4, c, 4.5);
}
static void turret(double x, double y, double r, double deg)            /* a purple cap with a pair of grey twin cannons on either side */
{
    for (int k = 0; k < 2; k++) {
        double a = (deg + k * 180) * M_PI / 180, bx = x + cos(a) * r * 1.0, by = y + sin(a) * r * 1.0, d = deg + k * 180;
        for (int m = -1; m <= 1; m += 2) { double q = a + m * 0.9; barrel(bx + cos(q) * r * 0.45, by + sin(q) * r * 0.45, d + m * 14, r * 0.4, r * 1.75, r * 0.27, r * 0.25, C_GREY2); }
        oval(bx, by, r * 0.92, r * 0.92, C_GREY2, 5); oval(bx + cos(a + 1.4) * r * 0.5, by + sin(a + 1.4) * r * 0.5, r * 0.72, r * 0.72, C_GREY, 5);
    }
    oval(x, y, r + 5, r + 5, C_TEAL, 3); oval(x, y, r, r, C_SKIN, 0); oval(x - r * 0.3, y - r * 0.35, r * 0.4, r * 0.28, 0xb999ff, 0);
}
static void draw_torso(const Pose *P, const Skel *s)
{
    (void)s; int e = P->expr;
    static const V o1[] = { { 173, 0 }, { 415, 0 }, { 588, 173 }, { 588, 415 }, { 415, 588 }, { 173, 588 }, { 0, 415 }, { 0, 173 } }, o2[] = { { 183, 24 }, { 405, 24 }, { 564, 183 }, { 564, 405 }, { 405, 564 }, { 183, 564 }, { 24, 405 }, { 24, 183 } };
    poly(o1, 8, C_GREY2, 8); poly(o2, 8, C_SKIN, 3);
    CGContextSaveGState(C); path_poly(o2, 8); CGContextClip(C);
    line((V){ 0, 294 }, (V){ 588, 294 }, 26, C_SKIN2);
    static const double ln[][4] = { { 88, 60, 88, 380 }, { 24, 243, 200, 243 }, { 24, 377, 210, 377 }, { 204, 377, 204, 564 }, { 204, 470, 392, 470 }, { 392, 420, 392, 564 }, { 392, 377, 564, 377 }, { 514, 300, 514, 377 }, { 400, 183, 564, 183 }, { 514, 183, 514, 290 } };
    for (int k = 0; k < 10; k++) line((V){ ln[k][0], ln[k][1] }, (V){ ln[k][2], ln[k][3] }, 6, C_SKIN2);
    oval(294, 120, 86, 86, C_GREY3, 4); for (int k = 0; k < 8; k++) line((V){ 294, 120 }, (V){ 294 + 82 * cos(k * M_PI / 4 + 0.39), 120 + 82 * sin(k * M_PI / 4 + 0.39) }, 6, C_GREY2);
    CGContextSetLineWidth(C, 5); strokec(C_GREY2); CGContextStrokeEllipseInRect(C, CGRectMake(244, 70, 100, 100));
    CGContextRestoreGState(C);
    block((V){ 99, 218 }, (V){ 99, 246 }, 56, 4, C_GREY3, 4); block((V){ 396, 374 }, (V){ 396, 402 }, 56, 4, C_GREY3, 4); block((V){ 204, 466 }, (V){ 204, 476 }, 34, 3, C_GREY3, 4);
    /* the spiky one at the top left */
    { static const V sp[] = { { 78, 60 }, { 118, 62 }, { 160, 14 }, { 214, -4 }, { 262, 8 }, { 254, 66 }, { 210, 70 }, { 206, 104 }, { 166, 146 }, { 134, 188 }, { 92, 196 }, { 84, 150 }, { 34, 150 }, { 34, 92 }, { 84, 92 } };
      poly(sp, 15, C_SKIN, 5); barrel(60, 118, 190, 20, 52, 20, 20, C_GREY); barrel(232, 40, 10, 20, 46, 20, 20, C_GREY); barrel(112, 176, 80, 14, 40, 16, 16, C_GREY); oval(60, 118, 17, 17, C_GREY, 4); oval(230, 40, 17, 17, C_GREY, 4);
      static const double dt[][2] = { { 102, 74 }, { 136, 100 }, { 168, 60 }, { 188, 90 }, { 150, 154 }, { 112, 136 } }; for (int k = 0; k < 6; k++) oval(dt[k][0], dt[k][1], 9, 9, C_GREY, 3); }
    turret(446, 142, 45, 45); turret(142, 463, 39, 45); turret(475, 472, 35, -45);
    /* the ring of cannons and the big gun */
    for (int k = 0; k < 12; k++) { double d = k * 30 + (k % 3 ? 0 : 0); barrel(298, 286, d, 92, k % 3 ? 146 : 136, k % 3 ? 24 : 13, k % 3 ? 9 : 20, k & 1 ? C_GREY : C_GREY2); }
    oval(298, 286, 106, 106, C_SKIN, 5); oval(268, 238, 34, 22, 0xb999ff, 0);
    for (int k = 0; k < 4; k++) { double x = k & 1 ? 362 : 234, y = k & 2 ? 330 : 242; for (int z = 0; z < 4; z++) { double a = z * M_PI / 4; line((V){ x - 19 * cos(a), y - 19 * sin(a) }, (V){ x + 19 * cos(a), y + 19 * sin(a) }, 9, C_GREY3); } oval(x, y, 12, 12, C_GREY, 2); }
    oval(228, 286, 27, 27, C_GREY, 4); oval(368, 286, 27, 27, C_GREY, 4); block((V){ 298, 196 }, (V){ 298, 214 }, 20, 8, C_GREY, 4);
    barrel(298, 286, 90, 20, 96, 32, 11, C_GREY2); oval(298, 286, 34, 34, C_GREY, 5);
    /* the lamp on the big gun is as close as it gets to a face */
    uint32_t lamp = e == 1 || e == 3 ? 0xff5a5a : e == 2 ? 0xffb13c : e == 5 ? 0xff8ad8 : e == 4 || e == 6 ? C_GREY3 : 0x7df0ff;
    oval(298, 286, e == 1 ? 20 : 15, e == 4 || e == 6 ? 4 : e == 1 ? 20 : 15, lamp, 3); if (e != 4 && e != 6) oval(292, 280, 5, 5, 0xffffff, 0);
}
static void draw_arm(const Pose *P, const Skel *s, int i) { (void)P; (void)s; (void)i; }
static void draw_leg(const Pose *P, const Skel *s, int i) { (void)P; (void)s; (void)i; }
static void draw_all(const Pose *P)
{
    if (ONLY > 0) return;                                               /* one piece: it is all in the body's layer */
    Skel s; skel(P, &s);
    CGContextSaveGState(C); CGContextTranslateCTM(C, P->hip.x, P->hip.y); CGContextScaleCTM(C, 41.0 / 294 * (1 + P->hdy), 41.0 / 294 * (1 - P->hdy)); CGContextTranslateCTM(C, -294, -294); CGContextSetLineJoin(C, kCGLineJoinRound);
    draw_torso(P, &s); CGContextRestoreGState(C);
    if (P->heart) { double x = P->hip.x + 40, y = P->hip.y - 38 - 3 * P->heart; static const V h[] = { { -5.6, 0.6 }, { 5.6, 0.6 }, { 0, 7 } }; V q[3]; for (int k = 0; k < 3; k++) q[k] = (V){ h[k].x + x, h[k].y + y }; oval(x - 2.7, y - 1, 3.2, 3.2, 0xff6ad0, 0); oval(x + 2.7, y - 1, 3.2, 3.2, 0xff6ad0, 0); poly(q, 3, 0xff6ad0, 0); }
}
static void joints(const Pose *P, double J[J_COUNT][2]) { for (int i = 0; i < J_COUNT; i++) { J[i][0] = P->hip.x; J[i][1] = P->hip.y; } }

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
    base_stand(p); p->hip = (V){ 60, 90 }; p->lean = 0; p->pivy = 90; p->hdy = 0;
    if (f == F_IDLE2) p->hip.y += 1.6;
    if (f >= F_WALK0 && f <= F_WALK5) { double q = 2 * M_PI * (f - F_WALK0) / 6.0; p->hip.y += 2.2 * sin(q); p->rot = D2R(-5 + 2.5 * cos(q)); }
    if (f == F_SIT || f == F_SIT_BLINK || f == F_SLEEP) { p->hip.y = 97; if (f == F_SLEEP) { p->expr = 4; p->hip.y = 99; p->rot = D2R(-7); } }
    if (f == F_FALL0 || f == F_FALL1) { p->expr = 1; p->rot = D2R(f == F_FALL1 ? 9 : -9); }
    if (f == F_POP) p->expr = 1;
    if (f == F_LAND) { p->expr = 2; p->hip.y = 99; p->hdy = 0.07; }
    if (f >= F_DANGLE0 && f <= F_DANGLE4) { p->expr = 3; p->rot = D2R(15 - 7.5 * (f - F_DANGLE0)); }
    if (f == F_WAVE0 || f == F_WAVE1) p->rot = D2R(f == F_WAVE0 ? 14 : -14);
    if (f == F_SURPRISED) { p->expr = 1; p->hip.y -= 3; }
    if (f == F_PET0 || f == F_PET1) { p->expr = 5; p->heart = 1 + (f == F_PET1); p->hip.y += f == F_PET1; }
    if (f == F_STAND_BLINK || f == F_SIT_BLINK) p->expr = 6;
    p->pivy = p->hip.y;
}
/* its shadow on the floor. The app stands a picture on its lowest drawn row, so this is what keeps the fortress up in the air */
static void floor_shadow(int f, uint32_t *im)
{
    if (f == F_FALL0 || f == F_FALL1 || f == F_POP || (f >= F_DANGLE0 && f <= F_DANGLE4)) return;
    for (int y = 0; y < PH_; y++) for (int x = 0; x < PW_; x++) { double u = (x - 60 * SS) / (25.0 * SS), v = (y - 145.5 * SS) / (2.6 * SS), d = u * u + v * v; if (d < 1 && !(im[y * PW_ + x] >> 24)) im[y * PW_ + x] = (uint32_t)(d < 0.75 ? 150 : 150 * (1 - d) / 0.25 + 0.5) << 24; }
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
                Pose P; frame_pose(f, &P); 
                uint32_t *im = render(&P, -1, fi); halo(im); floor_shadow(f, im); off[fi][f] = store(im);
                if (sheet) for (int y = 0; y < PH_; y++) for (int x = 0; x < PW_; x++) { uint32_t v = im[y * PW_ + x]; if (v >> 24) sheet[(size_t)(((fi * 2 + f / cols) * PH_ + y) * PW_ * cols) + (f % cols) * PW_ + x] = v; }
                free(im);
                double J[J_COUNT][2]; joints(&P, J);
                for (int k = 0; k < J_COUNT; k++) { double x = fi ? GW - J[k][0] : J[k][0]; jt[fi][f][k][0] = S10(x); jt[fi][f][k][1] = S10(J[k][1]); }
                head[fi][f][0] = jt[fi][f][J_H][0]; head[fi][f][1] = jt[fi][f][J_H][1];
            }
        /* ragdoll parts for the falling, sitting and standing layouts */
        static const int rowpose[3] = { F_FALL0, F_SIT, F_STAND };
        for (int row = 0; row < 3; row++) for (int fi = 0; fi < 2; fi++) {
            Pose P; frame_pose(rowpose[row], &P);  Skel s; skel(&P, &s);
            for (int l = 0; l < P_COUNT; l++) { uint32_t *im = render(&P, l, fi); loff[row * 2 + fi][l] = store(im); free(im); }
            V pts[5] = { P.hip, P.hip, P.hip, P.hip, P.hip };
            for (int j = 0; j < 5; j++) { double x = fi ? GW - pts[j].x : pts[j].x; lj[row * 2 + fi][j][0] = S10(x); lj[row * 2 + fi][j][1] = S10(pts[j].y); }
        }
        FILE *o = fopen(argv[1], "w");
        fprintf(o, "/* generated by tools/octagon_render.m: Octagon's frames, ragdoll parts and joint tables (run-length words, like frames_z.c) */\n#pragma once\n");
        fprintf(o, "static const uint32_t OCTAGON_W[%d] = {", NW);
        for (int i = 0; i < NW; i++) fprintf(o, "%s0x%x,", i % 14 ? "" : "\n", W_[i]);
        fprintf(o, "\n};\nstatic const FrameSet OCTAGON_FS = {\n  .words = %d,\n  .off = {", NW);
        for (int fi = 0; fi < 2; fi++) { fprintf(o, "{"); for (int f = 0; f < FCOUNT; f++) fprintf(o, "%d,", off[fi][f]); fprintf(o, "},"); }
        fprintf(o, "},\n  .head = {");
        for (int fi = 0; fi < 2; fi++) { fprintf(o, "{"); for (int f = 0; f < FCOUNT; f++) fprintf(o, "{%d,%d},", head[fi][f][0], head[fi][f][1]); fprintf(o, "},"); }
        fprintf(o, "},\n  .grab_y10 = 900, .head_r10 = 400, .head_top10 = 430, .half_w = 30,\n  .joint = {");
        for (int fi = 0; fi < 2; fi++) { fprintf(o, "{"); for (int f = 0; f < FCOUNT; f++) { fprintf(o, "{"); for (int k = 0; k < J_COUNT; k++) fprintf(o, "{%d,%d},", jt[fi][f][k][0], jt[fi][f][k][1]); fprintf(o, "},"); } fprintf(o, "},"); }
        fprintf(o, "},\n  .loff = {");
        for (int r = 0; r < 6; r++) { fprintf(o, "{"); for (int l = 0; l < P_COUNT; l++) fprintf(o, "%d,", loff[r][l]); fprintf(o, "},"); }
        fprintf(o, "},\n  .ljoint = {");
        for (int r = 0; r < 6; r++) { fprintf(o, "{"); for (int j = 0; j < 5; j++) fprintf(o, "{%d,%d},", lj[r][j][0], lj[r][j][1]); fprintf(o, "},"); }
        fprintf(o, "},\n  .rigid = 1, .acc_r10 = 240, .acc_top10 = 410, .acc_eye10 = 10,\n};\n");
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
