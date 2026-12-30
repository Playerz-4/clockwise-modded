#!/usr/bin/env python3
"""The Basic Bee, as the little 3D model it is in the game (camera and sizes worked out from a picture of it): writes
art/basic_bee*.svg and src/bee_data.h, every way it can look with its wings low, level and high.
    python3 tools/bee_render.py        Needs python3-gi, gir1.2-rsvg-2.0, pycairo and Pillow."""
import math, sys, cairo, gi
gi.require_version('Rsvg', '2.0')
from gi.repository import Rsvg
from PIL import Image, ImageFilter

VIEWS = (-76, -57, -38, -19, 0, 19, 38, 57, 76)       # degrees it is turned to the right; 38 is the picture
FLAPS = (-14, 0, 20)                                  # degrees the wings are raised
SAVE = {-76: '_left', 0: '_front', 38: '', 76: '_right'}
PITCH, DIST, F, CX, CY = math.radians(23), 8.91, 555.5, 223.5, 160.8
HI, DE = .979, 1.231                                  # half height and half length; it is 2 wide
BAND = (-.5, .44)
X0, Y0, VW, VH = CX - 222, 42, 444, 259               # the piece of the picture that is kept
W, H = 240, 140
# the face, traced: points on the picture; one point is a line to it, two are a curve
FACE = (((246.2, 166.5), ((248, 157), (257, 156.3)), ((262.9, 156), (262.9, 162)), ((262.9, 189.5),), ((259, 199), (252.5, 200)), ((246.1, 200), (246.1, 195)), ((246.1, 178.8),), ((251.5, 176.8),), ((251.5, 168.5),), ((250, 166), (246.2, 166.5))),
        ((291.9, 152.5), ((294, 143.5), (301, 143.2)), ((305.8, 143.5), (305.8, 148.5)), ((305.8, 175),), ((302, 184), (295.8, 185)), ((290.4, 185), (290.4, 180.5)), ((290.7, 165.8),), ((295.8, 163.3),), ((295.8, 153.8),), ((294.5, 152), (291.9, 152.5))),
        ((263.3, 207.1), ((276.7, 218.3),), ((289.2, 197.3),), ((292, 194.5), (295.5, 197)), ((298, 199.5), (296.3, 203.3)), ((281.7, 226.3),), ((273.3, 230),), ((256.3, 218.3),), ((256.5, 211), (263.3, 207.1))))


def project(p, yaw):
    x, y, z = p
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    x, z = x * c + z * s, z * c - x * s
    c, s = math.cos(PITCH), math.sin(PITCH)
    y, z = y * c - z * s, y * s + z * c
    k = F / (DIST - z)
    return CX + x * k, CY - y * k


def on_face(px, py):                                  # a point of the picture, back on the front of the bee
    x = y = 0.0
    for _ in range(20):
        a, b = project((x, y, DE), 38.2)
        ax, bx = project((x + 1e-4, y, DE), 38.2); ay, by = project((x, y + 1e-4, DE), 38.2)
        m = [(ax - a) / 1e-4, (ay - a) / 1e-4, (bx - b) / 1e-4, (by - b) / 1e-4]
        det = m[0] * m[3] - m[1] * m[2]; u, v = px - a, py - b
        x += (m[3] * u - m[1] * v) / det; y += (m[0] * v - m[2] * u) / det
    return x, y, DE


