# panel.jpg -> flat.png: the panel's back flattened to 10 px a millimetre (frame P of geo.py), 6 mm of margin all round.
from PIL import Image
import geo
S, M = 10, 6
W, H = int((geo.WID + 2 * M) * S), int((geo.LEN + 2 * M) * S)
def to_px(u, v): return geo.apply(geo.MM_TO_PX, (u / S - M - geo.WID / 2, v / S - M - geo.LEN / 2))
# PIL wants the 8 numbers taking an output pixel to an input pixel: the homography through four output corners
src = [(0, 0), (W, 0), (W, H), (0, H)]
Hm = geo.homography(src, [to_px(*p) for p in src])
co = [Hm[0][0], Hm[0][1], Hm[0][2], Hm[1][0], Hm[1][1], Hm[1][2], Hm[2][0], Hm[2][1]]
Image.open("panel.jpg").transform((W, H), Image.PERSPECTIVE, co, Image.BICUBIC).save("flat.png")
print(W, H)
