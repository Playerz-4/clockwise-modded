/* The part of Apple's drawing library (Core Graphics) that tools/*_render.m use, on top of Cairo, so characters can be
   drawn on Linux too. On a Mac the real <Cocoa/Cocoa.h> is used and this file is not. See tools/render.sh. */
#pragma once
#include <cairo.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef double CGFloat;
typedef struct { double x, y; } CGPoint;
typedef struct { double width, height; } CGSize;
typedef struct { CGPoint origin; CGSize size; } CGRect;
typedef struct { double a, b, c, d, tx, ty; } CGAffineTransform;
static inline CGRect CGRectMake(double x, double y, double w, double h) { CGRect r = { { x, y }, { w, h } }; return r; }
static inline CGAffineTransform CGAffineTransformMake(double a, double b, double c, double d, double tx, double ty) { CGAffineTransform t = { a, b, c, d, tx, ty }; return t; }

/* what a context remembers besides Cairo's own state: fill colour, line colour and alpha, saved and restored with it */
typedef struct { double fill[4], line[4], alpha; } CGInk;
typedef struct { cairo_t *cr; cairo_surface_t *s; CGInk ink[64]; int depth; } CGContext, *CGContextRef;
typedef cairo_surface_t *CGImageRef;
typedef void *CGColorSpaceRef;
typedef struct { const void *px; } CGDataProvider, *CGDataProviderRef;
/* a path that belongs to no context: 'M' x y, 'L' x y, 'C' x1 y1 x2 y2 x3 y3, 'Z' */
typedef struct { char op; double p[6]; } CGPathStep;
typedef struct { CGPathStep *step; int n, cap; double x, y; } CGPath, *CGPathRef, *CGMutablePathRef;

enum { kCGImageAlphaPremultipliedFirst = 2, kCGBitmapByteOrder32Little = 2 << 12, kCGRenderingIntentDefault = 0, kCGInterpolationHigh = 3 };
enum { kCGLineCapButt = CAIRO_LINE_CAP_BUTT, kCGLineCapRound = CAIRO_LINE_CAP_ROUND, kCGLineCapSquare = CAIRO_LINE_CAP_SQUARE };
enum { kCGLineJoinMiter = CAIRO_LINE_JOIN_MITER, kCGLineJoinRound = CAIRO_LINE_JOIN_ROUND, kCGLineJoinBevel = CAIRO_LINE_JOIN_BEVEL };
enum { kCGPathFill, kCGPathEOFill, kCGPathStroke, kCGPathFillStroke };

#define CGColorSpaceCreateDeviceRGB() ((CGColorSpaceRef)0)
#define CGColorSpaceRelease(x) ((void)(x))
#define CGContextSetShouldAntialias(c, on) ((void)0)
#define CGContextSetAllowsAntialiasing(c, on) ((void)0)
#define CGContextSetInterpolationQuality(c, q) ((void)0)

