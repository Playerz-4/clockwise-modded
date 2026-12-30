/* What a mod may consist of besides its code: a folder or a .zip of it, with a manifest.json and pictures (PNG). Included by mods.h.
 * A zip is never unpacked to the disk: its files are looked up in memory, so there are no paths in it that could lead anywhere. */
#define MOD_ZIP (32u << 20)             /* the biggest zip */
#define MOD_IMGS 64
#ifdef __ANDROID__
#define MOD_IMG_MEM (48u << 20)         /* the pictures of one mod that are in memory at the same time */
#else
#define MOD_IMG_MEM (96u << 20)
#endif
typedef struct { char name[120]; int w, h, n, lo, bad; unsigned used, tried; uint32_t *px[12]; } ModImg;    /* n = 0: not in memory just now; lo: the first px there is; px[1] is half as big, px[2] a quarter...; premultiplied */
static unsigned zu16(const unsigned char *p) { return p[0] | (unsigned)p[1] << 8; }
static unsigned zu32(const unsigned char *p) { return zu16(p) | zu16(p + 2) << 16; }
static unsigned be32(const unsigned char *p) { return (unsigned)p[0] << 24 | (unsigned)p[1] << 16 | (unsigned)p[2] << 8 | p[3]; }
static int same_name(const char *a, const char *b) { for (; *a || *b; a++, b++) if ((*a >= 'A' && *a <= 'Z' ? *a + 32 : *a) != (*b >= 'A' && *b <= 'Z' ? *b + 32 : *b)) return 0; return 1; }

/* the i-th file of a zip: its name with / between folders. 0 = there is no such, -1 = not one we can use */
static int zip_entry(const unsigned char *z, size_t n, unsigned i, char name[256], unsigned at[4])
{
    static const unsigned char *lz; static size_t ln; static unsigned li, lp, lcount;       /* where the last question got to */
    if (i == 0 || z != lz || n != ln || i != li + 1) {
        size_t e = n; int found = 0; lz = NULL; if (n < 22) return 0;
        for (e = n - 22; ; e--) { if (zu32(z + e) == 0x06054b50u) { found = 1; break; } if (!e || n - e > 66000) break; }
        if (!found) return 0;
        lcount = zu16(z + e + 10); lp = zu32(z + e + 16); lz = z; ln = n; li = 0;
        for (unsigned k = 0; k < i; k++) { if ((size_t)lp + 46 > n) return 0; lp += 46 + zu16(z + lp + 28) + zu16(z + lp + 30) + zu16(z + lp + 32); }
    } else { if ((size_t)lp + 46 > n) return 0; lp += 46 + zu16(z + lp + 28) + zu16(z + lp + 30) + zu16(z + lp + 32); }
    li = i; if (i >= lcount || lp > n || n - lp < 46 || zu32(z + lp) != 0x02014b50u) return 0;
    const unsigned char *c = z + lp; unsigned l = zu16(c + 28);
    if (n - lp - 46 < l || !l || l > 250 || c[46 + l - 1] == '/' || zu16(c + 8) & 1) return -1;       /* too long, a folder, or with a password */
    for (unsigned k = 0; k < l; k++) { name[k] = (char)(c[46 + k] == '\\' ? '/' : c[46 + k]); if (!name[k]) return -1; }
    name[l] = 0; at[0] = zu32(c + 42); at[1] = zu32(c + 20); at[2] = zu32(c + 24); at[3] = zu16(c + 10);
    return 1;
}
/* mymod.zip may hold main.lua itself, or the folder mymod with main.lua in it: which folder is it? 0 = there is no main.lua */
static int zip_home(const unsigned char *z, size_t n, char home[256])
{
    char name[256]; unsigned at[4]; int best = 99, r;
    for (unsigned i = 0; (r = zip_entry(z, n, i, name, at)) != 0; i++) {
        if (r < 0 || !strncmp(name, "__MACOSX/", 9)) continue;
        char *f = strrchr(name, '/'); f = f ? f + 1 : name; if (!same_name(f, "main.lua")) continue;
        int d = 0; for (char *c = name; *c; c++) d += *c == '/';
        if (d < best) { best = d; *f = 0; snprintf(home, 256, "%s", name); }
    }
    return best < 99;
}
static char *zip_file(const unsigned char *z, size_t n, const char *home, const char *rel, size_t most, size_t *len)
{
    char name[256], want[400]; unsigned at[4]; int r; snprintf(want, sizeof want, "%s%s", home, rel);
    for (unsigned i = 0; (r = zip_entry(z, n, i, name, at)) != 0; i++) {
        if (r < 0 || !same_name(name, want)) continue;
        size_t p = at[0]; if (p > n || n - p < 30 || zu32(z + p) != 0x04034b50u) return NULL;
        p += 30 + zu16(z + p + 26) + zu16(z + p + 28); if (p > n || n - p < at[1] || at[2] >= most) return NULL;
        char *o = (char *)malloc((size_t)at[2] + 1); if (!o) return NULL;
        unsigned long dl = at[2], sl = at[1]; int ok = at[3] == 0 ? at[1] == at[2] : at[3] == 8;
        if (ok && at[3] == 0) memcpy(o, z + p, at[2]); else if (ok && at[2]) ok = puff((unsigned char *)o, &dl, z + p, &sl) == 0 && dl == at[2];
        if (!ok) { free(o); return NULL; }
        o[at[2]] = 0; *len = at[2]; return o;
    }
    return NULL;
}
/* a file of a mod: letters, digits, spaces and -_.() with / between folders, and no way out of its own folder */
static int mod_rel(const char *n)
{
    size_t k = strlen(n); if (!k || k > 110 || n[0] == '/' || n[k - 1] == '/') return 0;
    for (size_t i = 0; i < k; i++) { char c = n[i]; if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || (c && strchr(" -_.()/", c)))) return 0; if ((!i || n[i - 1] == '/') && (c == '.' || c == '/')) return 0; }
    return 1;
}

