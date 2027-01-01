/* Characters the user makes in the character creator (ui/studio.html).
 *
 * A character is one small file: "CWC1\n", then "key=value" lines (name, action, joints, and one list of
 * lines per thing they can say, entries separated by tabs), an empty line, then six body parts, each as
 * u32 length + raw deflate of a 240x300 straight-alpha RGBA picture (the part where it sits on a standing,
 * left-facing body). Everything else -- every pose, both facings, the ragdoll layers -- is made here, so all
 * front ends share it.  Included by core.h; also compiles as C++ (Haiku). */
#pragma once

#define CW_CW (CW_GRID_W * CW_SS)        /* 240 x 300: the size of every part and frame */
#define CW_CH (CW_GRID_H * CW_SS)
#define CW_CPIX (CW_CW * CW_CH)
#define CW_PARTS 6                       /* torso, head, far arm, near arm, far leg, near leg (the L_ order) */
#define CW_CATS 31                       /* the 30 lists of CharDef, plus what they say when doing their action */
#define CW_FILE_MAX (6 * 1024 * 1024)

static const char *const CW_CAT_KEY[CW_CATS] = { "idle", "click", "drag", "thrown", "land", "getup", "wake", "pet", "wave", "hi",
    "bye", "zzz", "window", "ride", "stare", "hop", "morning", "night", "comfort", "tag", "catch", "tagend", "knock", "hug",
    "hugback", "shot", "scared", "mourn", "revive", "patch", "doing" };

typedef struct {
    int used, action;                    /* action: the UQ_ kind borrowed from the others */
    int size;                            /* percent of the normal size, 50 to 200 */
    wchar_t name[25];
    wchar_t *text;                       /* every line, one after another */
    const wchar_t **list[CW_CATS];
    int count[CW_CATS];
    uint32_t *words;                     /* run-length frames, like the built-in characters' */
    FrameSet fs;
    unsigned char *raw; size_t raw_len;  /* the file itself, so the creator can open it again */
    char persona[2404];          /* "persona=" in the file: how they talk and act when Pet AI is on */
} CwCustom;
/* (past the user's own: looks a mod puts over a built-in character, "sprite packs") */
#define CW_SKINS 8
static CwCustom g_cust[CW_CUSTOM + CW_SKINS];

/* the front end says where character number `slot` is kept (UTF-8); 0 = it is not kept in a file */
static int plat_custom_file(int slot, char *path, int cap);
static FILE *plat_fopen(const char *path, const char *mode)
{
#ifdef _WIN32
    wchar_t wp[1024], wm[8];
    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, wp, 1024) || !MultiByteToWideChar(CP_UTF8, 0, mode, -1, wm, 8)) return NULL;
    return _wfopen(wp, wm);
#else
    return fopen(path, mode);
#endif
}

/* ------------------------------------------------------------------ text */
static int cw_utf8(const char *s, const char *end, wchar_t *out)     /* returns the number of wchar_t written */
{
    int n = 0;
    while (s < end) {
        unsigned char c = (unsigned char)*s++;
        unsigned u = c;
        int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
        if (more) u = c & (0x3F >> more);
        for (int i = 0; i < more && s < end; i++) u = (u << 6) | ((unsigned char)*s++ & 63);
        if (u > 0x10FFFF || (u >= 0xD800 && u < 0xE000)) u = '?';      /* no such letter */
        if (sizeof(wchar_t) == 2 && u > 0xFFFF) { u -= 0x10000; out[n++] = (wchar_t)(0xD800 + (u >> 10)); out[n++] = (wchar_t)(0xDC00 + (u & 0x3FF)); }
        else out[n++] = (wchar_t)u;
    }
    return n;
}

/* ------------------------------------------------------------------ pictures */
static void cw_rim(uint32_t *out, int fw, int fh);          /* core.h: the light rim every frame has */

