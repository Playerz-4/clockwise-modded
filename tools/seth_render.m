/* seth_render: draws Seth (the repo owner's own character: long purple hair with a tuft, big round glasses, a magenta
   coat with a diamond tie, lilac trousers and big white shoes), facing the viewer. Same skeleton, poses and output as the
   other tools/_render.m files; writes src/seth_data.h.
     clang -fobjc-arc -framework Cocoa tools/seth_render.m -o /tmp/seth_render && /tmp/seth_render src/seth_data.h [sheet.png] */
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
#define C_OUT   0x0a070c
#define C_SKIN  0xce92cd
#define C_HAIR  0xa148a5
#define C_COAT  0xbb47ae
#define C_LILAC 0x9b7fd4
#define C_WHITE 0xffffff
static const double OL = 1.0;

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
static const double TORSO = 31, UARM = 12, FARM = 10.5, THIGH = 15.4, SHIN = 15.4, HK = 1.0;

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
    s->sh[0] = vadd(base, s->perp, -14); s->sh[1] = vadd(base, s->perp, 15.5);
    for (int i = 0; i < 2; i++) {
        s->el[i] = vadd(s->sh[i], dirv(p->arm[i][0]), UARM);
        s->wr[i] = vadd(s->el[i], dirv(p->arm[i][1]), FARM);
        s->glove[i] = vadd(s->wr[i], dirv(p->arm[i][1]), 4.5);
    }
    s->hipj[0] = vadd(p->hip, s->perp, -8.6); s->hipj[1] = vadd(p->hip, s->perp, 8.6);
    for (int i = 0; i < 2; i++) {
        if (p->leg_ik[i]) { ik(s->hipj[i], p->ank[i], &s->knee[i]); s->ank[i] = p->ank[i]; }
        else { s->knee[i] = vadd(s->hipj[i], dirv(p->th[i]), THIGH); s->ank[i] = vadd(s->knee[i], dirv(p->sh[i]), SHIN); }
    }
    s->hang = p->lean + p->htilt;
    s->hc = (V){ s->neck.x - sin(s->hang) * 18.5, s->neck.y - cos(s->hang) * 18.5 + p->hdy };
}
/* head-local (x right, y down, front = -x) -> world */
static V HL(const Skel *s, double lx, double ly) { lx *= HK; ly *= HK; double c = cos(s->hang), sn = sin(s->hang); V r = { s->hc.x + c * lx + sn * ly, s->hc.y - sn * lx + c * ly }; return r; }

/* ---------------------------------------------------------------- parts */


