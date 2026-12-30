#!/usr/bin/env python3
"""The Battle Cats' Basic Cat as a custom character, from the game's own sprite sheet (art/basic_cat/000_f.png, with the cuts of
000_f.imgcut).  One solid piece, so the ragdoll never pulls it apart ("rigid=1", read by src/custom.h).  With Clockwise closed:
    python3 tools/basic_cat.py ~/.config/clockwise-family/custom1.cwc        Needs numpy and Pillow.
And as a little pet that follows the others (cat_step() in src/core.h):  python3 tools/basic_cat.py src/cat_data.h"""
import os, struct, sys, zlib
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
SIZE, K, FEET = (240, 300), 4, 292                                  # canvas, enlargement, ground line
CUTS = [(1, 1), (48, 1), (95, 1), (142, 1), (189, 1), (1, 58), (48, 58)]   # 0-2 walk, 3 knocked back, 4 bite, 5-6 crouch
LINES = dict(
    idle="nyan|meow.|*stares*|waiting for 50 cents|is it lunch yet|the base is that way|just a normal cat|meow meow meow",
    click="nya?|mrow!|that tickles|stop poking the cat|I bite you know|*wiggles*",
    drag="NYAAA|put me down nya|I have no arms to hold on with|where are we going|this is not the battlefield",
    thrown="NYAAAAA|knockback!|I am a cannon now|flying cat unlocked|meooooow",
    land="bonk|ow nya|*boing*|knocked back again|I meant to do that", getup="back to battle|nya. I am fine|one more try|*shakes it off*",
    wake="nya?!|is it a new wave|five more minutes", pet="purrrr|nyaaa <3|more please|level up!|*happy wiggle*",
    wave="nya!|hello human|meow meow", hi="Basic Cat deployed!|nya! I cost 50 cents|the cat army is here|meow. reporting in",
    bye="nya bye|back to the cat base|see you next stage|*waddles away*", zzz="zzz... nya|zzz... fish|zzz... max level|purr... zzz",
    window="nice wall. I will guard it|I can see the enemy base|cats love windows", ride="the base is moving!|nyaaa hold on|cat train!",
    stare="...|nya?|what are you looking at|staring contest? I win", hop="hup|nya!|boing",
    morning="good meowning|breakfast? nya|the energy bar is full", night="cats see in the dark|sleepy nya|one more stage then bed",
    comfort="you ok nya?|*sits on you to help*|that looked like it hurt", tag="nya! you are it|bitten! you are it|too slow",
    catch="got you nya|caught!|*chomp*", tagend="gg nya|victory!|good battle", knock="hey! nya|watch it|that was my spot|*wobbles*",
    hug="*leans on you*|I have no arms but hug|nya hug", hugback="purrrr|warm. nya|aww", shot="NYA!|critical hit!|ow ow ow",
    scared="nya?! no no|please no|*hides behind a wall cat*", mourn="noooo nya|a brave unit|we will continue. nya",
    revive="cat revived!|nine lives baby|I am back nya", patch="all better nya|good as new|thank you human",
    doing="a box! nya|this box is mine|if I fits I sits|do not open the box|new cat base")

def cell(i):                                                        # one sprite without its ground shadow, premultiplied
    x, y = CUTS[i]
    a = np.array(Image.open(HERE + '/../art/basic_cat/000_f.png').convert('RGBA').crop((x, y, x + 46, y + 56))).astype(float)
    if i != 3: a[52, 19:26] = 0                                     # (3 comes without one)
    a[53:] = 0
    a[53] = np.where(a[52, :, 3:] > 90, [0, 0, 0, 255], 0)          # close the feet
    return a
