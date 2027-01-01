"""Does it all fit? Run: python check.py > check-result.txt. Overlaps are in mm3; anything above 0.05 counts as a clash."""
import numpy as np, trimesh, manifold3d as M, skin, belly as K
bad = []; add = lambda l: M.Manifold.batch_boolean(l, M.OpType.Add); cube = lambda *b: K.box(*b)
def say(ok, *t): print('ok  ' if ok else 'BAD ', *t); (None if ok else bad.append(t))
def vol(a, b): return round((a ^ b).volume(), 3)
def first(f, rng, lim=.02): return next((round(float(s), 2) for s in rng if f(s) > lim), None)
up = np.arange(0, 3, .05)
a, c = skin.skins(); P = K.P; F, B, Wi = K.front(a), K.back(c), K.wires(); S, E = K.screen(), K.chip()
scr, esp = add(list(S.values())), add(list(E.values())); FL = K.FLOOR
print('1. CLOSED')
for n, m in (('front', F), ('back', B)): say(len(m.decompose()) == 1, n, 'is one piece')
T = dict(front=F, back=B, screen=scr, chip=esp, wires=Wi); n = list(T)
for i in range(5):
    for j in range(i):
        if {n[i], n[j]} not in ({'wires', 'screen'}, {'wires', 'chip'}): say(vol(T[n[i]], T[n[j]]) < .05, n[j], 'x', n[i], vol(T[n[i]], T[n[j]]))
print('2. ANTENNA')
u = FL + 3.2; y0 = K.ESP_BACK - P['esp_l']; plastic = F + B; half = P['ant_room']/2
say(vol(cube(-half+.01, half-.01, y0, y0+3, u-3, u), plastic) < .001, 'space of', P['ant_room'], 'wide, 3 deep, 3 high is empty', vol(cube(-half+.01, half-.01, y0, y0+3, u-3, u), plastic))
ant = E['antenna']; sides = [first(lambda s: vol(ant.translate([d*s, 0, 0]), plastic), np.arange(0, 6, .05), .001) for d in (1, -1)]; print('     space beside it, both sides:', sides, ' below:', first(lambda s: vol(ant.translate([0, 0, -s]), plastic), np.arange(0, 6, .05), .001))
for name, v in (('0.6 left', (-.6,0,0)), ('0.6 right', (.6,0,0)), ('1.5 too high', (0,0,1.5)), ('1.5 too low', (0,0,-1.5))):
    say(max(vol(ant.translate([v[0], s, v[2]]), F + B) for s in np.arange(0, 24, .25)) < .001, 'crooked board', name + ', anywhere on its way in: antenna touches nothing of the case')
