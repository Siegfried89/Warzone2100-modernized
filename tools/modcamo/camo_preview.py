# Vorschau der Tarnmuster (gleiches Verfahren wie modcamo.glsl) -> /tmp/camo_preview.png
import numpy as np, sys, re
from PIL import Image, ImageDraw

src = open(__file__.replace('camo_preview.py', 'gen_camo.py')).read()
ns = {}
ns['__file__'] = __file__.replace('camo_preview.py', 'gen_camo.py')
exec(src.split('WEIGHT =')[0], ns)
S = ns['S']
def fract(x): return x - np.floor(x)
def hash3(x, y, z): return fract(np.sin(x * 12.9898 + y * 78.233 + z * 37.719) * 43758.5453)
def noise(x, y, z):
    ix, iy, iz = np.floor(x), np.floor(y), np.floor(z)
    fx, fy, fz = x - ix, y - iy, z - iz
    fx = fx*fx*(3-2*fx); fy = fy*fy*(3-2*fy); fz = fz*fz*(3-2*fz)
    H = lambda a, b, c: hash3(ix+a, iy+b, iz+c)
    L = lambda a, b, t: a + (b-a)*t
    x0 = L(H(0,0,0), H(1,0,0), fx); x1 = L(H(0,1,0), H(1,1,0), fx); x2 = L(H(0,0,1), H(1,0,1), fx); x3 = L(H(0,1,1), H(1,1,1), fx)
    return L(L(x0, x1, fy), L(x2, x3, fy), fz)
