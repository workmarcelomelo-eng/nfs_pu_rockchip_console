# linux/font_menu.h: the port menu's letters, 4 bits a pixel, from a TrueType file (DejaVu Sans Bold, licenses/dejavu-fonts.txt).
#   python tools/menu_font.py DejaVuSans-Bold.ttf > linux/font_menu.h
import sys
from PIL import Image, ImageDraw, ImageFont
SIZE, W = 32, 512
CH = [chr(i) for i in range(32, 127)] + list('ÀÁÂÃÇÉÊÍÓÔÕÚàáâãçéêíóôõú◀▶●')
f = ImageFont.truetype(sys.argv[1], SIZE); asc, desc = f.getmetrics(); H = asc + desc
x = y = 1; at = []; im = Image.new('L', (W, 1024), 0); d = ImageDraw.Draw(im)
for c in CH:
    a = round(f.getlength(c)); w = a + 4
    if x + w + 1 > W: x = 1; y += H + 1
    d.text((x + 2, y), c, font=f, fill=255); at.append((ord(c), x, y, w, a)); x += w + 1
h = (y + H + 1 + 7) & ~7
px = im.crop((0, 0, W, h)).tobytes(); by = [px[i] >> 4 | px[i + 1] >> 4 << 4 for i in range(0, len(px), 2)]
print('/* made by tools/menu_font.py; letters of DejaVu Sans Bold, licenses/dejavu-fonts.txt */')
print(f'enum {{ FONT_W = {W}, FONT_H = {h}, FONT_LINE = {H}, FONT_SIZE = {SIZE}, FONT_N = {len(CH)} }};')
print('static const struct { unsigned short cp, x, y, w, adv; } FONT_CH[FONT_N] = {' + ','.join('{%d,%d,%d,%d,%d}' % t for t in at) + '};')
# runs of zero are most of it: 0,n = n zero bytes
out = []; i = 0
while i < len(by):
    if by[i]: out.append(by[i]); i += 1; continue
    n = 1
    while i + n < len(by) and by[i + n] == 0 and n < 255: n += 1
    out += [0, n]; i += n
print(f'static const unsigned char FONT_RLE[{len(out)}] = {{')
for i in range(0, len(out), 48): print(','.join(map(str, out[i:i + 48])) + ',')
print('};')
