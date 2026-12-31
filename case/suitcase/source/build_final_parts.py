"""Builds the hinge pin, the name plate and the final top hinge hole of the case.

pip install trimesh manifold3d shapely numpy scipy
Run from case/suitcase. Writes parts/pin.stl, parts/name-plate.stl and parts/case.stl.
All sizes in mm, in the same axes as the other parts. The pin is drawn around its own axis (X -50.8, Y 8).
"""
import numpy as np, trimesh
from shapely import wkt
from shapely.geometry import box
from shapely.ops import unary_union
from trimesh.creation import box as tbox, cylinder, extrude_polygon, revolve

B = trimesh.boolean
U = lambda *a: B.union(a, engine="manifold")
X = lambda *a: B.difference(a, engine="manifold")
rev = lambda pts: revolve(np.array(pts, float), sections=96)
bx = lambda x0, x1, y0, y1, z0, z1: tbox(bounds=[[x0, y0, z0], [x1, y1, z1]])
HX, HY = -50.8, 8.0
SINK, PLAY = 1.6, 0.22                       # how deep the head sits, and room around the pin
LEDGE = 63 - SINK
old_bore = lambda z: 2.65 + 0.5 * (z - 50) / 13.5   # the hole in the printed test frame

# Hinge pin
r0, r1 = old_bore(52) - PLAY, old_bore(63) - PLAY
body = rev([[0, 8.4], [1.7, 8.4], [2.4, 9.4], [2.4, 50.25], [r0, 50.4], [r1, LEDGE], [3.8, LEDGE], [3.8, LEDGE + 1.1], [3.5, LEDGE + 1.4], [0, LEDGE + 1.4]])
bumps = B.intersection([rev([[0, 9.8], [2.4, 9.8], [2.75, 10.8], [2.75, 11.3], [2.4, 11.9], [0, 11.9]]), bx(-4, 4, -1.6, 1.6, 9, 13)], engine="manifold")
end = cylinder(radius=0.8, height=20, sections=48)
end.apply_transform(trimesh.transformations.rotation_matrix(np.pi / 2, [1, 0, 0]))
end.apply_translation([0, 0, 20.2])
pin = X(U(body, bumps), bx(-0.8, 0.8, -9, 9, 0, 20.2), bx(-9, 9, -9, -2, 0, 99), end)
pin.export("parts/pin.stl")

# Case: fill the top hinge ring, then cut the new hole with a pocket for the head
plug = cylinder(radius=3.6, segment=[[HX, HY, 50], [HX, HY, 63]], sections=96)
bore = rev([[0, 49], [2.65 + 0.5 * 0.6 / 13.5, 49], [old_bore(63), LEDGE], [4.1, LEDGE], [4.1, 64], [0, 64]])
bore.apply_translation([HX, HY, 0])
X(U(trimesh.load("parts/case.stl"), plug), bore).export("parts/case.stl")

# Name plate: the door's own text and logo (plate_art.wkt, X and Z in mm), raised by 0.6
art = wkt.loads(open("source/plate_art.wkt").read())
rr = lambda w, h, r: box(-w / 2 + r, 20.6 - h / 2 + r, w / 2 - r, 20.6 + h / 2 - r).buffer(r, quad_segs=16)
out = rr(74, 39.6, 5)
notch = unary_union([box(x - 0.6, z0, x + 0.6, z1) for x in (-31, -19, 19, 31) for z0, z1 in ((39.9, 41), (0, 1.3))])
def up(poly, h, z):
    parts = []
    for g in getattr(poly, "geoms", [poly]):
        m = extrude_polygon(g, h); m.apply_translation([0, 0, z]); parts.append(m)
    return parts
plate = U(*up(out.difference(notch), 1.2, 0), *up(art, 0.7, 1.1), *up(out.difference(rr(71.6, 37.2, 3.8)).difference(notch), 0.7, 1.1))
plate.apply_transform([[1, 0, 0, 0], [0, 0, -1, -5.6], [0, 1, 0, 0], [0, 0, 0, 1]])
plate.export("parts/name-plate.stl")