/* ---- pictures; Apple's y goes up, Cairo's goes down */
static inline CGContextRef CGBitmapContextCreate(void *px, size_t w, size_t h, size_t bits, size_t row, CGColorSpaceRef cs, uint32_t info)
{
    CGContextRef c = (CGContextRef)calloc(1, sizeof *c);
    c->s = px ? cairo_image_surface_create_for_data((unsigned char *)px, CAIRO_FORMAT_ARGB32, (int)w, (int)h, (int)row)
              : cairo_image_surface_create(CAIRO_FORMAT_ARGB32, (int)w, (int)h);
    if (cairo_surface_status(c->s) || cairo_image_surface_get_stride(c->s) != (int)row) { fprintf(stderr, "cannot make a %dx%d picture\n", (int)w, (int)h); exit(1); }
    c->cr = cairo_create(c->s); cairo_translate(c->cr, 0, (double)h); cairo_scale(c->cr, 1, -1);
    cairo_set_line_width(c->cr, 1); cairo_set_antialias(c->cr, CAIRO_ANTIALIAS_BEST); cairo_set_tolerance(c->cr, 0.02);
    c->ink[0].fill[3] = c->ink[0].line[3] = c->ink[0].alpha = 1;
    return c;
}
static inline void *CGBitmapContextGetData(CGContextRef c) { cairo_surface_flush(c->s); return cairo_image_surface_get_data(c->s); }
static inline CGImageRef CGBitmapContextCreateImage(CGContextRef c) { cairo_surface_flush(c->s); return cairo_surface_reference(c->s); }
static inline void CGContextRelease(CGContextRef c) { cairo_destroy(c->cr); cairo_surface_destroy(c->s); free(c); }
static inline CGDataProviderRef CGDataProviderCreateWithData(void *info, const void *px, size_t n, void *done) { CGDataProviderRef d = (CGDataProviderRef)malloc(sizeof *d); d->px = px; return d; }
static inline CGImageRef CGImageCreate(size_t w, size_t h, size_t bits, size_t bpp, size_t row, CGColorSpaceRef cs, uint32_t info, CGDataProviderRef d, const double *dec, bool smooth, int intent)
{ return cairo_image_surface_create_for_data((unsigned char *)d->px, CAIRO_FORMAT_ARGB32, (int)w, (int)h, (int)row); }
static inline void CGContextDrawImage(CGContextRef c, CGRect r, CGImageRef im)
{
    cairo_save(c->cr); cairo_new_path(c->cr);
    cairo_translate(c->cr, r.origin.x, r.origin.y + r.size.height);
    cairo_scale(c->cr, r.size.width / cairo_image_surface_get_width(im), -r.size.height / cairo_image_surface_get_height(im));
    cairo_set_source_surface(c->cr, im, 0, 0); cairo_pattern_set_filter(cairo_get_source(c->cr), CAIRO_FILTER_BEST);
    cairo_paint_with_alpha(c->cr, c->ink[c->depth].alpha); cairo_restore(c->cr);
}
static inline void cg_write_png(CGImageRef im, const char *file)
{ cairo_status_t e = cairo_surface_write_to_png(im, file); if (e) { fprintf(stderr, "%s: %s\n", file, cairo_status_to_string(e)); exit(1); } }

/* ---- state */
static inline void CGContextSaveGState(CGContextRef c) { if (c->depth > 62) { fprintf(stderr, "saved too often\n"); exit(1); } c->ink[c->depth + 1] = c->ink[c->depth]; c->depth++; cairo_save(c->cr); }
static inline void CGContextRestoreGState(CGContextRef c) { if (!c->depth) { fprintf(stderr, "restored too often\n"); exit(1); } c->depth--; cairo_restore(c->cr); }
#define CGContextTranslateCTM(c, x, y) cairo_translate((c)->cr, x, y)
#define CGContextRotateCTM(c, a) cairo_rotate((c)->cr, a)
#define CGContextScaleCTM(c, x, y) cairo_scale((c)->cr, x, y)
static inline void CGContextConcatCTM(CGContextRef c, CGAffineTransform t) { cairo_matrix_t m = { t.a, t.b, t.c, t.d, t.tx, t.ty }; cairo_transform(c->cr, &m); }
#define CGContextSetLineWidth(c, w) cairo_set_line_width((c)->cr, w)
#define CGContextSetLineCap(c, k) cairo_set_line_cap((c)->cr, (cairo_line_cap_t)(k))
#define CGContextSetLineJoin(c, k) cairo_set_line_join((c)->cr, (cairo_line_join_t)(k))
static inline void CGContextSetAlpha(CGContextRef c, double a) { c->ink[c->depth].alpha = a; }
static inline void CGContextSetRGBFillColor(CGContextRef c, double r, double g, double b, double a) { double *k = c->ink[c->depth].fill; k[0] = r; k[1] = g; k[2] = b; k[3] = a; }
static inline void CGContextSetRGBStrokeColor(CGContextRef c, double r, double g, double b, double a) { double *k = c->ink[c->depth].line; k[0] = r; k[1] = g; k[2] = b; k[3] = a; }
static inline void cg_ink(CGContextRef c, const double *k) { cairo_set_source_rgba(c->cr, k[0], k[1], k[2], k[3] * c->ink[c->depth].alpha); }