R = np.array(ns.get('ROT', np.eye(3)))
def index(style, sc, x, y, z):
    idx = np.zeros_like(x)
    if style == 0:
        c = 1.8*sc; qx, qy, qz = np.floor(x/c), np.floor(y/c), np.floor(z/c)
        big = noise(qx/4.5+17, qy/4.5+17, qz/4.5+17); mid = noise(qx/1.9+3, qy/1.9+3, qz/1.9+3); px = hash3(qx, qy, qz)
        v = 0.6*big+0.3*mid+0.1*px
        idx = np.where(v > 0.595, 2, np.where(v > 0.5, 1, np.where(px > 0.93, 3, 0)))
        return idx
    # gedrehte Koordinaten (nicht am Gitter ausgerichtet)
    rx = R[0,0]*x + R[0,1]*y + R[0,2]*z; ry = R[1,0]*x + R[1,1]*y + R[1,2]*z; rz = R[2,0]*x + R[2,1]*y + R[2,2]*z
    if style in (1, 5):
        u, v, w = rx/(9*sc), ry/(9*sc), rz/(9*sc)
        wu = noise(u*1.7+40, v*1.7+40, w*1.7+40); wv = noise(u*1.7+50, v*1.7+50, w*1.7+50); ww = noise(u*1.7+60, v*1.7+60, w*1.7+60)
        u, v, w = u + 0.45*wu, v + 0.45*wv, w + 0.45*ww
        n1 = 0.7*noise(u+5.3, v+5.3, w+5.3) + 0.3*noise(u*2.3+1.7, v*2.3+1.7, w*2.3+1.7)
        n2 = 0.7*noise(u*1.3+11.1, v*1.3+11.1, w*1.3+11.1) + 0.3*noise(u*2.9+7.7, v*2.9+7.7, w*2.9+7.7)
        idx = np.where(n1 > 0.57, 1, 0); idx = np.where(n2 > 0.63, 2, idx); idx = np.where((n1 < 0.34) & (n2 < 0.46), 3, idx)
        if style == 5:
            idx = np.where(n1 > 0.55, 1, 0); idx = np.where(n2 > 0.66, 2, idx)
            c = 1.3*sc; h = hash3(np.floor(rx/c), np.floor(ry/c), np.floor(rz/c)); cl = noise(rx/(5*sc)+31, ry/(5*sc)+31, rz/(5*sc)+31)
            idx = np.where((h > 0.9) & (cl > 0.55), 3, np.where((h < 0.06) & (cl > 0.5), 0, idx))
        return idx
    if style == 2:
        u, v, w = x/(14*sc), y/(2.4*sc), z/(14*sc)
        warp = noise(u+3.1, v*0.25+3.1, w+3.1)*2.4
        stripe = noise(u*0.9+4, v+warp, w*0.9-2)
        big = noise(x/(12*sc)+21, y/(12*sc)+21, z/(12*sc)+21)
        idx = np.where(big > 0.6, 1, 0); idx = np.where(stripe > 0.6, 2, idx); idx = np.where(stripe > 0.73, 3, idx)
        return idx
    if style == 3:
        m = noise(rx/(7*sc)+8, ry/(7*sc)+8, rz/(7*sc)+8)
        a = noise(rx/(2*sc)+2, ry/(2*sc)+2, rz/(2*sc)+2); b = noise(rx/(2*sc)+31, ry/(2*sc)+31, rz/(2*sc)+31); c = noise(rx/(1.6*sc)+57, ry/(1.6*sc)+57, rz/(1.6*sc)+57)
        idx = np.where((a > 0.62) & (m > 0.4), 1, 0); idx = np.where((b > 0.66) & (m < 0.62), 2, idx); idx = np.where((c > 0.74) & (m > 0.52), 3, idx)
        return idx
    if style == 4:
        ca, sa = 0.819, 0.574
        px, py, pz = ca*x - sa*z, y, sa*x + ca*z
        gx, gy, gz = np.floor((px+0.45*py)/(6*sc)), np.floor(py/(4.5*sc)), np.floor((pz-0.3*px)/(6*sc))
        v = 0.65*noise(gx*0.6+1, gy*0.6+1, gz*0.6+1) + 0.35*hash3(gx, gy, gz)
        idx = np.where(v > 0.6, 1, np.where(v < 0.32, 2, 0))
        rain = fract(x/(1.1*sc) + 0.31*np.floor(z/(1.1*sc)))
        idx = np.where((rain < 0.1) & (noise(x/(3*sc)+9, y*0.4/(3*sc)+9, z/(3*sc)+9) > 0.62), 3, idx)
        return idx
    m = noise(rx/(6*sc)+4, ry/(6*sc)+4, rz/(6*sc)+4)
    a = noise(rx/(1.7*sc)+1.3, ry/(1.7*sc)+1.3, rz/(1.7*sc)+1.3); b = noise(rx/(1.7*sc)+23.7, ry/(1.7*sc)+23.7, rz/(1.7*sc)+23.7); c = noise(rx/(1.3*sc)+51.1, ry/(1.3*sc)+51.1, rz/(1.3*sc)+51.1)
    idx = np.where(a > 0.6-0.1*m, 1, 0); idx = np.where(b > 0.68-0.08*m, 2, idx); idx = np.where((c > 0.76) & (m > 0.35), 3, idx)
    return idx
T = 150; G = 6
img = Image.new('RGB', (G*(T+10)+10, 3*(T+28)+10), (20, 24, 30)); d = ImageDraw.Draw(img)
ys, xs = np.mgrid[0:T, 0:T].astype(float)
for k, (n, st, sc, a, b, c, dd) in enumerate(S):
    # Seitenansicht eines Rumpfes: x waagerecht, y hoch (Modell-Einheiten ~ 0.4 je Bildpunkt)
    X = xs*0.4; Y = (T-ys)*0.4; Z = np.full_like(X, 3.7)
    idx = index(st, sc, X, Y, Z)
    pal = np.array([a, b, c, dd], np.uint8)
    tile = Image.fromarray(pal[idx.astype(int)])
    cx, cy = 10 + (k % G)*(T+10), 10 + (k // G)*(T+28)
    img.paste(tile, (cx, cy)); d.text((cx, cy+T+4), "%d %s" % (k, n), fill=(220, 230, 240))
img.save(sys.argv[1] if len(sys.argv) > 1 else '/tmp/camo_preview.png')