typedef struct { double x, y; } CwPt;
typedef struct { double c, s, px, py, tx, ty; } CwXf;       /* rotate about (px,py), which lands on (tx,ty) */
static CwXf cw_xf(double deg, CwPt pivot, CwPt to)
{
    CwXf m; double a = deg * M_PI / 180.0;
    m.c = cos(a); m.s = sin(a); m.px = pivot.x; m.py = pivot.y; m.tx = to.x; m.ty = to.y;
    return m;
}
static CwPt cw_map(const CwXf *m, CwPt p)
{
    CwPt r = { m->tx + m->c * (p.x - m->px) - m->s * (p.y - m->py), m->ty + m->s * (p.x - m->px) + m->c * (p.y - m->py) };
    return r;
}
/* draw src, moved by m, over dst (both premultiplied 240x300); off_y shifts it all down */
static void cw_stamp(uint32_t *dst, const uint32_t *src, const CwXf *m, double off_y)
{
    for (int y = 0; y < CW_CH; y++) for (int x = 0; x < CW_CW; x++) {
        double vx = x + 0.5 - m->tx, vy = y + 0.5 - off_y - m->ty;
        double sx = m->px + m->c * vx + m->s * vy - 0.5, sy = m->py - m->s * vx + m->c * vy - 0.5;
        int x0 = (int)floor(sx), y0 = (int)floor(sy);
        if (x0 < -1 || y0 < -1 || x0 >= CW_CW || y0 >= CW_CH) continue;
        double ax = sx - x0, ay = sy - y0, ch[4] = { 0, 0, 0, 0 };
        for (int q = 0; q < 4; q++) {
            int xx = x0 + (q & 1), yy = y0 + (q >> 1);
            if (xx < 0 || xx >= CW_CW || yy < 0 || yy >= CW_CH) continue;
            double w = ((q & 1) ? ax : 1 - ax) * ((q >> 1) ? ay : 1 - ay);
            uint32_t u = src[yy * CW_CW + xx];
            ch[0] += w * (u >> 24); ch[1] += w * ((u >> 16) & 255); ch[2] += w * ((u >> 8) & 255); ch[3] += w * (u & 255);
        }
        unsigned sa = (unsigned)(ch[0] + 0.5);
        if (!sa) continue;
        uint32_t o = dst[y * CW_CW + x]; unsigned ia = 255 - sa;
        unsigned A = sa + ((o >> 24) * ia + 127) / 255, R = (unsigned)(ch[1] + 0.5) + (((o >> 16) & 255) * ia + 127) / 255;
        unsigned G = (unsigned)(ch[2] + 0.5) + (((o >> 8) & 255) * ia + 127) / 255, B = (unsigned)(ch[3] + 0.5) + ((o & 255) * ia + 127) / 255;
        dst[y * CW_CW + x] = ((A > 255 ? 255 : A) << 24) | ((R > 255 ? 255 : R) << 16) | ((G > 255 ? 255 : G) << 8) | (B > 255 ? 255 : B);
    }
}

/* ------------------------------------------------------------------ poses
 * degrees; arms and legs: 0 = as drawn, positive = swung forward. */
typedef struct { double armf, armn, legf, legn, head, lean; int air; } CwPose;
static CwPose cw_pose(int f)
{
    CwPose p = { 0, 0, 0, 0, 0, 0, 0 };
    if (f == F_IDLE2) p.head = 5;
    else if (f >= F_WALK0 && f <= F_WALK5) { double s = sin(2 * M_PI * (f - F_WALK0) / 6.0); p.legf = 28 * s; p.legn = -28 * s; p.armf = -22 * s; p.armn = 22 * s; }
    else if (f >= F_SIT && f <= F_SLEEP) { p.legf = 80; p.legn = 92; p.armf = 18; p.armn = 30; if (f == F_SLEEP) { p.head = 20; p.lean = 4; } }
    else if (f == F_FALL0) { p.armf = -140; p.armn = 150; p.legf = -20; p.legn = 20; p.air = 1; }
    else if (f == F_FALL1) { p.armf = -158; p.armn = 132; p.legf = 14; p.legn = -14; p.air = 1; }
    else if (f == F_POP) { p.armf = -110; p.armn = 110; p.legf = -25; p.legn = 25; }
    else if (f == F_LAND) { p.armf = -60; p.armn = 60; p.legf = -38; p.legn = 38; p.head = 6; }
    else if (f >= F_DANGLE0 && f <= F_DANGLE4) { double s = sin(2 * M_PI * (f - F_DANGLE0) / 5.0); p.armf = -168; p.armn = 168; p.legf = 14 * s; p.legn = -10 * s; p.air = 1; }
    else if (f == F_WAVE0) p.armn = 138;
    else if (f == F_WAVE1) { p.armn = 165; p.head = -4; }
    else if (f == F_SURPRISED) { p.armf = -48; p.armn = 48; }
    else if (f == F_PET0) p.head = 9;
    else if (f == F_PET1) p.head = -9;
    return p;
}