/* ---- the path being drawn */
#define CGContextBeginPath(c) cairo_new_path((c)->cr)
#define CGContextMoveToPoint(c, x, y) cairo_move_to((c)->cr, x, y)
#define CGContextAddLineToPoint(c, x, y) cairo_line_to((c)->cr, x, y)
#define CGContextAddCurveToPoint(c, a, b, d, e, x, y) cairo_curve_to((c)->cr, a, b, d, e, x, y)
#define CGContextClosePath(c) cairo_close_path((c)->cr)
#define CGContextClip(c) cairo_clip((c)->cr)
static inline void CGContextAddQuadCurveToPoint(CGContextRef c, double qx, double qy, double x, double y)
{ double a, b; cairo_get_current_point(c->cr, &a, &b); cairo_curve_to(c->cr, a + (qx - a) * 2 / 3, b + (qy - b) * 2 / 3, x + (qx - x) * 2 / 3, y + (qy - y) * 2 / 3, x, y); }
static inline void CGContextAddArc(CGContextRef c, double x, double y, double r, double a, double b, int back) { if (back) cairo_arc_negative(c->cr, x, y, r, a, b); else cairo_arc(c->cr, x, y, r, a, b); }
static inline void CGContextAddEllipseInRect(CGContextRef c, CGRect r)
{
    cairo_matrix_t m; cairo_get_matrix(c->cr, &m); cairo_new_sub_path(c->cr);
    if (r.size.width != 0 && r.size.height != 0) {
        cairo_translate(c->cr, r.origin.x + r.size.width / 2, r.origin.y + r.size.height / 2); cairo_scale(c->cr, r.size.width / 2, r.size.height / 2);
        cairo_arc(c->cr, 0, 0, 1, 0, 2 * M_PI); cairo_close_path(c->cr);
    }
    cairo_set_matrix(c->cr, &m);
}
static inline void CGContextDrawPath(CGContextRef c, int how)
{
    if (how != kCGPathStroke) {
        cairo_set_fill_rule(c->cr, how == kCGPathEOFill ? CAIRO_FILL_RULE_EVEN_ODD : CAIRO_FILL_RULE_WINDING);
        cg_ink(c, c->ink[c->depth].fill); cairo_fill_preserve(c->cr); cairo_set_fill_rule(c->cr, CAIRO_FILL_RULE_WINDING);
    }
    if (how == kCGPathStroke || how == kCGPathFillStroke) { cg_ink(c, c->ink[c->depth].line); cairo_stroke_preserve(c->cr); }
    cairo_new_path(c->cr);
}
#define CGContextFillPath(c) CGContextDrawPath(c, kCGPathFill)
#define CGContextStrokePath(c) CGContextDrawPath(c, kCGPathStroke)
static inline void CGContextFillRect(CGContextRef c, CGRect r) { cairo_new_path(c->cr); cairo_rectangle(c->cr, r.origin.x, r.origin.y, r.size.width, r.size.height); CGContextFillPath(c); }
static inline void CGContextFillEllipseInRect(CGContextRef c, CGRect r) { cairo_new_path(c->cr); CGContextAddEllipseInRect(c, r); CGContextFillPath(c); }
static inline void CGContextStrokeEllipseInRect(CGContextRef c, CGRect r) { cairo_new_path(c->cr); CGContextAddEllipseInRect(c, r); CGContextStrokePath(c); }

