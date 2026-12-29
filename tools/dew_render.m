/* dew_render: draws Dew from their Roblox avatar: a black devil duck sitting on a red "Got Milk?" visor, one green and one red lens, white
   headphones, a long striped scarf with a fringe, a red shirt, blocky white arms, black trousers with keys and a chocolate milk.
   Same skeleton, poses and output as the other tools/_render.m files; writes src/dew_data.h.
     sh tools/render.sh dew   (Linux or Mac) */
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
#define C_OUT   0x121014
#define C_SKIN  0xf7f7fa
#define C_SKIN2 0xc9cad4
#define C_WHITE 0xf7f7fa
#define C_WHT2  0xbfc1cc
#define C_WHT3  0x9698a6
#define C_RED   0xd2262a
#define C_RED2  0x9c1a20
#define C_RED3  0xf05a56
#define C_SCARF 0x8e1220
#define C_SCAR2 0x3a0a12
#define C_SCAR3 0xc42a34
#define C_BLACK 0x2a2a30
#define C_BLK2  0x1a1a1f
#define C_BLK3  0x55555f
#define C_DUCK  0x26262c
#define C_BLUE  0x6b7fae
#define C_BLUE2 0x46567e
#define C_CHOC  0x5c4130
#define C_CHOC2 0x42301f
#define C_SHOE  0x232328
#define C_SHOE2 0x55555f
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
static void oval(double x, double y, double rx, double ry, uint32_t c, double o)
{
    if (o > 0) { fillc(C_OUT); CGContextFillEllipseInRect(C, CGRectMake(x - rx - o, y - ry - o, 2 * (rx + o), 2 * (ry + o))); }
    fillc(c); CGContextFillEllipseInRect(C, CGRectMake(x - rx, y - ry, 2 * rx, 2 * ry));
}
static void carton(const Pose *P)                                       /* the milk carton worn as a backpack: behind the shoulder */
{
    CGContextSaveGState(C); CGContextTranslateCTM(C, P->hip.x, P->hip.y); CGContextRotateCTM(C, -P->lean);
    static const V b[] = { { 4, -36 }, { 20.4, -36 }, { 20.4, -8 }, { 4, -8 } }, t[] = { { 4, -36 }, { 7.4, -42.6 }, { 18, -42.6 }, { 20.4, -36 } };
    poly(b, 4, C_RED2, OL); poly(t, 4, C_BLUE, OL); block((V){ 7.6, -43.4 }, (V){ 18, -43.4 }, 3, 0.6, C_BLUE2, 0.8);
    line((V){ 5, -35 }, (V){ 19.4, -35 }, 1.6, C_BLUE);
    CGContextRestoreGState(C);
}
static void draw_back(const Pose *P, const Skel *s) { (void)s; if (ONLY < 0 || ONLY == P_TORSO) carton(P); }
static void word(const char *t, double x, double y, double size, double ang, uint32_t c)
{
#ifdef __APPLE__
    CTFontRef f = CTFontCreateWithName(CFSTR("ArialRoundedMTBold"), size, NULL);
    CGColorRef col = CGColorCreateSRGB(((c >> 16) & 255) / 255.0, ((c >> 8) & 255) / 255.0, (c & 255) / 255.0, 1);
    NSAttributedString *a = [[NSAttributedString alloc] initWithString:@(t) attributes:@{ (id)kCTFontAttributeName: (__bridge id)f, (id)kCTForegroundColorAttributeName: (__bridge id)col }];
    CTLineRef l = CTLineCreateWithAttributedString((CFAttributedStringRef)a); double w = CTLineGetTypographicBounds(l, NULL, NULL, NULL);
    CGContextSaveGState(C); CGContextTranslateCTM(C, x, y); CGContextRotateCTM(C, ang); CGContextScaleCTM(C, 1, -1); CGContextSetTextMatrix(C, CGAffineTransformIdentity); CGContextSetTextPosition(C, -w / 2, 0); CTLineDraw(l, C);
    CGContextRestoreGState(C); CFRelease(l); CFRelease(f); CGColorRelease(col);
#else
    CGContextSaveGState(C); CGContextTranslateCTM(C, x, y); CGContextRotateCTM(C, ang); CGContextSetRGBFillColor(C, ((c >> 16) & 255) / 255.0, ((c >> 8) & 255) / 255.0, (c & 255) / 255.0, 1);
    cg_text(C, t, "Arial Rounded MT Bold", size, 0, 0, 0); CGContextRestoreGState(C);
#endif
}
static void draw_head(const Pose *P, const Skel *s)
{
    if (ONLY >= 0 && ONLY != P_HEAD) return;
    in_head(s);
    int e = P->expr;
    /* the duck: tail up behind, round body, head turned to us, little horns */
    CGContextBeginPath(C); CGContextMoveToPoint(C, -7.4, -13); CGContextAddCurveToPoint(C, -10, -19, -6, -21.6, 0, -21.6); CGContextAddCurveToPoint(C, 5, -21.4, 8.4, -23.6, 8.6, -27.4); CGContextAddCurveToPoint(C, 13.6, -22, 12.4, -15, 8.4, -13); CGContextClosePath(C);
    CGContextSetLineJoin(C, kCGLineJoinRound); CGContextSetLineWidth(C, 1.9); strokec(C_OUT); fillc(C_DUCK); CGContextDrawPath(C, kCGPathFillStroke);
    strand(4, -18.6, 8, -18.6, 9.6, -22, 1.1, C_BLK3); strand(-5.6, -16, -3, -14.6, 1, -15, 0.9, C_BLK3);
    for (int k = 0; k < 2; k++) { double d = k ? 1 : -1; V h[] = { { -2.6 + d * 2.6, -29 }, { -2.6 + d * 5.4, -28 }, { -2.6 + d * 6.2, -32.4 } }; poly(h, 3, C_RED, 0.8); }
    oval(-2.6, -24.6, 6, 5.6, C_DUCK, 0.95);
    strand(-6.4, -27.4, -4.4, -29, -1.6, -28.8, 1.1, C_BLK3);
    line((V){ -7, -26.2 }, (V){ -5, -25 }, 1.4, 0xff4438); line((V){ 0.4, -26.2 }, (V){ -1.4, -25 }, 1.4, 0xff4438);
    oval(-3.6, -22.4, 3.1, 1.9, 0xf58a2c, 0.8); strand(-6.4, -22.2, -3.6, -21.4, -0.8, -22.2, 0.8, 0xa8521a);
    /* headphones: the far cup peeps out, the near one comes last */
    oval(-12.6, 0.6, 2.4, 5.2, C_WHT2, 0.95);
    face(C_SKIN);
    /* two-tone shades; they squint, widen and droop with the mood */
    double o = e == 1 ? 1.5 : e == 4 || e == 6 ? -1.6 : e == 5 ? -0.8 : 0;
    for (int k = 0; k < 2; k++) {
        double x0 = k ? 0.4 : -10.6, x1 = k ? 9 : -2.6, ym = 5.2 + o;
        for (int pass = 0; pass < 2; pass++) {
            CGContextBeginPath(C); CGContextMoveToPoint(C, x0, 0.4); CGContextAddLineToPoint(C, x1, 0.4); CGContextAddCurveToPoint(C, x1, ym + 0.8, x0 + 1, ym + 0.8, x0, 0.4); CGContextClosePath(C); CGContextSetLineJoin(C, kCGLineJoinRound);
            if (!pass) { CGContextSetLineWidth(C, 3); strokec(C_OUT); CGContextStrokePath(C); } else { CGContextSetLineWidth(C, 1.2); strokec(k ? 0xf2f2f6 : 0xf2f2f6); fillc(k ? 0xe4343a : 0x4fbf3a); CGContextDrawPath(C, kCGPathFillStroke); }
        }
        strand(x0 + 1.8, 2, (x0 + x1) / 2, 2.6, x1 - 2, 1.8, 0.8, k ? 0xff9a90 : 0xa6f08e);
    }
    if (e == 1) { CGContextBeginPath(C); CGContextAddEllipseInRect(C, CGRectMake(-1.8, 7, 4.2, 4)); fillc(C_OUT); CGContextFillPath(C); }
    else if (e == 2 || e == 3) strand(-2.4, 9.8, 0.2, 7.8, 3.4, 9.4, 1.3, C_OUT);
    else if (e == 4) strand(-1.8, 8.8, 0, 9.4, 2, 8.6, 1.2, C_OUT);
    else if (e == 5) { CGContextBeginPath(C); CGContextMoveToPoint(C, -3, 7.8); CGContextAddQuadCurveToPoint(C, 0.6, 13.4, 4.2, 7); CGContextClosePath(C); fillc(C_OUT); CGContextFillPath(C); }
    else strand(-2.4, 9.4, 2.4, 10.6, 3.8, 6.8, 1.4, C_OUT);                /* the lopsided smirk */
    /* the visor: band round the head, then the peak */
    block((V){ -8, -13 }, (V){ 8.4, -13 }, 5.4, 2.6, C_WHITE, 0.95);
    CGContextBeginPath(C); CGContextMoveToPoint(C, -12.2, -11.8); CGContextAddQuadCurveToPoint(C, 0, -14.6, 12.4, -12.6); CGContextAddLineToPoint(C, 12.4, -4.6); CGContextAddQuadCurveToPoint(C, 0, -6, -12.4, -3.6); CGContextClosePath(C);
    CGContextSetLineWidth(C, 1.9); strokec(C_OUT); fillc(C_RED); CGContextDrawPath(C, kCGPathFillStroke);
    CGContextBeginPath(C); CGContextMoveToPoint(C, -12.4, -4.8); CGContextAddQuadCurveToPoint(C, -2, -7, 9.6, -5.4); CGContextAddQuadCurveToPoint(C, 8.6, -0.8, 5.6, 0.6); CGContextAddQuadCurveToPoint(C, -5, 1.6, -14, 1); CGContextAddQuadCurveToPoint(C, -14.4, -2, -12.4, -4.8); CGContextClosePath(C);
    CGContextSetLineWidth(C, 1.9); strokec(C_OUT); fillc(C_RED); CGContextDrawPath(C, kCGPathFillStroke);
    strand(-13, 0, -5, 0.7, 5, -0.3, 0.9, C_RED2); strand(-10.6, -3.4, -3, -4.8, 6, -4, 1.0, C_RED3);
    word("Got Milk?", -0.6, -6.9, 5.1, -0.02, 0xffffff);
    /* the near headphone cup, with its L */
    oval(12.4, 0.4, 4.2, 6.4, C_WHITE, 0.95); oval(13, 0.4, 2.9, 4.9, 0xe4e5ec, 0);
    line((V){ 12, -2 }, (V){ 12, 2.4 }, 1.1, C_BLK2); line((V){ 12, 2.4 }, (V){ 14.4, 2.4 }, 1.1, C_BLK2);
    CGContextRestoreGState(C);
}
static void tail(double x, double y, double x2, double y2, double w)      /* a hanging end of the scarf: stripes along it, and a fringe */
{
    for (int k = -2; k <= 2; k++) { line((V){ x2 + k * w / 5, y2 - 1 }, (V){ x2 + k * w / 5 + 0.2 * k, y2 + 4.4 }, 2.4, C_OUT); }
    for (int k = -2; k <= 2; k++) { line((V){ x2 + k * w / 5, y2 - 1 }, (V){ x2 + k * w / 5 + 0.2 * k, y2 + 4 }, 1.1, k & 1 ? C_SCARF : C_SCAR3); }
    block((V){ x, y }, (V){ x2, y2 }, w, 1, C_SCARF, OL);
    for (int k = -1; k <= 1; k++) line((V){ x + k * w * 0.3, y }, (V){ x2 + k * w * 0.3, y2 }, 1.3, k ? C_SCAR2 : C_SCAR3);
}
static void draw_torso(const Pose *P, const Skel *s)
{
    if (ONLY >= 0 && ONLY != P_TORSO) return;
    CGContextSaveGState(C); CGContextTranslateCTM(C, P->hip.x, P->hip.y); CGContextRotateCTM(C, -P->lean);
    static const V hp[] = { { -12, -8 }, { 12.6, -8 }, { 13, 4 }, { -12.6, 4 } }; poly(hp, 4, C_BLACK, OL);
    static const V sh[] = { { -13.6, -34.6 }, { 14.2, -34.6 }, { 13.2, -4 }, { -12.8, -4 } }; poly(sh, 4, C_RED, OL);
    static const V si[] = { { -13.6, -34.6 }, { -10.4, -34.6 }, { -9.8, -9 }, { -12.6, -9 } }, si2[] = { { 14.2, -34.6 }, { 10.4, -34.6 }, { 9.8, -9 }, { 13.2, -9 } };
    path_poly(si, 4); fillc(C_RED2); CGContextFillPath(C); path_poly(si2, 4); fillc(C_RED2); CGContextFillPath(C);
    line((V){ -11.6, -8 }, (V){ 12.2, -8 }, 1.0, C_RED2); line((V){ -11.8, -5.4 }, (V){ 12.4, -5.4 }, 1.2, C_RED3);
    block((V){ 9.2, -24 }, (V){ 9.2, -18 }, 4, 0.8, 0xffffff, 0.6); line((V){ 7.8, -18.6 }, (V){ 10.6, -18.6 }, 1.4, 0x5aa6d8);
    /* keys on a clip */
    strand(-8.4, -5, -9.4, -2.4, -7.6, -1.4, 1.3, 0xb8bac6); oval(-7.8, 1.2, 2.1, 2.7, C_BLK3, 0.8); line((V){ -5.6, -1 }, (V){ -4.8, 3 }, 1.4, 0xb8bac6);
    /* the scarf: two ends, then the wrap */
    tail(-5, -30, -4.4, -17.4, 8); tail(4.6, -30, 5.6, -10.4, 8.8);
    block((V){ -8.6, -31.6 }, (V){ 9, -32 }, 8.4, 3.8, C_SCARF, OL);
    strand(-11, -33, -2, -28.4, 11.2, -33.6, 1.3, C_SCAR2); strand(-10.6, -31, -1.6, -26.4, 10.4, -31, 1.2, C_SCAR3); strand(-9, -34.8, -1, -31, 10, -35, 1.1, C_SCAR3);
    CGContextRestoreGState(C);
}
static void draw_arm(const Pose *P, const Skel *s, int i)
{
    if (ONLY >= 0 && ONLY != P_ARMF + i) return;
    V u = dirv(P->arm[i][0]), f = dirv(P->arm[i][1]), q = { f.y, -f.x };
    uint32_t c = i ? C_WHITE : C_WHT2, sd = i ? C_WHT2 : C_WHT3; double b = q.x > 0 ? 1 : -1;          /* big blocky arms, shaded along the back */
    if (!i) {                                                             /* chocolate milk with a bent straw, always at hand */
        V g = vadd(s->glove[i], (V){ -7, 0 }, 1);
        line(vadd(g, (V){ 0.6, -6 }, 1), vadd(g, (V){ 0, -13 }, 1), 2.9, C_OUT); line(vadd(g, (V){ 0, -13 }, 1), vadd(g, (V){ -4, -14.4 }, 1), 2.9, C_OUT);
        line(vadd(g, (V){ 0.6, -6 }, 1), vadd(g, (V){ 0, -13 }, 1), 1.5, 0xffffff); line(vadd(g, (V){ 0, -13 }, 1), vadd(g, (V){ -4, -14.4 }, 1), 1.5, C_RED3);
        V k[] = { { g.x - 5.2, g.y - 7 }, { g.x + 5.2, g.y - 7 }, { g.x + 4.2, g.y + 7 }, { g.x - 4.2, g.y + 7 } }; poly(k, 4, C_CHOC, OL);
        line((V){ g.x + 3, g.y - 5 }, (V){ g.x + 2.4, g.y + 6 }, 1.8, C_CHOC2); block((V){ g.x - 4.8, g.y - 7 }, (V){ g.x + 4.8, g.y - 7 }, 2.8, 1, 0xdfe2f2, 0.7);
    }
    block(vadd(s->el[i], f, -2.5), vadd(s->glove[i], f, 4), 12, 2, c, OL);
    block(vadd(s->sh[i], u, -5.4), vadd(s->el[i], u, 2), 12.6, 2.2, c, OL);
    block(vadd(s->el[i], f, -1), vadd(s->el[i], f, 6), 10.4, 1.6, c, 0);
    line(vadd(vadd(s->el[i], f, 4), q, 4.4 * b), vadd(vadd(s->glove[i], f, 2), q, 4.4 * b), 2.2, sd);
    line(vadd(vadd(s->glove[i], f, -1), q, -4.4), vadd(vadd(s->glove[i], f, -1), q, 4.4), 0.8, sd);
}
static void draw_leg(const Pose *P, const Skel *s, int i)
{
    if (ONLY >= 0 && ONLY != P_LEGF + i) return;
    V a = s->hipj[i], k = s->knee[i], n = s->ank[i];
    V t = { k.x - a.x, k.y - a.y }, d = { n.x - k.x, n.y - k.y }; double lt = hypot(t.x, t.y), ld = hypot(d.x, d.y); t.x /= lt; t.y /= lt; d.x /= ld; d.y /= ld;
    V pd = { d.y, -d.x }, pt = { t.y, -t.x }; (void)pt;
    double f = P->foot[i], cf = cos(f), sf = sin(f);
    V heel = { n.x + 6.4 * cf, n.y + 1.5 + 6.4 * sf }, toe = { n.x - 8.6 * cf, n.y + 1.5 - 8.6 * sf };
    block(heel, toe, 7.4, 1.6, C_SHOE, OL);
    line(vadd(heel, (V){ -0.8 * cf, 1.4 }, 1), vadd(toe, (V){ 1.8 * cf, 1.4 }, 1), 0.9, C_SHOE2);
    uint32_t c = i ? C_BLACK : C_BLK2;
    block(vadd(k, d, -3.5), vadd(n, d, 1), 13, 1.8, c, OL);
    block(vadd(a, t, ONLY >= 0 ? 3 : i ? 3 : -1), vadd(k, t, 2), 13, 2, c, OL);
    block(vadd(k, d, -2.4), vadd(k, d, 6), 12, 1.8, c, 0);
    line(vadd(vadd(n, d, -1.4), pd, -5.4), vadd(vadd(n, d, -1.4), pd, 5.4), 1.0, C_BLK3);
    if (i) { line(vadd(vadd(k, d, 2), pd, 4.4), vadd(vadd(n, d, -5), pd, 4.4), 1.2, C_BLK3); line(vadd(vadd(a, t, 6), pt, 4.4), vadd(vadd(k, t, -3), pt, 4.4), 1.2, C_BLK3); }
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
        fprintf(o, "/* generated by tools/dew_render.m: Dew's frames, ragdoll parts and joint tables (run-length words, like frames_z.c) */\n#pragma once\n");
        fprintf(o, "static const uint32_t DEW_W[%d] = {", NW);
        for (int i = 0; i < NW; i++) fprintf(o, "%s0x%x,", i % 14 ? "" : "\n", W_[i]);
        fprintf(o, "\n};\nstatic const FrameSet DEW_FS = {\n  .words = %d,\n  .off = {", NW);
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
