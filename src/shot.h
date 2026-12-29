/* A picture of the screen for Pet AI: made smaller, written as a JPEG and in base64, all in memory (it is never saved). Included by ai.h. */
#pragma once
#define SHOT_MAX 1280                                    /* the longer side of what is sent */
typedef struct { unsigned char *d; size_t n, cap; unsigned long acc; int bits; } JpgOut;
static void jpg_byte(JpgOut *o, int b) { if (o->n == o->cap) { o->cap = o->cap * 2 + 65536; o->d = (unsigned char *)realloc(o->d, o->cap); } o->d[o->n++] = (unsigned char)b; }
static void jpg_put(JpgOut *o, unsigned v, int n)
{
    o->acc = (o->acc << n | (v & ((1u << n) - 1))) & 0xffffffffUL; o->bits += n;
    while (o->bits >= 8) { int b = (int)(o->acc >> (o->bits - 8) & 255); jpg_byte(o, b); if (b == 255) jpg_byte(o, 0); o->bits -= 8; }
}
static const unsigned char JPG_ZZ[64] = { 0,1,8,16,9,2,3,10,17,24,32,25,18,11,4,5,12,19,26,33,40,48,41,34,27,20,13,6,7,14,21,28,35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51,58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63 };
/* the usual tables of the standard: quantisation, and the codes for brightness (used for the colours too, which costs a few bytes and saves two tables) */
static const unsigned char JPG_Q[64] = { 16,11,10,16,24,40,51,61,12,12,14,19,26,58,60,55,14,13,16,24,40,57,69,56,14,17,22,29,51,87,80,62,18,22,37,56,68,109,103,77,24,35,55,64,81,104,113,92,49,64,78,87,103,121,120,101,72,92,95,98,112,100,103,99 };
static const unsigned char JPG_DCN[16] = { 0,1,5,1,1,1,1,1,1,0,0,0,0,0,0,0 }, JPG_DCV[12] = { 0,1,2,3,4,5,6,7,8,9,10,11 };
static const unsigned char JPG_ACN[16] = { 0,2,1,3,3,2,4,3,5,5,4,4,0,0,1,0x7d };
static const unsigned char JPG_ACV[162] = {
    0x01,0x02,0x03,0x00,0x04,0x11,0x05,0x12,0x21,0x31,0x41,0x06,0x13,0x51,0x61,0x07,0x22,0x71,0x14,0x32,0x81,0x91,0xa1,0x08,0x23,0x42,0xb1,0xc1,0x15,0x52,0xd1,0xf0,0x24,0x33,0x62,0x72,0x82,
    0x09,0x0a,0x16,0x17,0x18,0x19,0x1a,0x25,0x26,0x27,0x28,0x29,0x2a,0x34,0x35,0x36,0x37,0x38,0x39,0x3a,0x43,0x44,0x45,0x46,0x47,0x48,0x49,0x4a,0x53,0x54,0x55,0x56,0x57,0x58,0x59,0x5a,0x63,
    0x64,0x65,0x66,0x67,0x68,0x69,0x6a,0x73,0x74,0x75,0x76,0x77,0x78,0x79,0x7a,0x83,0x84,0x85,0x86,0x87,0x88,0x89,0x8a,0x92,0x93,0x94,0x95,0x96,0x97,0x98,0x99,0x9a,0xa2,0xa3,0xa4,0xa5,0xa6,
    0xa7,0xa8,0xa9,0xaa,0xb2,0xb3,0xb4,0xb5,0xb6,0xb7,0xb8,0xb9,0xba,0xc2,0xc3,0xc4,0xc5,0xc6,0xc7,0xc8,0xc9,0xca,0xd2,0xd3,0xd4,0xd5,0xd6,0xd7,0xd8,0xd9,0xda,0xe1,0xe2,0xe3,0xe4,0xe5,0xe6,
    0xe7,0xe8,0xe9,0xea,0xf1,0xf2,0xf3,0xf4,0xf5,0xf6,0xf7,0xf8,0xf9,0xfa };
