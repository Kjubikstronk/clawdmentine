"""Outer shape of version 2 (mm). Same recipe as case/buddy/source/skin.py: soft-blended shapes, then
everything that would need support is carved away. x across, y from the face (0) to the back (30), z up,
middle of the screen at x = z = 0."""
import numpy as np, trimesh, manifold3d as M
from skimage.measure import marching_cubes
from concurrent.futures import ThreadPoolExecutor
H = 0.35
HALF_W, TOP, BOTTOM, DEPTH, SEAM = 29.8, 27.7, -33.2, 30.0, 24.0
SLOPE = 35                       # outside slopes lean out at most this many degrees from upright
ROUND, SINK = 12.2, 4.65         # plush corners tuned to meet the 35 deg print slope smoothly
EAR = dict(a=(15.6, 13.5, 25.0), b=(15.6, 16.0, 24.8), r=8.0, blend=4.6)
ARM = dict(a=(27.2, 13.7, 0.2), b=(31.9, 16.3, -7.2), ra=5.1, rb=5.5, blend=5.2)
FOOT_X, FOOT_HALF, FOOT_ROUND, FOOT_BLEND = 16.6, 9.5, 7.5, 4.5
FEET = ((-2.8, 12.2, -40.3), (19.5, DEPTH + 3.8, -38.2))      # front and back: from y, to y, lowest z
GROOVE = 0.35
def ln(*a): return np.sqrt(sum(q * q for q in a))
def smin(a, b, k):
    h = np.maximum(k - np.abs(a - b), 0) / k; return np.minimum(a, b) - h * h * k * .25
def box(p, c, h, r):
    q = [np.abs(p[i] - c[i]) - (h[i] - r) for i in range(3)]
    return ln(*[np.maximum(v, 0) for v in q]) + np.minimum(np.maximum(q[0], np.maximum(q[1], q[2])), 0) - r
def cone_cap(p, a, b, ra, rb):
    d = [b[i] - a[i] for i in range(3)]; L = sum(q * q for q in d)
    t = np.clip(sum((p[i] - a[i]) * d[i] for i in range(3)) / L, 0, 1)
    return ln(*[p[i] - a[i] - t * d[i] for i in range(3)]) - (ra + (rb - ra) * t)
def buddy(p):
    q = (np.abs(p[0]), p[1], p[2])
    d = box(q, (0, DEPTH / 2, (TOP + BOTTOM) / 2), (HALF_W, DEPTH / 2 + SINK, (TOP - BOTTOM) / 2), ROUND)
    d = smin(d, cone_cap(q, EAR['a'], EAR['b'], EAR['r'], EAR['r']), EAR['blend'])
    d = smin(d, cone_cap(q, ARM['a'], ARM['b'], ARM['ra'], ARM['rb']), ARM['blend'])
    for y0, y1, z0 in FEET:
        d = smin(d, box(q, (FOOT_X, (y0 + y1) / 2, (z0 - 20) / 2), (FOOT_HALF, (y1 - y0) / 2, (-20 - z0) / 2), FOOT_ROUND), FOOT_BLEND)
    d = smin(d, box(q, (0, DEPTH - 3, -28.2), (11, 7, 5.4), 3), 4)      # fuller belly edge under the USB opening
    return d + GROOVE * np.clip(1 - np.abs(p[1] - SEAM) / GROOVE, 0, 1)
def grow(a):
    """The most the next layer may be: this one, moved out by tan(SLOPE) of the layer step."""
    p = np.pad(a, 1, mode='edge'); m = p[1:-1, 1:-1]; t = np.tan(np.radians(SLOPE)); c = t * 2 ** -.5; out = m
    f = lambda u, v: p[1 + u:p.shape[0] - 1 + u, 1 + v:p.shape[1] - 1 + v]
    for i, j in ((1, 0), (-1, 0), (0, 1), (0, -1)): out = np.minimum(out, (1-t)*m + t*f(i, j))
    for i in (1, -1):
        for j in (1, -1): out = np.minimum(out, (1-c)**2*m + c*(1-c)*(f(i, 0) + f(0, j)) + c*c*f(i, j))
    return out
def mesh(y0, y1, bed, step):
    x = np.arange(-42, 42 + H, H); z = np.arange(-43, 36, H); n = int(round((y1 - y0) / H)); y = y0 + H * np.arange(n + 1)
    d = buddy([v.astype(np.float32) for v in np.meshgrid(x, y, z, indexing='ij', sparse=True)]).astype(np.float32)
    k = int(round((bed - y0) / H))
    while 0 <= k + step < d.shape[1]: d[:, k + step] = np.maximum(d[:, k + step], grow(d[:, k])); k += step
    d[:, 0] = np.maximum(d[:, 0], H); d[:, -1] = np.maximum(d[:, -1], H)
    v, f, _, _ = marching_cubes(d, 0, spacing=(H,) * 3); v += [x[0], y0, z[0]]
    m = trimesh.Trimesh(v, f)
    if m.volume < 0: m.invert()
    return M.Manifold(M.Mesh(m.vertices.astype(np.float32), m.faces.astype(np.uint32))).simplify(.02)
def skins():
    with ThreadPoolExecutor(2) as e:
        a = e.submit(mesh, -1.4, SEAM + 2.1, 0, 1); b = e.submit(mesh, SEAM - 2.1, DEPTH + 1.75, DEPTH, -1)
        return a.result(), b.result()