typedef struct {
    uint32_t *part[CW_PARTS];
    CwPt joint[5];                       /* neck, far shoulder, near shoulder, far hip, near hip (LJ_ order) */
    CwPt end[CW_PARTS];                  /* the far end of each limb; for the head its centre */
    double drop;                         /* how far the standing pose is shifted so the feet touch the ground */
} CwRig;

/* the six transforms of one pose (before any drop to the ground), and where the joints end up */
static void cw_place(const CwRig *r, const CwPose *p, CwXf *m, CwPt *jt)
{
    CwPt hip = { (r->joint[LJ_HIP_FAR].x + r->joint[LJ_HIP_NEAR].x) / 2, (r->joint[LJ_HIP_FAR].y + r->joint[LJ_HIP_NEAR].y) / 2 };
    m[L_TORSO] = cw_xf(-p->lean, hip, hip);
    for (int j = 0; j < 5; j++) jt[j] = cw_map(&m[L_TORSO], r->joint[j]);
    m[L_HEAD] = cw_xf(-(p->lean + p->head), r->joint[LJ_NECK], jt[LJ_NECK]);
    m[L_ARM_FAR] = cw_xf(p->armf, r->joint[LJ_SH_FAR], jt[LJ_SH_FAR]);
    m[L_ARM_NEAR] = cw_xf(p->armn, r->joint[LJ_SH_NEAR], jt[LJ_SH_NEAR]);
    m[L_LEG_FAR] = cw_xf(p->legf, r->joint[LJ_HIP_FAR], jt[LJ_HIP_FAR]);
    m[L_LEG_NEAR] = cw_xf(p->legn, r->joint[LJ_HIP_NEAR], jt[LJ_HIP_NEAR]);
}
static const int CW_DRAW[CW_PARTS] = { L_ARM_FAR, L_LEG_FAR, L_TORSO, L_LEG_NEAR, L_HEAD, L_ARM_NEAR };

static int cw_bottom(const uint32_t *px) { for (int y = CW_CH - 1; y >= 0; y--) for (int x = 0; x < CW_CW; x++) if ((px[y * CW_CW + x] >> 24) > 110) return y + 1; return CW_GROUND_Y * CW_SS; }
static void cw_bbox(const uint32_t *px, int *x0, int *y0, int *x1, int *y1)
{
    *x0 = CW_CW; *y0 = CW_CH; *x1 = 0; *y1 = 0;
    for (int y = 0; y < CW_CH; y++) for (int x = 0; x < CW_CW; x++) if ((px[y * CW_CW + x] >> 24) > 110) {
        if (x < *x0) *x0 = x; if (x >= *x1) *x1 = x + 1; if (y < *y0) *y0 = y; if (y >= *y1) *y1 = y + 1;
    }
}
static void cw_mirror(uint32_t *out, const uint32_t *in) { for (int y = 0; y < CW_CH; y++) for (int x = 0; x < CW_CW; x++) out[y * CW_CW + x] = in[y * CW_CW + CW_CW - 1 - x]; }

/* one pose as a picture; returns the drop used */
static double cw_render(const CwRig *r, const CwPose *p, uint32_t *out, uint32_t *tmp)
{
    CwXf m[CW_PARTS]; CwPt jt[5];
    cw_place(r, p, m, jt);
    double drop = r->drop;
    if (!p->air) {                       /* on the ground: find the lowest pixel and put it there */
        memset(tmp, 0, CW_CPIX * 4);
        for (int i = 0; i < CW_PARTS; i++) cw_stamp(tmp, r->part[CW_DRAW[i]], &m[CW_DRAW[i]], -40);
        drop = CW_GROUND_Y * CW_SS - (cw_bottom(tmp) + 40);
    }
    memset(out, 0, CW_CPIX * 4);
    for (int i = 0; i < CW_PARTS; i++) cw_stamp(out, r->part[CW_DRAW[i]], &m[CW_DRAW[i]], drop);
    return drop;
}

