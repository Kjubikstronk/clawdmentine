"""Outer skin of the buddy case. Writes skin-front.stl and skin-back.stl (mm).
Axes: x across, y from the flat face (0) to the back (40), z up, screen centre at x = z = 0.
Change a number, run `python skin.py [grid]`, then rebuild the two halves.
Needs numpy, scikit-image, trimesh, manifold3d."""
import sys, numpy as np, trimesh, manifold3d
from skimage.measure import marching_cubes
H = float(sys.argv[1]) if len(sys.argv) > 1 else 0.35
# ---- looks ----
HALF_W, TOP, BOTTOM, DEPTH, SEAM = 32.5, 29.6, -30.1, 40.0, 21.0   # body
ROUND, SINK = 12.5, 3.66     # edge radius; how much of it the flat front and back cut off
EAR = dict(c=(16.8, 11.8, 26.4), r=8.8, blend=4.5)
ARM = dict(a=(29.8, 12.0, 2.5), b=(35.5, 13.5, -6.5), ra=5.4, rb=6.2, blend=5)
GROOVE = 0.35
FOOT_X, FOOT_HALF, FOOT_BLEND = 17.6, 10.4, 4.5
FOOT_ROUND = 8.5
SOLES = (-37.9, -34.6)        # height of the front and back soles; the desk plane trims them flat
TOL = 0.02                   # how far the triangles may move, to keep the files small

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
    d = smin(d, ln(*[q[i] - EAR['c'][i] for i in range(3)]) - EAR['r'], EAR['blend'])
    d = smin(d, cone_cap(q, ARM['a'], ARM['b'], ARM['ra'], ARM['rb']), ARM['blend'])
    for y0, y1, sole in ((-2.5, 15.2, SOLES[0] - 1), (25.0, DEPTH + 2.5, SOLES[1] - 1)):
        d = smin(d, box(q, (FOOT_X, (y0 + y1) / 2, (sole - 18) / 2), (FOOT_HALF, (y1 - y0) / 2, (-18 - sole) / 2), FOOT_ROUND), FOOT_BLEND)
    d = smin(d, box(q, (0, 37.5, -25.05), (11, 6, 5.05), 4), 4)          # fuller belly edge under the USB opening
    return d + GROOVE * np.clip(1 - np.abs(p[1] - SEAM) / GROOVE, 0, 1)   # soft line at the seam
def grow(a):
    """The layer below, grown by one grid step sideways: a 45 degree slope."""
    p = np.pad(a, 1, mode='edge'); m = p[1:-1, 1:-1]; c = 2 ** -.5
    out = m
    for i, j in ((1, 0), (-1, 0), (0, 1), (0, -1)): out = np.minimum(out, p[1 + i:p.shape[0] - 1 + i, 1 + j:p.shape[1] - 1 + j])
    for i in (1, -1):
        for j in (1, -1):    # a point 0.7 steps along both axes
            f = lambda u, v: p[1 + u:p.shape[0] - 1 + u, 1 + v:p.shape[1] - 1 + v]
            out = np.minimum(out, (1-c)**2 * m + c*(1-c) * (f(i, 0) + f(0, j)) + c*c * f(i, j))
    return out
def printable(d, start, step):
    """Carve whatever would need support when printing layer by layer from index `start`."""
    k = start
    while 0 <= k + step < d.shape[1]:
        d[:, k + step] = np.maximum(d[:, k + step], grow(d[:, k])); k += step
    return d
def mesh(name, y0, y1, bed, step):
    x = np.arange(-46, 46 + H, H); z = np.arange(-46, 40, H); n = int(round((y1 - y0) / H)); y = y0 + H * np.arange(n + 1)
    p = np.meshgrid(x, y, z, indexing='ij', sparse=True)
    d = printable(buddy([v.astype(np.float32) for v in p]).astype(np.float32), int(round((bed - y0) / H)), step)
    d[:, 0] = np.maximum(d[:, 0], H); d[:, -1] = np.maximum(d[:, -1], H)
    d[:, :, 0] = np.maximum(d[:, :, 0], H)
    v, f, _, _ = marching_cubes(d, 0, spacing=(H,) * 3); v += [x[0], y0, z[0]]
    m = trimesh.Trimesh(v, f)
    if m.volume < 0: m.invert()
    s = manifold3d.Manifold(manifold3d.Mesh(m.vertices.astype(np.float32), m.faces.astype(np.uint32))).simplify(TOL).to_mesh()
    s = trimesh.Trimesh(s.vert_properties[:, :3], s.tri_verts)
    print(name, len(f), '->', len(s.faces), 'watertight', s.is_watertight, s.bounds.round(2).tolist())
    s.export(name)
if __name__ == '__main__':
    mesh('skin-front.stl', -1.4, 23.1, 0, 1)
    mesh('skin-back.stl', 18.9, 41.65, DEPTH, -1)