d = min(np.linalg.norm([max(0, y0 - K.SCREEN_BACK), z]) for z in [-20.04 - (u + 0)]); print('     antenna to the edge of the screen board:', round(d, 1), '(first case about 9)')
print('3. CHIP GOES IN, case open, screen in place')
lat = K.mx(K.latch(P)); stiffF = F - lat + (lat ^ cube(-30, 30, -1, 8, -45, 20))
v = [(s, vol(esp.translate([0, s, 0]), stiffF + scr)) for s in np.arange(0, 26, .5)]; say(max(q for _, q in v) < .05, 'path is clear, worst', max(v, key=lambda t: t[1]))
wide = K.latch(P).translate([K.LATCH + .05, 0, 0])
say(max(vol(E['board'].translate([0, s, 0]) + E['plugs'].translate([0, s, 0]), K.mx(wide)) for s in range(1, 24)) < .05, 'latches open by', K.LATCH, 'let the board by')
say(vol(K.mx(wide ^ cube(-30, 30, 9, 40, -45, 20)), stiffF + scr) < .05, 'latches have room to open')
moves = lambda e, q: dict(back=first(lambda s: vol(e.translate([0, s, 0]), q), up), up=first(lambda s: vol(e.translate([0, 0, s]), q), up), forward=first(lambda s: vol(e.translate([0, -s, 0]), q), up), side=first(lambda s: vol(e.translate([s, 0, 0]), q), up))
m = moves(esp, F); say(None not in m.values(), 'held with the case OPEN, play before it stops:', m)
touch = esp.translate([0, -m['forward']-.05, 0]) ^ F; b = touch.bounding_box(); say(all(min(abs(p.bounding_box()[0]), abs(p.bounding_box()[3])) > 5.45 for p in touch.decompose()), 'pushed forward by the plug it stops only beyond 5.5 from the middle:', [(round(p.bounding_box()[0], 1), round(p.bounding_box()[3], 1)) for p in touch.decompose()])
print('4. CLOSING')
clips = K.mx(K.side(K.clip_profile(P['play'], P['clip_t'], P['hook']), -7, 7)); rest = F + scr + esp
stiff = B - K.mx(cube(21, 29, 3, 26.5, -7.5, 7.5))
v = [(d, vol(stiff.translate([0, d, 0]), rest)) for d in np.arange(.25, 30, .5)]; say(max(q for _, q in v) < .05, 'lid comes down without touching anything but the clips, worst', max(v, key=lambda t: t[1]))
v = [(d, vol(B.translate([0, d, 0]), esp + scr)) for d in np.arange(0, 30, .5)]; say(max(q for _, q in v) < .001, 'lid never touches chip or screen while closing')
v = [d for d in np.arange(.25, 25, .25) if vol(clips.translate([0, d, 0]), F) > .02]; say(max(v) < 6, 'clips press only from', max(v), 'mm open (today: from 8)')
for dx, dz, w in ((0, .5, 'height'), (.5, 0, 'width')): print('     lid 0.5 off in', w, 'is caught at', max(d for d in np.arange(0, 26, .25) if vol(B.translate([dx, d, dz]), F) > .05), 'mm open')
# lid 0.4 off to any side: does it meet chip or antenna?
say(max(vol(B.translate([dx, d, dz]), esp) for d in np.arange(0, 30, 1) for dx in (-.4, .4) for dz in (-.2, .4)) < .001, 'lid held 0.4 off does not reach the chip')
g = first(lambda s: vol(lat ^ cube(-50, 50, 9, 60, -45, 20), B.translate([-s, 0, 0])), up); say(g is not None and .9 < g < K.LATCH, 'closed: a latch may stand', g, 'further out before the back touches it; the board gets free at', K.LATCH)
print('5. TOOTHPICK HOLES')
for n, sg, xs in (('boot', 1, (1.9, 2.1, 3.3)), ('reset', -1, (2.7, 3.3, 3.5))):       # the real board: 2.1 and 3.3
    for x in xs:
        for y in (7.5, 8.0, 9.0):
            q = K.chip({**P, n + '_x': x, 'boot_from_back': y}); tip = q[n].bounding_box()[2]; pick = lambda r, dx=0, dy=0: K.cyl(r, -60, tip - .01, sg*x + dx, K.ESP_BACK - y + dy)
            say(vol(pick(1.0), F + B + scr + add([m for k, m in q.items() if k != n])) < .001, n.upper(), 'at', x, '/', y, ': a 2 mm toothpick goes straight up to it; free around it', min(first(lambda s: vol(pick(1.0, dx*s, dy*s), F), up, .001) or 3 for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))))
print('     from his belly to BOOT:', round(E['boot'].bounding_box()[2] - (F ^ cube(-6, 7, 15, 22, -60, FL)).bounding_box()[2], 1), 'mm; plastic between the two holes', round(K.poke('boot').bounding_box()[0] - K.poke('reset').bounding_box()[3], 1), 'at the mouth')
print('6. BOARDS THAT DIFFER')
for l in (22.4, 22.7, 23.0):
    for t in (.8, 1.0, 1.3):
        q = add(list(K.chip({**P, 'esp_l': l, 'esp_t': t}).values())); say(vol(q, F + B) < .05, l, 'long', t, 'thick fits; play', moves(q, F))
win = K.alongY(K.C.circle(16.2, 96).translate([0, P['window_up']]), -5, 1.6); say(vol(win, F) < .001, 'the lit face (32.4 wide) is free all round')
ring = [round(float(K.P['glass_d']/2 - (K.P['glass_d'] - 2.2)/2 - P['glass_gap']/2 - abs(s)), 2) for s in (P['window_up'],)][0]; say(ring > .1, 'the lip still covers the edge of the glass everywhere, at least', ring)
print('7. USB')
for w, h in ((12.35, 6.5), (14.4, 8.6)):
    q = add(list(K.cable(w, h))); say(vol(q, F + B) < .05, 'plug body', w, 'x', h, 'goes in; lowest corner over the desk', round(min((v[2] - K.STAND - v[1]*np.tan(np.radians(K.LEAN)))*np.cos(np.radians(K.LEAN)) for v in q.to_mesh().vert_properties), 2))