def shut(a):                                                        # eyes closed: the two small dark spots become short lines
    dark = (a[..., 3] > 60) & (a[..., :3].sum(-1) < 480); seen = np.zeros_like(dark); eyes = []
    for y, x in np.argwhere(dark):
        if seen[y, x]: continue
        todo, spot = [(y, x)], []; seen[y, x] = True
        while todo:
            v, u = todo.pop(); spot.append((v, u))
            for q in range(v - 1, v + 2):
                for p in range(u - 1, u + 2):
                    if 0 <= q < 56 and 0 <= p < 46 and dark[q, p] and not seen[q, p]: seen[q, p] = True; todo.append((q, p))
        if 4 <= len(spot) <= 20 and min(spot)[0] < 36: eyes.append(np.array(spot))
    assert len(eyes) == 2, len(eyes)
    a = a.copy()
    for e in eyes:
        (t, l), (b, r) = e.min(0), e.max(0); m = (l + r) // 2
        a[t - 1:b + 2, l - 1:r + 2] = 255; a[(t + b + 1) // 2, m - 1:m + 3] = (0, 0, 0, 255)
    return a
def pose(i, blink=False, sx=1, sy=1, turn=0, up=0):                 # facing left; squashed, leaning (degrees) or lifted
    a = np.pad(shut(cell(i)) if blink else cell(i), ((0, 0), (2, 2), (0, 0)))
    a[..., :3] *= a[..., 3:] / 255
    big = np.array([np.array(Image.fromarray(a[..., c].astype('f4')).resize((50 * K, 56 * K), 3)) for c in (0, 3)]) / 255
    ink, al = big[0], big[1]                                        # black, white and in between: sharpen the enlarged edges again
    step = lambda v: np.clip((v - .5) * 2.4 + .5, 0, 1)
    white = step(ink / np.maximum(al, .05)); al = step(al)
    im = Image.fromarray((np.dstack([white, white, white, al]) * 255).round().astype('uint8'), 'RGBA')
    im = im.crop((0, 0, 50 * K, 54 * K)).resize((round(50 * K * sx), round(54 * K * sy)), 3)
    o = Image.new('RGBA', SIZE); o.paste(im, (120 - im.width // 2, FEET - im.height - up))
    return o.rotate(turn, 3, center=(120, FEET - 90 - up)) if turn else o

S = dict
FRAMES = [S(i=0), S(i=0, blink=True), S(i=0, sx=1.03, sy=.97)] + [S(i=k) for k in (0, 1, 1, 0, 2, 2)] + [      # the F_ list in frames.h
    S(i=5), S(i=5, blink=True), S(i=5, blink=True, sx=1.08, sy=.9), S(i=3, turn=8, up=8), S(i=3, turn=-8, up=8),
    S(i=0, sx=.94, sy=1.07), S(i=5, sx=1.14, sy=.8)] + [S(i=3, turn=t, up=8) for t in (0, 6, 3, -3, -6)] + [
    S(i=0, turn=7, up=5), S(i=0, turn=-7, up=5), S(i=3), S(i=5, blink=True, sx=1.04, sy=.96), S(i=5, blink=True, sx=.98, sy=1.02)]
BODY = [S(i=3), S(i=5), S(i=0)]                                     # what the ragdoll tumbles as: falling, sitting, standing

def packed(im):
    c = zlib.compressobj(9, zlib.DEFLATED, -15); z = c.compress(im.tobytes()) + c.flush(); return struct.pack('<I', len(z)) + z
def main(dst):
    left = [pose(**f) for f in FRAMES]; body = [pose(**f) for f in BODY]; flip = lambda im: im.transpose(Image.FLIP_LEFT_RIGHT)
    dot = Image.new('RGBA', SIZE); dot.paste((255, 255, 255, 255), (116, 190, 124, 198))
    head = 'CWC1\nname=Basic Cat\naction=7\nrigid=1\njoints=' + ','.join(['120', '200'] * 5) + '\n'
    head += ''.join('%s=%s\n' % (k, v.replace('|', '\t')) for k, v in LINES.items()) + '\n'
    out = head.encode() + packed(body[2]) + packed(dot) * 5         # (the drawn parts are only a spare here)
    mid = [600, 1020]                                               # the middle of the body, tenths of a grid unit
    nums = [1020, 350, 360, 30, -160] + mid * 11 * 2 * len(FRAMES) + mid * 5 * 6
    out += b'CWF1' + struct.pack('<%dh' % len(nums), *nums)
    for im in left + [flip(f) for f in left]: out += packed(im)
    for im in body: out += packed(im) + packed(flip(im))
    open(dst, 'wb').write(out); print(len(out), 'bytes')
def companion(dst):                                                  # half size, with the light rim everyone has
    from PIL import ImageFilter
    from bee_render import rle
    words, off = [], []
    names = 'STAND BLINK WALK_A WALK_B SIT NAP SCREAM'.split()
    for f in (S(i=0), S(i=0, blink=True), S(i=1), S(i=2), S(i=5), S(i=5, blink=True, sx=1.04, sy=.95), S(i=3)):
        im = pose(**f).resize((120, 150), 1).crop((0, 32, 120, 150))
        u = np.array(im.getchannel('A').filter(ImageFilter.MaxFilter(5)).filter(ImageFilter.BoxBlur(1))) / 255 * .42
        a = np.array(im).astype(float); al = a[..., 3:] / 255
        c = a[..., :3] * al + np.array([236, 222, 206]) * u[..., None] * (1 - al); A = (al[..., 0] + u * (1 - al[..., 0])) * 255
        q = np.dstack([A, c]).round().clip(0, 255).astype(np.uint32)
        off.append(len(words)); words += rle((q[..., 0] << 24 | q[..., 1] << 16 | q[..., 2] << 8 | q[..., 3]).ravel().tolist())
    with open(dst, 'w') as o:
        o.write('/* made by tools/basic_cat.py: run-length premultiplied ARGB, looking left */\n#define CAT_W 120\n#define CAT_H 118\n#define CAT_FEET 114\n')
        o.write('enum { %s, CAT_FRAMES };\n' % ', '.join('CAT_' + n for n in names))
        o.write('static const int CAT_OFF[CAT_FRAMES] = { %s };\nstatic const uint32_t CAT_PX[%d] = {\n' % (', '.join(map(str, off)), len(words)))
        for i in range(0, len(words), 16): o.write(','.join('0x%x' % v for v in words[i:i + 16]) + ',\n')
        o.write('};\n')
if __name__ == '__main__': (companion if sys.argv[1].endswith('.h') else main)(sys.argv[1])
