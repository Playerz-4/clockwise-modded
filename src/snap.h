/* Screenshots a friend takes when asked to: a PNG, packed small enough, written into the user's pictures. Nothing is sent anywhere. Included by ai.h. */
#pragma once
typedef struct { unsigned char *d; size_t n, cap; uint32_t acc; int bits; } PngOut;
static void png_byte(PngOut *o, int b) { if (o->n == o->cap) { o->cap = o->cap * 2 + 65536; o->d = (unsigned char *)realloc(o->d, o->cap); } o->d[o->n++] = (unsigned char)b; }
static void png_bits(PngOut *o, unsigned v, int n) { o->acc |= (uint32_t)v << o->bits; o->bits += n; while (o->bits >= 8) { png_byte(o, (int)(o->acc & 255)); o->acc >>= 8; o->bits -= 8; } }
static void png_code(PngOut *o, unsigned v, int n) { unsigned r = 0; for (int i = 0; i < n; i++) r |= (v >> i & 1) << (n - 1 - i); png_bits(o, r, n); }      /* (codes go the other way round) */
static void png_lit(PngOut *o, int s)                    /* the fixed codes of deflate */
{
    if (s < 144) png_code(o, 0x30 + (unsigned)s, 8); else if (s < 256) png_code(o, 0x190 + (unsigned)s - 144, 9); else if (s < 280) png_code(o, (unsigned)s - 256, 7); else png_code(o, 0xC0 + (unsigned)s - 280, 8);
}
static void png_deflate(PngOut *o, const unsigned char *s, size_t n)
{
    static const unsigned short LB[] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258 }, DB[] = { 1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577 };
    static const unsigned char LE[] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 };
    size_t *head = (size_t *)calloc(65536, sizeof *head);                 /* where these four bytes were seen last, + 1 */
    png_byte(o, 0x78); png_byte(o, 0x01); png_bits(o, 1, 1); png_bits(o, 1, 2);
    for (size_t i = 0; i < n; ) {
        size_t len = 0, at = 0;
        if (i + 4 <= n) {
            uint32_t v; memcpy(&v, s + i, 4); size_t *h = &head[(v * 2654435761u) >> 16];
            if (*h && i - (*h - 1) <= 32768) { at = *h - 1; while (len < 258 && i + len < n && s[at + len] == s[i + len]) len++; }
            *h = i + 1;
        }
        if (len < 4) { png_lit(o, s[i++]); continue; }
        int l = 28; while (LB[l] > len) l--;
        int d = 29; size_t back = i - at; while (DB[d] > back) d--;
        png_lit(o, 257 + l); png_bits(o, (unsigned)(len - LB[l]), LE[l]);
        png_code(o, (unsigned)d, 5); png_bits(o, (unsigned)(back - DB[d]), d < 2 ? 0 : d / 2 - 1);
        i += len;
    }
    png_lit(o, 256); if (o->bits) png_bits(o, 0, 8 - o->bits);
    unsigned a = 1, b = 0; for (size_t i = 0; i < n; i++) { a = (a + s[i]) % 65521; b = (b + a) % 65521; }
    png_byte(o, b >> 8); png_byte(o, b & 255); png_byte(o, a >> 8); png_byte(o, a & 255);
    free(head);
}
static void png_u32(PngOut *o, uint32_t v) { for (int i = 24; i >= 0; i -= 8) png_byte(o, v >> i & 255); }
static void png_chunk(PngOut *o, const char *name, const unsigned char *d, size_t n)
{
    png_u32(o, (uint32_t)n); size_t from = o->n;
    for (int i = 0; i < 4; i++) png_byte(o, name[i]);
    for (size_t i = 0; i < n; i++) png_byte(o, d[i]);
    uint32_t c = ~0u; for (size_t i = from; i < o->n; i++) { c ^= o->d[i]; for (int k = 0; k < 8; k++) c = c >> 1 ^ (0xEDB88320u & (0u - (c & 1))); }
    png_u32(o, ~c);
}
/* w x h points at (x,y) of a picture that is pw wide; px: 0x..RRGGBB */
static unsigned char *png_write(const uint32_t *px, int pw, int x, int y, int w, int h, size_t *n)
{
    PngOut o, z; memset(&o, 0, sizeof o); memset(&z, 0, sizeof z);
    size_t row = (size_t)w * 3 + 1; unsigned char *raw = (unsigned char *)malloc(row * (size_t)h);
    for (int j = 0; j < h; j++) {
        unsigned char *r = raw + row * (size_t)j; const uint32_t *q = px + (size_t)(y + j) * pw + x; *r++ = 0;
        for (int i = 0; i < w; i++) { *r++ = (unsigned char)(q[i] >> 16); *r++ = (unsigned char)(q[i] >> 8); *r++ = (unsigned char)q[i]; }
    }
    png_deflate(&z, raw, row * (size_t)h); free(raw);
    static const unsigned char SIG[] = { 0x89, 'P', 'N', 'G', 13, 10, 26, 10 }; for (int i = 0; i < 8; i++) png_byte(&o, SIG[i]);
    unsigned char hd[13] = { (unsigned char)(w >> 24), (unsigned char)(w >> 16), (unsigned char)(w >> 8), (unsigned char)w, (unsigned char)(h >> 24), (unsigned char)(h >> 16), (unsigned char)(h >> 8), (unsigned char)h, 8, 2, 0, 0, 0 };
    png_chunk(&o, "IHDR", hd, 13); png_chunk(&o, "IDAT", z.d, z.n); png_chunk(&o, "IEND", hd, 0); free(z.d);
    *n = o.n; return o.d;
}
/* into this folder (which is there already); never over another file */
static int png_put(const char *path, const unsigned char *d, size_t n)
{
    FILE *f = plat_fopen(path, "rb"); if (f) { fclose(f); return 0; }
    f = plat_fopen(path, "wb"); if (!f) return 0;
    int ok = fwrite(d, 1, n, f) == n; if (fclose(f)) ok = 0;
    return ok;
}