def svg(yaw, flap):
    def pt(p): return '%.2f %.2f' % project(p, yaw)
    def poly(ps): return 'M' + ' '.join(map(pt, ps)) + 'Z'
    def seen(ps):                                     # does this side (corners in clockwise order) face us?
        q = [project(p, yaw) for p in ps]
        return sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(q, q[1:] + q[:1])) > 0
    def shade(col, k): return '#' + ''.join('%02x' % min(255, round(int(col[i:i + 2], 16) * k)) for i in (0, 2, 4))
    turn = min(1, max(0, (abs(yaw) - 38) / 38))       # the side catches more light as it comes round
    side_k, front_k = .76 + .2 * turn, .96 - .12 * turn
    def wing(s, over):
        a = math.radians(flap)
        def w(r, y, z): return s * (1 + r * math.cos(a) - y * math.sin(a)), .3 + r * math.sin(a) + y * math.cos(a), z
        n, f, t = -.97, .91, -.13
        faces = [((w(0, 0, n), w(2.03, 0, n), w(2.03, 0, f), w(0, 0, f)), 1), ((w(0, t, f), w(2.03, t, f), w(2.03, t, n), w(0, t, n)), .9),
                 ((w(0, 0, f), w(2.03, 0, f), w(2.03, t, f), w(0, t, f)), 1), ((w(2.03, 0, n), w(0, 0, n), w(0, t, n), w(2.03, t, n)), .85), ((w(2.03, 0, f), w(2.03, 0, n), w(2.03, t, n), w(2.03, t, f)), .81)]
        out = ''
        for ps, k in faces:
            if seen(ps if s > 0 else ps[::-1]):
                c = shade('c1eaf8' if over else '8cadb8', k)
                out += '<path d="%s" fill="%s"%s/>' % (poly(ps), c, '' if over else ' stroke="%s" stroke-width=".5"' % c)
        return out
    s = -1 if yaw > 0 else 1                          # the side we can see
    side = [(s, HI, -DE), (s, HI, DE), (s, -HI, DE), (s, -HI, -DE)]
    top = [(-1, HI, -DE), (1, HI, -DE), (1, HI, DE), (-1, HI, DE)]
    front = [(-1, HI, DE), (1, HI, DE), (1, -HI, DE), (-1, -HI, DE)]
    def face(ps, c): return '<path d="%s" fill="%s" stroke="%s" stroke-width=".6"/>' % (poly(ps), c, c)
    b0, b1 = BAND
    body = face(top, '#1e3240') + face([(-1, HI, b0), (1, HI, b0), (1, HI, b1), (-1, HI, b1)], '#f3df43')
    hull = poly(top) + poly(front)
    if seen(side if s < 0 else side[::-1]):
        body += face(side, shade('1e3341', side_k)) + face([(s, HI, b0), (s, HI, b1), (s, -HI, b1), (s, -HI, b0)], shade('ffe944', side_k))
        hull += poly(side)
    body += face(front, shade('1e3240', front_k))
    d = ''
    for shape in FACE:
        d += 'M' + pt(on_face(*shape[0])) + ''.join(('L' if len(q) == 1 else 'Q') + ' '.join(pt(on_face(*p)) for p in q) for q in shape[1:]) + 'Z'
    return ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="%g %g %g %g" stroke-linejoin="round">\n<!-- drawn by tools/bee_render.py -->\n'
            '<clipPath id="body"><path d="%s"/></clipPath>\n<g>%s</g>\n<g>%s</g>\n<g>%s</g>\n<path d="%s" fill="%s"/>\n<g clip-path="url(#body)" opacity=".45">%s</g>\n</svg>\n'
            % (X0, Y0, VW, VH, hull, wing(-s, 0), wing(s, 0), body, d, shade('f7f7f7', front_k + .02), wing(s, 1) if yaw else ''))


def raster(text, w, h):                               # premultiplied RGBA
    f = cairo.ImageSurface(cairo.FORMAT_ARGB32, w, h)
    box = Rsvg.Rectangle(); box.x = box.y = 0; box.width, box.height = w, h
    Rsvg.Handle.new_from_data(text.encode()).render_document(cairo.Context(f), box); f.flush()
    return Image.frombuffer('RGBA', (w, h), bytes(f.get_data()), 'raw', 'BGRA', f.get_stride(), 1)


def sprite(text):
    im = raster(text, W, H)
    # the soft light rim all the characters have (halo() in the other render tools)
    a = im.getchannel('A').filter(ImageFilter.MaxFilter(7)).filter(ImageFilter.BoxBlur(1.5)).point(lambda v: v * .42)
    px = []
    for (r, g, b, al), u in zip(im.getdata(), a.getdata()):
        k = u * (255 - al) / 65025
        px.append(min(255, al + int(255 * k)) << 24 | min(255, r + int(236 * k)) << 16 | min(255, g + int(222 * k)) << 8 | min(255, b + int(206 * k)))
    return px


def rle(px):                                          # what rle_decode() in pixels.h reads
    out, lit, i = [], [], 0
    def flush():
        if lit: out.append(0x80000000 | len(lit)); out.extend(lit); lit.clear()
    while i < len(px):
        j = i
        while j < len(px) and px[j] == px[i]: j += 1
        if j - i >= 3: flush(); out.extend((j - i, px[i]))
        else: lit.extend(px[i:j])
        i = j
    flush()
    return out


if __name__ == '__main__':
    words, off = [], []
    for yaw in VIEWS:
        if yaw in SAVE: open('art/basic_bee%s.svg' % SAVE[yaw], 'w').write(svg(yaw, 0))
        for flap in FLAPS:
            off.append(len(words)); words += rle(sprite(svg(yaw, flap)))
    with open('src/bee_data.h', 'w') as o:
        o.write('/* made by tools/bee_render.py: run-length premultiplied ARGB; looking left ... at us ... right, each with the wings low, level, high */\n')
        o.write('#define BEE_W %d\n#define BEE_H %d\n#define BEE_VIEWS %d\nstatic const int BEE_OFF[%d] = { %s };\nstatic const uint32_t BEE_PX[%d] = {\n' % (W, H, len(VIEWS), len(off), ', '.join(map(str, off)), len(words)))
        for i in range(0, len(words), 16): o.write(','.join('0x%x' % v for v in words[i:i + 16]) + ',\n')
        o.write('};\n')