typedef struct { uint32_t *w; size_t n, cap; } CwBuf;
static void cw_push(CwBuf *b, uint32_t v)
{
    if (b->n == b->cap) { b->cap = b->cap ? b->cap * 2 : 65536; b->w = (uint32_t *)realloc(b->w, b->cap * 4); }
    b->w[b->n++] = v;
}
static unsigned cw_rle(CwBuf *b, const uint32_t *px)      /* appends one picture, returns where it starts */
{
    unsigned start = (unsigned)b->n;
    int k = 0;
    while (k < CW_CPIX) {
        int run = 1;
        while (k + run < CW_CPIX && px[k + run] == px[k]) run++;
        if (run >= 3) { cw_push(b, (uint32_t)run); cw_push(b, px[k]); k += run; continue; }
        int lit = k;
        while (lit < CW_CPIX && !(lit + 2 < CW_CPIX && px[lit] == px[lit + 1] && px[lit] == px[lit + 2])) lit++;
        cw_push(b, 0x80000000u | (uint32_t)(lit - k));
        for (; k < lit; k++) cw_push(b, px[k]);
    }
    return start;
}
static void cw_put(short *o, CwPt p, double drop, int mirrored)     /* canvas pixels -> grid units x10 */
{
    double x = mirrored ? CW_CW - p.x : p.x;
    o[0] = (short)lround(x * 10.0 / CW_SS); o[1] = (short)lround((p.y + drop) * 10.0 / CW_SS);
}