/* ---- paths on their own */
static inline void cg_step(CGPathRef p, char op, double a, double b, double d, double e, double x, double y)
{
    if (p->n == p->cap) { p->cap = p->cap ? p->cap * 2 : 16; p->step = (CGPathStep *)realloc(p->step, p->cap * sizeof *p->step); if (!p->step) exit(1); }
    CGPathStep s = { op, { a, b, d, e, x, y } }; p->step[p->n++] = s;
    if (op != 'Z') { p->x = x; p->y = y; }
}
#define CGPathCreateMutable() ((CGPathRef)calloc(1, sizeof(CGPath)))
#define CGPathMoveToPoint(p, m, x, y) cg_step(p, 'M', 0, 0, 0, 0, x, y)
#define CGPathAddLineToPoint(p, m, x, y) cg_step(p, 'L', 0, 0, 0, 0, x, y)
#define CGPathCloseSubpath(p) cg_step(p, 'Z', 0, 0, 0, 0, 0, 0)
static inline void CGPathAddQuadCurveToPoint(CGPathRef p, const void *m, double qx, double qy, double x, double y)
{ double a = p->x, b = p->y; cg_step(p, 'C', a + (qx - a) * 2 / 3, b + (qy - b) * 2 / 3, x + (qx - x) * 2 / 3, y + (qy - y) * 2 / 3, x, y); }
static inline CGPathRef CGPathCreateWithRoundedRect(CGRect r, double rx, double ry, const void *m)
{
    const double k = 0.5522847498; double x0 = r.origin.x, y0 = r.origin.y, x1 = x0 + r.size.width, y1 = y0 + r.size.height, kx = rx * (1 - k), ky = ry * (1 - k);
    CGPathRef p = CGPathCreateMutable();
    cg_step(p, 'M', 0, 0, 0, 0, x0 + rx, y0);
    cg_step(p, 'L', 0, 0, 0, 0, x1 - rx, y0); cg_step(p, 'C', x1 - kx, y0, x1, y0 + ky, x1, y0 + ry);
    cg_step(p, 'L', 0, 0, 0, 0, x1, y1 - ry); cg_step(p, 'C', x1, y1 - ky, x1 - kx, y1, x1 - rx, y1);
    cg_step(p, 'L', 0, 0, 0, 0, x0 + rx, y1); cg_step(p, 'C', x0 + kx, y1, x0, y1 - ky, x0, y1 - ry);
    cg_step(p, 'L', 0, 0, 0, 0, x0, y0 + ry); cg_step(p, 'C', x0, y0 + ky, x0 + kx, y0, x0 + rx, y0);
    cg_step(p, 'Z', 0, 0, 0, 0, 0, 0);
    return p;
}
static inline void CGPathRelease(CGPathRef p) { if (p) { free(p->step); free(p); } }
static inline void CGContextAddPath(CGContextRef c, CGPathRef p)
{
    for (int i = 0; i < p->n; i++) {
        double *v = p->step[i].p;
        switch (p->step[i].op) {
        case 'M': cairo_move_to(c->cr, v[4], v[5]); break;
        case 'L': cairo_line_to(c->cr, v[4], v[5]); break;
        case 'C': cairo_curve_to(c->cr, v[0], v[1], v[2], v[3], v[4], v[5]); break;
        default: cairo_close_path(c->cr);
        }
    }
}
static inline CGPathRef CGContextCopyPath(CGContextRef c)
{
    CGPathRef p = CGPathCreateMutable(); cairo_path_t *q = cairo_copy_path(c->cr);
    for (int i = 0; i < q->num_data; i += q->data[i].header.length) {
        cairo_path_data_t *d = &q->data[i];
        switch (d->header.type) {
        case CAIRO_PATH_MOVE_TO: cg_step(p, 'M', 0, 0, 0, 0, d[1].point.x, d[1].point.y); break;
        case CAIRO_PATH_LINE_TO: cg_step(p, 'L', 0, 0, 0, 0, d[1].point.x, d[1].point.y); break;
        case CAIRO_PATH_CURVE_TO: cg_step(p, 'C', d[1].point.x, d[1].point.y, d[2].point.x, d[2].point.y, d[3].point.x, d[3].point.y); break;
        default: cg_step(p, 'Z', 0, 0, 0, 0, 0, 0);
        }
    }
    cairo_path_destroy(q); return p;
}

/* ---- writing (Dew's letters and Jason's shirt), where y goes down: middle at x, baseline at y, `fit` > 0 squeezes it to that width.
   The Mac's fonts are not on Linux; the nearest bold one is used. */
static inline void cg_text(CGContextRef c, const char *t, const char *font, double size, double x, double y, double fit)
{
    cairo_text_extents_t e; cairo_save(c->cr); cairo_new_path(c->cr);
    cairo_select_font_face(c->cr, font, CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD); cairo_set_font_size(c->cr, size);
    cairo_text_extents(c->cr, t, &e); cairo_translate(c->cr, x, y); if (fit > 0) cairo_scale(c->cr, fit / e.x_advance, 1);
    cairo_move_to(c->cr, -e.x_advance / 2, 0); cairo_text_path(c->cr, t); cg_ink(c, c->ink[c->depth].fill); cairo_fill(c->cr); cairo_restore(c->cr);
}