c0 = K.D + K.DEEP; print('     a plug goes', round(c0 - K.ESP_BACK - P['usb_out'], 1), 'mm deep into the back; room behind the screen plugs', round(K.IN + K.DEEP - K.SCREEN_BACK - 16.5, 1))
print('     same lid edge as the first print, for the same front: difference', vol((B - K.back(c, deep=0)) + (K.back(c, deep=0) - B), cube(-60, 60, -5, 23.4, -60, 60)))
for n, z0, z1, gap in (('upper', 8, 14, P['reach_gap']), ('lower', -14, -8, P['reach_gap'] + P['low_ribs'])): rib = B ^ cube(13, 24, 0, 20, z0, z1); w = [vol(S['board'].translate([0, y, 0]), rib) for y in (gap - .1, gap + .1)]; say(w[0] <= 0 and w[1] > 0, n, 'ribs stop', round(gap, 1), 'behind the screen; free width between them', round(2*rib.bounding_box()[0], 1))
n_ = K.mx(K.notch(K.SEAM, K.SEAM+12)); w = first(lambda s: vol(n_ ^ B, K.box(-60, 60, K.SEAM+s, K.SEAM+s+.05, -60, 60)), np.arange(.2, 10, .1), .005); say(w is not None and w < 2.6, 'coin slot in the lid ends', w, 'behind the seam (first print 2.4)')
print('8. PRINTING')
for nme, m, y0 in (('front', F, 0), ('back', B, K.D + K.DEEP)):
    t = K.tm(m); sg = 1 if nme == 'front' else -1; n_ = t.face_normals[:, 1]*sg; area = t.area_faces; cc = t.triangles_center; h = (cc[:, 1] - y0)*sg
    out = np.degrees(np.arcsin(np.clip(-n_, -1, 1))); s = (out > 52) & (h > .3); ins = K.alongY(K.inner(.3), -5, 40)
    print('    ', nme, 'height', round(np.ptp(t.vertices[:, 1]), 1), 'mm; area leaning out more than 52 deg:', round(area[s].sum()), 'mm2')
    p, fi = trimesh.sample.sample_surface(t, 8000, seed=1); dd = -t.face_normals[fi]
    loc, r, _ = t.ray.intersects_location(p + dd*1e-3, dd, multiple_hits=False); w = np.full(len(p), 99.); w[r] = np.linalg.norm(loc - p[r], axis=1)
    print('      surface thinner than 1.2 mm:', round((w < 1.2).mean()*100, 1), '%, thinner than 0.8:', round((w < .8).mean()*100, 1), '%')
    ar = [m.slice(0).area() if 0 else m.transform([[1,0,0,0],[0,0,1,0],[0,sg,0,-y0*sg]]).slice(z).area() for z in np.arange(.2, 12, .4)]; print('      printed area per layer, every 0.4 mm:', [round(x) for x in ar])
print('9. WEIGHT')
pv = (F + B).volume()/1000; m = [(F.volume()*.001, K.tm(F).center_mass), (B.volume()*.001, K.tm(B).center_mass), (scr.volume()*.0018, K.tm(scr).center_mass), (esp.volume()*.0016, K.tm(esp).center_mass)]
M_ = sum(q for q, _ in m); com = sum(q*v for q, v in m)/M_; L = np.radians(K.LEAN); sole = K.tm(F + B).vertices; sole = sole[abs(sole[:, 2] - K.STAND - sole[:, 1]*np.tan(L)) < .05]
f = lambda v: np.array([v[1]*np.cos(L) + (v[2]-K.STAND)*np.sin(L), (v[2]-K.STAND)*np.cos(L) - v[1]*np.sin(L)]); c0 = f(com); e = np.array([f(v)[0] for v in sole])
print('     plastic', round(pv, 1), 'cm3; tips back at', round(np.degrees(np.arctan((e.max()-c0[0])/c0[1])), 1), 'deg, forward at', round(np.degrees(np.arctan((c0[0]-e.min())/c0[1])), 1))
vt = K.tm(F + B).vertices; print('     size: wide', round(np.ptp(vt[:, 0]), 1), 'deep', round(np.ptp(vt[:, 1]), 1), 'high on the desk', round(max(f(v)[1] for v in vt), 1))
print('\nCLASHES:', len(bad)); [print('  ', *b) for b in bad]