static CGMutablePathRef PT;
static void m(double x, double y) { PT = CGPathCreateMutable(); CGPathMoveToPoint(PT, NULL, x, y); }
static void l(double x, double y) { CGPathAddLineToPoint(PT, NULL, x, y); }
static void q(double cx, double cy, double x, double y) { CGPathAddQuadCurveToPoint(PT, NULL, cx, cy, x, y); }
static void shape(uint32_t col, double w)           /* outlined, then forgotten */
{
    CGPathCloseSubpath(PT); CGContextSetLineJoin(C, kCGLineJoinRound); CGContextSetLineWidth(C, 2 * w); strokec(C_OUT);
    CGContextAddPath(C, PT); CGContextStrokePath(C); CGContextAddPath(C, PT); fillc(col); CGContextFillPath(C); CGPathRelease(PT);
}
static void oval(double x, double y, double rx, double ry, uint32_t col, double w)
{
    CGRect r = CGRectMake(x - rx, y - ry, 2 * rx, 2 * ry);
    if (w > 0) { CGContextSetLineWidth(C, 2 * w); strokec(C_OUT); CGContextStrokeEllipseInRect(C, r); }
    fillc(col); CGContextFillEllipseInRect(C, r);
}
static void ink(double x0, double y0, double cx, double cy, double x1, double y1, double w)
{
    CGContextBeginPath(C); CGContextMoveToPoint(C, x0, y0); CGContextAddQuadCurveToPoint(C, cx, cy, x1, y1);
    CGContextSetLineCap(C, kCGLineCapRound); CGContextSetLineWidth(C, w); strokec(C_OUT); CGContextStrokePath(C);
}
static void draw_head(const Pose *P, const Skel *s)
{
    if (ONLY >= 0 && ONLY != P_HEAD) return;
    CGContextSaveGState(C); CGContextTranslateCTM(C, s->hc.x, s->hc.y); CGContextRotateCTM(C, -s->hang);
    int e = P->expr;
    oval(0.6, 3, 16.4, 17, C_SKIN, OL);
    /* round glasses with the eyes behind them */
    for (int k = 0; k < 2; k++) {
        double x = k ? 9.9 : -9.1, y = k ? 1.0 : 0.5, px = k ? 7.0 : -7.6;
        oval(x, y, 7.7, 7.9, C_WHITE, 0.85);
        if (e == 4 || e == 6) ink(px - 3, y + 0.8, px, y + 3, px + 3, y + 0.8, 1.5);                  /* asleep, blinking */
        else if (e == 5) ink(px - 3, y + 2.4, px, y - 2.6, px + 3, y + 2.4, 1.6);                     /* happy */
        else { double r = e == 1 ? 0.75 : 1; line((V){ px, y - 1.0 * r }, (V){ px, y + 2.9 * r }, 2.1 * r, C_OUT); }
        ink(k ? 12.1 : -11.2, y + 8.6, k ? 12.1 : -11.2, y + 9, k ? 12.1 : -11.2, y + 10.4, 1.1);
    }
    ink(-1.4, 0.2, 0.4, -0.5, 2.2, 0.2, 1.3);
    /* mouth */
    if (e == 1 || e == 2 || e == 3) {                                                                  /* gritted teeth */
        m(0.4, 15.4); l(1.6, 11.6); q(6, 12.2, 10.8, 14.2); l(9.4, 15.4); l(1.7, 17.2); shape(C_WHITE, 0.8);
        ink(3.6, 12.2, 3.6, 14, 4.0, 16.6, 0.9); ink(6.2, 12.9, 6.2, 14, 6.6, 15.9, 0.9); ink(8.6, 13.6, 8.6, 14, 8.6, 15.4, 0.8);
    } else if (e == 4) ink(0, 14, 2, 15, 4.4, 14, 1.2);
    else if (e == 5) { m(-3.6, 11.8); q(2, 13.4, 7.6, 11.4); q(6.6, 17.6, 1.6, 17.4); q(-2.6, 17, -3.6, 11.8); shape(0x6a2468, 0.8); }
    else ink(1.6, 14.6, 6.6, 14.8, 9.2, 11.6, 1.35);                                                  /* the smirk */
    /* hair: one shape, with the parting, the two long sides and the tuft */
    m(-13.6, -21); q(-15.8, -25, -15.9, -29.4); q(-9, -30, -1.8, -25.6); q(9, -26.4, 17, -20); q(23.4, -14.6, 24.4, -1); q(25, 12, 18.9, 23.2);
    q(17.2, 24.6, 16.4, 22.6); q(15.6, 12, 17.9, -3.8); q(8, -5.4, 0.6, -13.2); q(-6, -8.2, -16.9, -6.4); q(-14.4, 8, -15.2, 20.6); q(-15.8, 24.4, -17.6, 23.2);
    q(-24.2, 14, -23.4, -2); q(-22.6, -14.6, -13.6, -21); shape(C_HAIR, OL);
    CGContextRestoreGState(C);
}
static void draw_torso(const Pose *P, const Skel *s)
{
    if (ONLY >= 0 && ONLY != P_TORSO) return;
    CGContextSaveGState(C); CGContextTranslateCTM(C, P->hip.x, P->hip.y); CGContextRotateCTM(C, -P->lean);
    double k = sitting(P) ? 0.42 : 1;                                                               /* sitting: the skirt of the coat folds under */
    if (ONLY >= 0) { m(1, -6); l(16, -6); l(16, 13 * k); l(1, 13 * k); shape(C_LILAC, OL); }          /* trousers seen through the opening */
    m(-12, -33); q(-17.4, -14, -25.4, 13 * k); q(-6, 12.6 * k, 5.4, 5.2 * k); q(7.6, 3, 8.4, -1.2); q(10.4, 9 * k, 20.8, 14.4 * k); q(18, -14, 13, -33); shape(C_COAT, OL);
    m(0, -30.4); l(-7, -30.6); l(-8, -26.0); l(-0.2, -25.6); shape(C_LILAC, 0.8);
    m(0.4, -30.4); l(7.6, -30.6); l(8.6, -25.4); l(0.6, -25.6); shape(C_LILAC, 0.8);
    m(0.3, -26); l(6.3, -14.2); l(-4.2, 4.6 * (k < 1 ? 0.5 : 1)); l(-7.9, -14.8); shape(C_LILAC, 0.95);
    CGContextRestoreGState(C);
}
static void draw_arm(const Pose *P, const Skel *s, int i)
{
    if (ONLY >= 0 && ONLY != P_ARMF + i) return;
    V f = dirv(P->arm[i][1]), h = vadd(s->wr[i], f, 3.2);
    oval(h.x, h.y, 6.8, 6.8, C_SKIN, OL);
    double w = 13.2;
    CGContextSetLineCap(C, kCGLineCapRound); CGContextSetLineJoin(C, kCGLineJoinRound);
    V cuff = vadd(s->wr[i], f, -2.2);
    /* the sleeve: one bent tube with a flat cuff */
    for (int pass = 0; pass < 2; pass++) {
        double ww = pass ? w : w + 2 * OL; uint32_t c = pass ? C_COAT : C_OUT;
        line(s->sh[i], s->el[i], ww, c);
        CGContextBeginPath(C); CGContextMoveToPoint(C, s->el[i].x, s->el[i].y); V e = vadd(cuff, f, pass ? 0 : OL); CGContextAddLineToPoint(C, e.x, e.y);
        CGContextSetLineCap(C, kCGLineCapButt); CGContextSetLineWidth(C, ww); strokec(c); CGContextStrokePath(C);
    }
}
static void draw_leg(const Pose *P, const Skel *s, int i)
{
    if (ONLY >= 0 && ONLY != P_LEGF + i) return;
    V a = s->hipj[i], k = s->knee[i], n = s->ank[i], t = { k.x - a.x, k.y - a.y }; double lt = hypot(t.x, t.y); t.x /= lt; t.y /= lt;
    if (ONLY >= 0) a = vadd(a, t, 12.5);                /* as a loose part it is drawn over the coat: keep clear of it */
    int up = P->leg_ik[i];
    CGContextSetLineJoin(C, kCGLineJoinRound); CGContextSetLineCap(C, kCGLineCapButt);
    if (!up) for (int pass = 0; pass < 2; pass++) {
        CGContextBeginPath(C); CGContextMoveToPoint(C, a.x, a.y); CGContextAddLineToPoint(C, k.x, k.y); CGContextAddLineToPoint(C, n.x, n.y);
        CGContextSetLineWidth(C, 16.2 + (pass ? 0 : 2 * OL)); strokec(pass ? C_LILAC : C_OUT); CGContextStrokePath(C);
    }
    double sd = i ? 1 : -1;
    if (up) {                                             /* on his feet: straight wide trousers with a flared cuff */
        double u = n.y - 5;
        m(a.x - sd * 8.2, a.y); l(n.x - sd * 8.2, n.y + 2); l(n.x + sd * 12.4, n.y + 2); q(n.x + sd * 12.8, n.y - 3, n.x + sd * 9.6, u); l(a.x + sd * 8.2 + (n.x - a.x) * 0.6, a.y + (u - a.y) * 0.6); l(a.x + sd * 8.2, a.y); shape(C_LILAC, OL);
    }
    CGContextSaveGState(C); CGContextTranslateCTM(C, n.x, n.y);
    if (up) {
        CGContextRotateCTM(C, P->foot[i]);
        m(sd * -8.2, 1.2); q(sd * -1, 0, sd * 6, -3.2); q(sd * 19.4, -5, sd * 19.4, 2.4); q(sd * 19.4, 8, sd * 12, 8); l(sd * -1, 8); q(sd * -7.6, 7.6, sd * -8.2, 1.2); shape(C_WHITE, OL);
    } else {                                              /* off the ground: the shoe follows the shin */
        V d = { n.x - k.x, n.y - k.y }; CGContextRotateCTM(C, atan2(d.y, d.x) - M_PI / 2);
        m(-9.6, 1); q(-10.4, -3.6, -4, -3.4); l(4, -3.4); q(10.4, -3.6, 9.6, 1); q(10.6, 9.6, 0, 9.6); q(-10.6, 9.6, -9.6, 1); shape(C_WHITE, OL);
    }
    CGContextRestoreGState(C);
}
static void draw_all(const Pose *P)
{
    Skel s; skel(P, &s);
    draw_arm(P, &s, 0); draw_leg(P, &s, 0); draw_leg(P, &s, 1); draw_torso(P, &s);
    int low = fabs(P->arm[1][0]) < 1.7;             /* the long hair falls over a lowered arm */
    if (low) draw_arm(P, &s, 1); draw_head(P, &s); if (!low) draw_arm(P, &s, 1);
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
static const double ANK_Y = 137;      /* feet rest at the same line as the others (ground 146, shoe is 4 thick) */
static void base_stand(Pose *p)
{
    memset(p, 0, sizeof *p);
    p->hip = (V){ 60, 107.6 }; p->lean = D2R(-1.5); p->pivy = 28;
    p->arm[0][0] = D2R(20); p->arm[0][1] = D2R(12); p->arm[1][0] = D2R(-42); p->arm[1][1] = D2R(46);
    p->leg_ik[0] = p->leg_ik[1] = 1; p->ank[0] = (V){ 51.4, ANK_Y }; p->ank[1] = (V){ 68.6, ANK_Y };
}
static void frame_pose(int f, Pose *p)
{
    base_stand(p);
    if (f == F_IDLE2) p->hip.y += 0.8;
    if (f >= F_WALK0 && f <= F_WALK5) {
        double ph = (f - F_WALK0) / 6.0, stride = 10.0;
        for (int i = 0; i < 2; i++) {
            double q = fmod(ph + (i ? 0.5 : 0.0), 1.0), base = i ? 68 : 52;
            if (q < 0.5) { double t = q / 0.5; p->ank[i] = (V){ base - stride / 2 + stride * t, ANK_Y }; p->foot[i] = 0; }
            else { double t = (q - 0.5) / 0.5; p->ank[i] = (V){ base + stride / 2 - stride * (0.5 - 0.5 * cos(M_PI * t)), ANK_Y - 5 * sin(M_PI * t) }; p->foot[i] = D2R(-18) * sin(M_PI * t); }
        }
        double sw = sin(2 * M_PI * ph);
        p->hip.y += 1.0 - 1.4 * fabs(cos(2 * M_PI * ph)); p->lean = D2R(-4);
        p->arm[0][0] = D2R(-18 * sw + 4); p->arm[0][1] = D2R(-8 * sw + 24); p->arm[1][0] = D2R(18 * sw + 2); p->arm[1][1] = D2R(18 * sw + 26);
    }
    if (f == F_SIT || f == F_SIT_BLINK || f == F_SLEEP) {
        p->hip = (V){ 68, 136 }; p->lean = D2R(5); p->hdy = 0.5;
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
        p->hip = (V){ 60, 113 }; p->lean = D2R(8); p->expr = 2; p->hdy = 2;
        p->arm[0][0] = D2R(-70); p->arm[0][1] = D2R(-52); p->arm[1][0] = D2R(60); p->arm[1][1] = D2R(70);
        p->ank[0] = (V){ 49, ANK_Y }; p->ank[1] = (V){ 70, ANK_Y };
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
        fprintf(o, "/* generated by tools/seth_render.m: Seth's frames, ragdoll parts and joint tables (run-length words, like frames_z.c) */\n#pragma once\n");
        fprintf(o, "static const uint32_t SETH_W[%d] = {", NW);
        for (int i = 0; i < NW; i++) fprintf(o, "%s0x%x,", i % 14 ? "" : "\n", W_[i]);
        fprintf(o, "\n};\nstatic const FrameSet SETH_FS = {\n  .words = %d,\n  .off = {", NW);
        for (int fi = 0; fi < 2; fi++) { fprintf(o, "{"); for (int f = 0; f < FCOUNT; f++) fprintf(o, "%d,", off[fi][f]); fprintf(o, "},"); }
        fprintf(o, "},\n  .head = {");
        for (int fi = 0; fi < 2; fi++) { fprintf(o, "{"); for (int f = 0; f < FCOUNT; f++) fprintf(o, "{%d,%d},", head[fi][f][0], head[fi][f][1]); fprintf(o, "},"); }
        fprintf(o, "},\n  .grab_y10 = 310, .head_r10 = 215, .head_top10 = 255, .half_w = 24,\n  .joint = {");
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