/* ---- PNG: 1 to 8 bits a colour (or 16, of which the upper 8 count), not interlaced. Returns premultiplied pixels, or NULL and why */
static uint32_t *png_read(const unsigned char *d, size_t n, int *ow, int *oh, const char **why)
{
    static const unsigned char SIG[8] = { 137, 80, 78, 71, 13, 10, 26, 10 }; unsigned char pal[256][4]; unsigned key[3] = { 0, 0, 0 }; int npal = 0, keyed = 0, w = 0, h = 0, bits = 0, type = 0;
    *why = "is not a PNG picture"; if (n < 33 || memcmp(d, SIG, 8)) return NULL;
    memset(pal, 255, sizeof pal); *why = "is damaged";
    unsigned char *z = (unsigned char *)malloc(n), *raw = NULL; size_t zn = 0; uint32_t *px = NULL; if (!z) return NULL;
    for (size_t p = 8; n - p >= 12; ) {
        unsigned l = be32(d + p); const unsigned char *t = d + p + 4, *c = d + p + 8; if (l > n - p - 12) break;
        if (!memcmp(t, "IHDR", 4) && l >= 13) {
            unsigned a = be32(c), b = be32(c + 4); bits = c[8]; type = c[9];
            if (!a || !b || a > 2048 || b > 2048) { *why = "is too big (2048 x 2048 at most)"; goto out; }
            if (c[12]) { *why = "is saved interlaced. Save it without that"; goto out; }
            if (!(type == 0 || type == 3 ? bits == 1 || bits == 2 || bits == 4 || bits == 8 || (bits == 16 && !type) : (type == 2 || type == 4 || type == 6) && (bits == 8 || bits == 16))) goto out;
            w = (int)a; h = (int)b;
        } else if (!memcmp(t, "PLTE", 4)) { npal = (int)(l / 3 > 256 ? 256 : l / 3); for (int i = 0; i < npal; i++) memcpy(pal[i], c + i * 3, 3); }
        else if (!memcmp(t, "tRNS", 4)) { if (type == 3) for (unsigned i = 0; i < l && i < 256; i++) pal[i][3] = c[i]; else if (l >= (type == 2 ? 6u : 2u) && (type == 0 || type == 2)) { keyed = 1; for (int i = 0; i < (type == 2 ? 3 : 1); i++) key[i] = c[i * 2] * 256u + c[i * 2 + 1]; } }
        else if (!memcmp(t, "IDAT", 4)) { memcpy(z + zn, c, l); zn += l; }
        else if (!memcmp(t, "IEND", 4)) break;
        p += 12 + (size_t)l;
    }
    if (!w || zn < 7) goto out;
    { int ch = type == 2 ? 3 : type == 4 ? 2 : type == 6 ? 4 : 1; size_t row = ((size_t)w * ch * bits + 7) / 8, bpp = (size_t)(ch * bits + 7) / 8; unsigned long rl = (unsigned long)((row + 1) * h), sl = (unsigned long)(zn - 2), want = rl;
      raw = (unsigned char *)malloc(rl); px = (uint32_t *)malloc((size_t)w * h * 4); if (!raw || !px) goto bad;
      if (puff(raw, &rl, z + 2, &sl) != 0 || rl != want) goto bad;
      for (int y = 0; y < h; y++) {
          unsigned char *r = raw + (row + 1) * y, f = *r++, *up = y ? r - (row + 1) : NULL; if (f > 4) goto bad;
          for (size_t i = 0; i < row; i++) {
              int a = i >= bpp ? r[i - bpp] : 0, b = up ? up[i] : 0, c = up && i >= bpp ? up[i - bpp] : 0, q = 0;
              if (f == 1) q = a; else if (f == 2) q = b; else if (f == 3) q = (a + b) / 2;
              else if (f == 4) { int g = a + b - c, pa = abs(g - a), pb = abs(g - b), pc = abs(g - c); q = pa <= pb && pa <= pc ? a : pb <= pc ? b : c; }
              r[i] = (unsigned char)(r[i] + q);
          }
          for (int x = 0; x < w; x++) {
              unsigned v[4] = { 0, 0, 0, 255 }, s[4] = { 0, 0, 0, 0 };
              if (bits < 8) s[0] = r[(size_t)x * bits / 8] >> (8 - bits - x * bits % 8) & ((1u << bits) - 1);
              else for (int k = 0; k < ch; k++) s[k] = bits == 16 ? r[((size_t)x * ch + k) * 2] * 256u + r[((size_t)x * ch + k) * 2 + 1] : r[(size_t)x * ch + k];
              int hit = keyed && s[0] == key[0] && (type == 0 || (s[1] == key[1] && s[2] == key[2]));
              if (type == 3) { for (int k = 0; k < 4; k++) v[k] = pal[s[0]][k]; }
              else { for (int k = 0; k < ch; k++) s[k] = bits == 16 ? s[k] >> 8 : bits == 8 ? s[k] : s[k] * 255 / ((1u << bits) - 1);
                  if (type == 0 || type == 4) { v[0] = v[1] = v[2] = s[0]; if (type == 4) v[3] = s[1]; } else { v[0] = s[0]; v[1] = s[1]; v[2] = s[2]; if (type == 6) v[3] = s[3]; } }
              if (hit) v[3] = 0;
              px[(size_t)y * w + x] = v[3] << 24 | (v[0] * v[3] + 127) / 255 << 16 | (v[1] * v[3] + 127) / 255 << 8 | (v[2] * v[3] + 127) / 255;
          }
      }
      *ow = w; *oh = h; *why = NULL; goto out; }
bad: free(px); px = NULL;
out: free(z); free(raw); return px;
}
static void img_free(ModImg *m) { for (int i = 0; i < m->n; i++) { free(m->px[i]); m->px[i] = NULL; } m->n = m->lo = 0; }
static void img_halves(ModImg *m)       /* the smaller ones, so that a big picture does not flicker when it is drawn small */
{
    for (int w = m->w, h = m->h; m->n < 12 && w > 1 && h > 1; w /= 2, h /= 2) {
        const uint32_t *a = m->px[m->n - 1]; int W = w / 2, H = h / 2; uint32_t *b = (uint32_t *)malloc((size_t)W * H * 4); if (!b) return;
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { const uint32_t *q = a + (size_t)y * 2 * w + x * 2; uint32_t o = 0; for (int k = 0; k < 32; k += 8) o |= ((q[0] >> k & 255) + (q[1] >> k & 255) + (q[w] >> k & 255) + (q[w + 1] >> k & 255) + 2) / 4 << k; b[(size_t)y * W + x] = o; }
        m->px[m->n++] = b;
    }
}
static uint32_t px_mix(uint32_t a, uint32_t b, unsigned t) { uint32_t o = 0; for (int k = 0; k < 32; k += 8) o |= ((a >> k & 255) * (256 - t) + (b >> k & 255) * t) >> 8 << k; return o; }
/* cell (cx, cy) of a picture with cols x rows of them; its middle at (x, y), H high and W wide in the pet's units, turned by deg against the clock */
static void pic_image(Pic *c, const ModImg *m, int cols, int rows, int cell, double x, double y, double W, double H, double deg, int flip, double alpha)
{
    double cw = (double)m->w / cols, chh = (double)m->h / rows, dw = W * c->s, dh = H * c->s; if (!m->n || dw < 0.5 || dh < 0.5 || alpha <= 0) return;
    int lv = m->lo, near_ = dh >= chh * 1.5; while (lv + 1 < m->n && chh / (1 << (lv + 1)) >= dh && cw / (1 << (lv + 1)) >= dw) lv++;
    int lw = m->w >> lv, lh = m->h >> lv; const uint32_t *px = m->px[lv]; double fx = (double)lw / cols, fy = (double)lh / rows, ux = cell % cols * fx, uy = cell / cols * fy;
    int x0 = (int)ux, y0 = (int)uy, x1 = (int)(ux + fx) - 1, y1 = (int)(uy + fy) - 1; if (x1 < x0) x1 = x0; if (y1 < y0) y1 = y0; if (x1 >= lw) x1 = lw - 1; if (y1 >= lh) y1 = lh - 1; if (x0 > x1) x0 = x1; if (y0 > y1) y0 = y1;
    int back = flip ? -c->dir : c->dir; double mx = c->ox + c->dir * x * c->s, my = c->oy - y * c->s, a = -deg * M_PI / 180 * c->dir, co = cos(a), si = sin(a), ex = (fabs(dw * co) + fabs(dh * si)) / 2, ey = (fabs(dw * si) + fabs(dh * co)) / 2;
    int X0 = (int)floor(mx - ex), X1 = (int)ceil(mx + ex), Y0 = (int)floor(my - ey), Y1 = (int)ceil(my + ey);
    if (X0 < 0 || Y0 < 0) out_of(X0, Y0, c->w, c->h); if (X1 > c->w || Y1 > c->h) out_of(X1 - 1, Y1 - 1, c->w, c->h);
    if (X0 < 0) X0 = 0; if (Y0 < 0) Y0 = 0; if (X1 > c->w) X1 = c->w; if (Y1 > c->h) Y1 = c->h; unsigned al = alpha >= 1 ? 256 : (unsigned)(alpha * 256);
    for (int j = Y0; j < Y1; j++) for (int i = X0; i < X1; i++) {
        double q = i + 0.5 - mx, r = j + 0.5 - my, u = (q * co + r * si) / dw * back + 0.5, v = (-q * si + r * co) / dh + 0.5; if (u < 0 || v < 0 || u >= 1 || v >= 1) continue;
        uint32_t s; u = ux + u * fx; v = uy + v * fy;
        if (near_) { int p = (int)u, o = (int)v; p = p < x0 ? x0 : p > x1 ? x1 : p; o = o < y0 ? y0 : o > y1 ? y1 : o; s = px[(size_t)o * lw + p]; }
        else { u -= 0.5; v -= 0.5; int p = (int)floor(u), o = (int)floor(v), p1 = p + 1, o1 = o + 1; unsigned tu = (unsigned)((u - p) * 256), tv = (unsigned)((v - o) * 256);
            p = p < x0 ? x0 : p > x1 ? x1 : p; o = o < y0 ? y0 : o > y1 ? y1 : o; p1 = p1 < x0 ? x0 : p1 > x1 ? x1 : p1; o1 = o1 < y0 ? y0 : o1 > y1 ? y1 : o1;
            s = px_mix(px_mix(px[(size_t)o * lw + p], px[(size_t)o * lw + p1], tu), px_mix(px[(size_t)o1 * lw + p], px[(size_t)o1 * lw + p1], tu), tv); }
        if (al < 256) s = px_mix(0, s, al);
        unsigned k = s >> 24; if (!k) continue;
        uint32_t *d = &c->px[(size_t)j * c->w + i], o = 0; for (int b = 0; b < 32; b += 8) { unsigned e = (s >> b & 255) + (*d >> b & 255) * (255 - k) / 255; o |= (e > 255 ? 255 : e) << b; } *d = o;
    }
}