static void cw_build(CwCustom *c, CwRig *r)
{
    FrameSet *fs = &c->fs;
    CwBuf buf = { NULL, 0, 0 };
    uint32_t *pic = (uint32_t *)malloc(CW_CPIX * 4), *alt = (uint32_t *)malloc(CW_CPIX * 4), *tmp = (uint32_t *)malloc(CW_CPIX * 4);
    memset(fs, 0, sizeof *fs);
    /* the far end of every limb: the opaque pixel farthest from its joint */
    static const int root[CW_PARTS] = { 0, LJ_NECK, LJ_SH_FAR, LJ_SH_NEAR, LJ_HIP_FAR, LJ_HIP_NEAR };
    for (int l = L_ARM_FAR; l < CW_PARTS; l++) {
        double best = -1; CwPt j = r->joint[root[l]]; r->end[l] = j;
        for (int y = 0; y < CW_CH; y++) for (int x = 0; x < CW_CW; x++) if ((r->part[l][y * CW_CW + x] >> 24) > 110) {
            double d = (x - j.x) * (x - j.x) + (y - j.y) * (y - j.y);
            if (d > best) { best = d; r->end[l].x = x; r->end[l].y = y; }
        }
    }
    int hx0, hy0, hx1, hy1, tx0, ty0, tx1, ty1;
    cw_bbox(r->part[L_HEAD], &hx0, &hy0, &hx1, &hy1);
    cw_bbox(r->part[L_TORSO], &tx0, &ty0, &tx1, &ty1);
    r->end[L_HEAD].x = (hx0 + hx1) / 2.0; r->end[L_HEAD].y = (hy0 + hy1) / 2.0;
    CwPose stand = cw_pose(F_STAND);
    r->drop = 0;
    r->drop = cw_render(r, &stand, pic, tmp);

    for (int f = 0; f < F_COUNT; f++) {
        CwPose p = cw_pose(f);
        double drop = cw_render(r, &p, pic, tmp);
        cw_rim(pic, CW_CW, CW_CH);
        cw_mirror(alt, pic);
        fs->off[0][f] = cw_rle(&buf, pic);
        fs->off[1][f] = cw_rle(&buf, alt);
        CwXf m[CW_PARTS]; CwPt jt[5];
        cw_place(r, &p, m, jt);
        CwPt J[RD_NJOINT];
        J[J_H] = cw_map(&m[L_HEAD], r->end[L_HEAD]); J[J_N] = jt[LJ_NECK];
        J[J_P].x = (jt[LJ_HIP_FAR].x + jt[LJ_HIP_NEAR].x) / 2; J[J_P].y = (jt[LJ_HIP_FAR].y + jt[LJ_HIP_NEAR].y) / 2;
        static const int limb[4] = { L_ARM_FAR, L_ARM_NEAR, L_LEG_FAR, L_LEG_NEAR };
        static const int at[4][2] = { { J_EF, J_WF }, { J_EN, J_WN }, { J_KF, J_AF }, { J_KN, J_AN } };
        static const int from[4] = { LJ_SH_FAR, LJ_SH_NEAR, LJ_HIP_FAR, LJ_HIP_NEAR };
        for (int i = 0; i < 4; i++) {
            CwPt e = cw_map(&m[limb[i]], r->end[limb[i]]), mid = { (e.x + jt[from[i]].x) / 2, (e.y + jt[from[i]].y) / 2 };
            J[at[i][0]] = mid; J[at[i][1]] = e;
        }
        for (int d = 0; d < 2; d++) {
            cw_put(fs->head[d][f], J[J_H], drop, d);
            for (int j = 0; j < RD_NJOINT; j++) cw_put(fs->joint[d][f][j], J[j], drop, d);
        }
    }
    /* ragdoll layers: the falling, sitting and standing poses, part by part */
    static const int base[3] = { F_FALL0, F_SIT, F_STAND };
    for (int s = 0; s < 3; s++) {
        CwPose p = cw_pose(base[s]);
        double drop = cw_render(r, &p, pic, tmp);
        CwXf m[CW_PARTS]; CwPt jt[5];
        cw_place(r, &p, m, jt);
        for (int l = 0; l < CW_PARTS; l++) {
            memset(pic, 0, CW_CPIX * 4);
            cw_stamp(pic, r->part[l], &m[l], drop);
            cw_mirror(alt, pic);
            fs->loff[2 * s][l] = cw_rle(&buf, pic);
            fs->loff[2 * s + 1][l] = cw_rle(&buf, alt);
        }
        for (int d = 0; d < 2; d++) for (int j = 0; j < LJ_COUNT; j++) cw_put(fs->ljoint[2 * s + d][j], jt[j], drop, d);
    }
    int headw = hx1 - hx0, headh = hy1 - hy0, rad = (headw > headh ? headw : headh) * 10 / (2 * CW_SS);
    int half = (tx1 - tx0 > headw ? tx1 - tx0 : headw) / (2 * CW_SS);
    fs->head_r10 = (short)(rad < 60 ? 60 : rad > 350 ? 350 : rad);
    fs->head_top10 = (short)((headh > 0 ? headh : 40) * 10 / (2 * CW_SS) + 20);
    fs->half_w = (short)(half < 10 ? 10 : half > 40 ? 40 : half);
    CwPose hang = cw_pose(F_DANGLE0);
    int gx0, gy0, gx1, gy1;
    cw_render(r, &hang, pic, tmp); cw_bbox(pic, &gx0, &gy0, &gx1, &gy1);
    fs->grab_y10 = (short)(gy0 * 10 / CW_SS + 30);
    fs->acc_r10 = fs->head_r10; fs->acc_top10 = fs->head_top10; fs->acc_eye10 = 10;
    fs->words = (unsigned)buf.n;
    c->words = buf.w;
    free(pic); free(alt); free(tmp);
}