static void jpg_codes(const unsigned char *n, const unsigned char *v, unsigned short *code, unsigned char *len)
{
    int c = 0, k = 0;
    for (int l = 0; l < 16; l++, c <<= 1) for (int i = 0; i < n[l]; i++, k++) { code[v[k]] = (unsigned short)c++; len[v[k]] = (unsigned char)(l + 1); }
}
static void jpg_table(JpgOut *o, int id, const unsigned char *n, const unsigned char *v, int nv) { jpg_byte(o, id); for (int i = 0; i < 16; i++) jpg_byte(o, n[i]); for (int i = 0; i < nv; i++) jpg_byte(o, v[i]); }
/* px: 0x..RRGGBB */
static unsigned char *jpg_write(const uint32_t *px, int w, int h, size_t *n)
{
    JpgOut o = { NULL, 0, 0, 0, 0 }; unsigned char q[64]; float cs[8][8]; int dc[3] = { 0, 0, 0 };
    unsigned short dcode[256], acode[256]; unsigned char dlen[256] = { 0 }, alen[256] = { 0 };
    jpg_codes(JPG_DCN, JPG_DCV, dcode, dlen); jpg_codes(JPG_ACN, JPG_ACV, acode, alen);
    for (int i = 0; i < 64; i++) { int v = (JPG_Q[i] * 50 + 50) / 100; q[i] = (unsigned char)(v < 1 ? 1 : v); }      /* quality 75: small letters stay readable */
    for (int u = 0; u < 8; u++) for (int x = 0; x < 8; x++) cs[u][x] = (float)(cos((2 * x + 1) * u * M_PI / 16) * (u ? 0.5 : 0.35355339));
    static const unsigned char HEAD[] = { 0xff,0xd8,0xff,0xe0,0,16,'J','F','I','F',0,1,1,0,0,1,0,1,0,0,0xff,0xdb,0,67,0 };
    for (size_t i = 0; i < sizeof HEAD; i++) jpg_byte(&o, HEAD[i]);
    for (int i = 0; i < 64; i++) jpg_byte(&o, q[JPG_ZZ[i]]);
    const unsigned char sof[] = { 0xff,0xc0,0,17,8,(unsigned char)(h >> 8),(unsigned char)h,(unsigned char)(w >> 8),(unsigned char)w,3,1,0x11,0,2,0x11,0,3,0x11,0,0xff,0xc4,0,31 };
    for (size_t i = 0; i < sizeof sof; i++) jpg_byte(&o, sof[i]);
    jpg_table(&o, 0x00, JPG_DCN, JPG_DCV, 12); jpg_byte(&o, 0xff); jpg_byte(&o, 0xc4); jpg_byte(&o, 0); jpg_byte(&o, 181); jpg_table(&o, 0x10, JPG_ACN, JPG_ACV, 162);
    static const unsigned char SOS[] = { 0xff,0xda,0,12,3,1,0,2,0,3,0,0,63,0 };
    for (size_t i = 0; i < sizeof SOS; i++) jpg_byte(&o, SOS[i]);
    for (int by = 0; by < h; by += 8) for (int bx = 0; bx < w; bx += 8) for (int c = 0; c < 3; c++) {
        float s[8][8], t[8][8]; int z[64];
        for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
            uint32_t p = px[(size_t)(by + y < h ? by + y : h - 1) * w + (bx + x < w ? bx + x : w - 1)];
            float r = (float)(p >> 16 & 255), g = (float)(p >> 8 & 255), b = (float)(p & 255);
            s[y][x] = c == 0 ? 0.299f * r + 0.587f * g + 0.114f * b - 128 : c == 1 ? -0.168736f * r - 0.331264f * g + 0.5f * b : 0.5f * r - 0.418688f * g - 0.081312f * b;
        }
        for (int y = 0; y < 8; y++) for (int u = 0; u < 8; u++) { float a = 0; for (int x = 0; x < 8; x++) a += s[y][x] * cs[u][x]; t[y][u] = a; }
        for (int v = 0; v < 8; v++) for (int u = 0; u < 8; u++) { float a = 0; for (int y = 0; y < 8; y++) a += t[y][u] * cs[v][y]; z[v * 8 + u] = (int)lrintf(a / q[v * 8 + u]); }
        for (int i = 0, run = 0; i < 64; i++) {
            int v = z[JPG_ZZ[i]];
            if (!i) { int d = v - dc[c]; dc[c] = v; v = d; }
            else if (!v) { if (i == 63) jpg_put(&o, acode[0], alen[0]); run++; continue; }
            while (run > 15) { jpg_put(&o, acode[0xf0], alen[0xf0]); run -= 16; }
            int a = v < 0 ? -v : v, l = 0; while (a >> l) l++;
            if (i) jpg_put(&o, acode[run << 4 | l], alen[run << 4 | l]); else jpg_put(&o, dcode[l], dlen[l]);
            if (l) jpg_put(&o, (unsigned)(v < 0 ? v - 1 : v), l);
            run = 0;
        }
    }
    jpg_put(&o, 0x7f, 7); jpg_byte(&o, 0xff); jpg_byte(&o, 0xd9);
    *n = o.n; return o.d;
}
static char *b64(const unsigned char *d, size_t n)
{
    static const char C[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    char *o = (char *)malloc(n / 3 * 4 + 8), *p = o;
    for (size_t i = 0; i < n; i += 3) {
        unsigned v = (unsigned)d[i] << 16 | (i + 1 < n ? d[i + 1] << 8 : 0) | (i + 2 < n ? d[i + 2] : 0);
        *p++ = C[v >> 18]; *p++ = C[v >> 12 & 63]; *p++ = i + 1 < n ? C[v >> 6 & 63] : '='; *p++ = i + 2 < n ? C[v & 63] : '=';
    }
    *p = 0; return o;
}
/* every pixel is the average of what it covers */
static uint32_t *shot_small(const uint32_t *px, int w, int h, int W, int H)
{
    uint32_t *o = (uint32_t *)malloc((size_t)W * H * 4);
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        int x0 = (int)((long long)x * w / W), x1 = (int)((long long)(x + 1) * w / W), y0 = (int)((long long)y * h / H), y1 = (int)((long long)(y + 1) * h / H); unsigned r = 0, g = 0, b = 0, n = 0;
        if (x1 <= x0) x1 = x0 + 1; if (y1 <= y0) y1 = y0 + 1;
        for (int j = y0; j < y1; j++) for (int i = x0; i < x1; i++, n++) { uint32_t p = px[(size_t)j * w + i]; r += p >> 16 & 255; g += p >> 8 & 255; b += p & 255; }
        o[(size_t)y * W + x] = (r / n) << 16 | (g / n) << 8 | b / n;
    }
    return o;
}