/* ------------------------------------------------------------------ the file */
static void cw_custom_free(int slot)
{
    CwCustom *c = &g_cust[slot];
    free(c->text); free(c->words); free(c->raw);
    for (int i = 0; i < CW_CATS; i++) free((void *)c->list[i]);
    memset(c, 0, sizeof *c);
}
/* a copy of a character file that says persona (one line of text); free it. NULL: not a character file */
static unsigned char *cw_with_persona(const unsigned char *d, size_t n, const char *persona, size_t *len)
{
    if (n < 6 || memcmp(d, "CWC1\n", 5)) return NULL;
    size_t k = strlen(persona), o = 5, at = 5; unsigned char *out = (unsigned char *)malloc(n + k + 16); if (!out) return NULL;
    memcpy(out, d, 5);
    memcpy(out + o, "persona=", 8); o += 8; for (size_t i = 0; i < k; i++) out[o++] = (unsigned char)persona[i] < 32 ? ' ' : persona[i]; out[o++] = '\n';
    while (at < n && d[at] != '\n') {                                  /* the other lines, up to the empty one */
        const unsigned char *nl = (const unsigned char *)memchr(d + at, '\n', n - at); size_t l = nl ? (size_t)(nl - (d + at)) + 1 : n - at;
        if (l < 8 || memcmp(d + at, "persona=", 8)) { memcpy(out + o, d + at, l); o += l; }
        at += l;
    }
    memcpy(out + o, d + at, n - at); *len = o + (n - at); return out;
}
/* returns NULL and fills g_cust[slot], or says what is wrong */
static const char *cw_custom_parse(int slot, const unsigned char *d, size_t n)
{
    if (n < 6 || n > CW_FILE_MAX || memcmp(d, "CWC1\n", 5)) return "this is not a Clockwise character";
    CwCustom c; CwRig r;
    memset(&c, 0, sizeof c); memset(&r, 0, sizeof r); c.size = 100;
    const char *err = NULL;
    const char *s = (const char *)d + 5, *end = (const char *)d + n;
    c.text = (wchar_t *)calloc(n + 1, sizeof(wchar_t));
    size_t used = 0;
    int have_joints = 0;
    for (;;) {
        const char *nl = (const char *)memchr(s, '\n', (size_t)(end - s));
        if (!nl) { err = "the character file is cut short"; goto fail; }
        if (nl == s) { s++; break; }
        const char *eq = (const char *)memchr(s, '=', (size_t)(nl - s));
        if (eq) {
            size_t kl = (size_t)(eq - s);
            const char *v = eq + 1;
            char num[200]; size_t vl = (size_t)(nl - v) < sizeof num - 1 ? (size_t)(nl - v) : sizeof num - 1;
            memcpy(num, v, vl); num[vl] = 0;                    /* the file itself does not end in a 0 */
            if (kl == 4 && !memcmp(s, "name", 4)) {
                wchar_t w[128]; int len = cw_utf8(v, nl - v > 60 ? v + 60 : nl, w);
                if (len > 24) len = 24;
                memcpy(c.name, w, (size_t)len * sizeof(wchar_t)); c.name[len] = 0;
            } else if (kl == 7 && !memcmp(s, "persona", 7)) {
                size_t k = (size_t)(nl - v) < sizeof c.persona - 1 ? (size_t)(nl - v) : sizeof c.persona - 1;
                while (k && k < (size_t)(nl - v) && (v[k] & 0xC0) == 0x80) k--;       /* not in the middle of a letter */
                for (size_t i = 0; i < k; i++) c.persona[i] = (unsigned char)v[i] < 32 ? ' ' : v[i];
                c.persona[k] = 0;
            } else if (kl == 6 && !memcmp(s, "action", 6)) c.action = atoi(num);
            else if (kl == 4 && !memcmp(s, "size", 4)) { c.size = atoi(num); if (c.size <= 0) c.size = 100; if (c.size < 50) c.size = 50; if (c.size > 200) c.size = 200; }
            else if (kl == 6 && !memcmp(s, "joints", 6)) {
                const char *q = num, *stop = num + vl;
                int k = 0;
                for (; k < 10 && q < stop; k++) {
                    double val = atof(q);
                    if (!(val >= 0)) val = 0;       /* (nan too) */
                    if (val > (k & 1 ? CW_CH : CW_CW)) val = k & 1 ? CW_CH : CW_CW;
                    if (k & 1) r.joint[k / 2].y = val; else r.joint[k / 2].x = val;
                    while (q < stop && *q != ',') q++;
                    q++;
                }
                have_joints = k == 10;
            } else for (int cat = 0; cat < CW_CATS; cat++) {
                if (strlen(CW_CAT_KEY[cat]) != kl || memcmp(CW_CAT_KEY[cat], s, kl) || c.list[cat]) continue;
                int count = 1;
                for (const char *q = v; q < nl; q++) count += *q == '\t';
                c.list[cat] = (const wchar_t **)calloc((size_t)count, sizeof(wchar_t *));
                for (const char *a = v; a < nl; ) {
                    const char *b = (const char *)memchr(a, '\t', (size_t)(nl - a));
                    if (!b) b = nl;
                    if (b > a) {
                        const char *cut = b - a > 300 ? a + 300 : b;
                        while (cut < b && cut > a && (*cut & 0xC0) == 0x80) cut--;      /* not in the middle of a letter */
                        c.list[cat][c.count[cat]++] = c.text + used;
                        used += (size_t)cw_utf8(a, cut, c.text + used) + 1;
                    }
                    a = b + 1;
                }
            }
        }
        s = nl + 1;
    }
    if (!c.name[0]) { err = "give the character a name"; goto fail; }
    if (!have_joints) { err = "the joints are missing"; goto fail; }
    for (int i = 0; i < CW_CATS; i++) if (!c.count[i] && !(i == CW_CATS - 1 && !c.action)) { err = "every kind of line needs at least one entry"; goto fail; }
    for (int l = 0; l < CW_PARTS; l++) {
        const unsigned char *q = (const unsigned char *)s;
        if (end - s < 4) { err = "a body part is missing"; goto fail; }
        unsigned long zl = q[0] | ((unsigned long)q[1] << 8) | ((unsigned long)q[2] << 16) | ((unsigned long)q[3] << 24);
        if (zl > (unsigned long)(end - s - 4)) { err = "a body part is cut short"; goto fail; }
        unsigned long dl = CW_CPIX * 4, sl = zl;
        unsigned char *rgba = (unsigned char *)malloc(dl);
        if (puff(rgba, &dl, q + 4, &sl) != 0 || dl != (unsigned long)CW_CPIX * 4) { free(rgba); err = "a body part is damaged"; goto fail; }
        r.part[l] = (uint32_t *)malloc(CW_CPIX * 4);
        int any = 0;
        for (int i = 0; i < CW_CPIX; i++) {
            unsigned A = rgba[4 * i + 3], R = rgba[4 * i] * A / 255, G = rgba[4 * i + 1] * A / 255, B = rgba[4 * i + 2] * A / 255;
            r.part[l][i] = (A << 24) | (R << 16) | (G << 8) | B;
            any |= A > 110;
        }
        free(rgba);
        if (!any && (l == L_TORSO || l == L_HEAD)) { err = "the body and head cannot be empty"; goto fail; }
        s += 4 + zl;
    }
    cw_build(&c, &r);
    c.used = 1;
    c.raw = (unsigned char *)malloc(n); memcpy(c.raw, d, n); c.raw_len = n;
    cw_custom_free(slot);
    g_cust[slot] = c;
    for (int l = 0; l < CW_PARTS; l++) free(r.part[l]);
    return NULL;
fail:
    for (int l = 0; l < CW_PARTS; l++) free(r.part[l]);
    free(c.text);
    for (int i = 0; i < CW_CATS; i++) free((void *)c.list[i]);
    return err;
}

static unsigned char *cw_custom_read(int slot, size_t *len)
{
    char path[1024];
    if (!plat_custom_file(slot, path, (int)sizeof path)) return NULL;
    FILE *f = plat_fopen(path, "rb");
    if (!f) return NULL;
    unsigned char *d = (unsigned char *)malloc(CW_FILE_MAX + 1);
    size_t n = fread(d, 1, CW_FILE_MAX + 1, f);
    fclose(f);
    if (!n || n > CW_FILE_MAX) { free(d); return NULL; }
    *len = n;
    return d;
}
static int cw_custom_write(int slot, const unsigned char *d, size_t n)      /* 0 = could not */
{
    char path[1024];
    if (!plat_custom_file(slot, path, (int)sizeof path)) return 1;           /* this front end keeps them itself */
    FILE *f = plat_fopen(path, "wb");
    if (!f) return 0;
    int ok = fwrite(d, 1, n, f) == n;
    return fclose(f) == 0 && ok;
}
static void cw_custom_remove(int slot)
{
    char path[1024];
    if (plat_custom_file(slot, path, (int)sizeof path)) { FILE *f = plat_fopen(path, "wb"); if (f) fclose(f); }   /* empty = none */
}
