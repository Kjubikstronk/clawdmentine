"""Clawdmentine case, "Belly Button". Run: python belly.py   (numpy, scipy, scikit-image, trimesh, manifold3d, shapely)
Writes the two halves and the bought parts (as solid blocks) into ../model, all in the same position.
All sizes in mm. y = 0 is the flat face, y = 30 the flat back, z up, middle of the screen at x = z = 0."""
import re, os, numpy as np, trimesh, manifold3d as M
import skin
HERE = os.path.dirname(os.path.abspath(__file__)); OUT = os.path.join(HERE, '..', 'model')
C = M.CrossSection
N = 96                          # segments of a circle
# ------------------------------------------------------------------ sizes to change after measuring
P = dict(
    esp_w=18.0, esp_gap=0.6,                  # chip board: width (measured) and play in width
    esp_l=22.82, esp_max=23.0,                # length of the real board (measured), and the longest one that must fit
    esp_t=1.27, slot=1.57,                    # thickness (measured), and the room for it. Boards from 0.8 fit, with more play
    boot_x=2.1, boot_from_back=8.0,           # middle of BOOT, from the board's middle and from its USB edge (read from a photo)
    reset_x=3.3, usb_out=2.2,                 # RESET is on the other side; how far the USB socket sticks out (photo)
    ant_w=6.8, ant_l=2.2, ant_x=0.3, ant_h=1.5,   # antenna with its solder: width, length, off the middle (photo); height is a GUESS
    ant_room=11.0,                            # free width at the antenna. The rule after one broke
    boot_h=1.9,                               # how far BOOT sticks out from the board (listing, NOT measured)
    glass_d=35.6, glass_gap=0.9,              # proven
    window_up=0.0,                            # moves the round opening up or down. The first print shows that 0 is right: seen straight on, the screen is in the middle
    hook=1.0, clip_t=2.0, play=0.25,          # proven
    reach_gap=0.2, low_ribs=3.0)              # upper ribs stop this far behind the screen; the lower two stop this much earlier
D, SEAM = 30.0, 24.0
DEEP = 4.0                      # the back is this much deeper than the first print (0 gives that one): room for long jumper cables
IN = 28.0                       # inside of the back wall
W, ROOF, FLOOR = 26.5, 23.6, -28.5         # the floor is 2 lower under the screen than in the first draft: the antenna gets further from the screen's board
FACE = 3.4
LEAN, STAND = 6.0, -39.7
SCREEN_BACK = 1.6 + 2.03 + 1.22 # 4.85
ESP_BACK = 27.0                 # USB edge of the chip's board
LATCH = 1.2                     # how far each latch must bend to let the board by
TAPER = 0.5                     # clips get this much thinner toward the tip, so they bend with less force
CLIP_FOOT = 0.3                 # and this much thicker at the foot: one broke off when the first print was pulled from the plate
LT = (1.6, 1.2)                 # latches: thickness at the root and at the tip. Thinner stretches less and clicks in lighter, see latch_strain.py
POKE = 1.5                      # radius of the two toothpick holes in the belly. A 2 mm toothpick reaches BOOT and RESET anywhere
HOLES = dict(boot=((2.1, 2.9), (18.2, 19.4)), reset=((-3.3, -2.7), (18.2, 19.4)))     # from .. to, in x and y: room for boards that differ

# ------------------------------------------------------------------ helpers
def poly(p):
    p = np.array(p, float); a = (p[:, 0] * np.roll(p[:, 1], -1) - p[:, 1] * np.roll(p[:, 0], -1)).sum()
    return C([p if a > 0 else p[::-1]])
def rrect(w, h, c=(0, 0), r=0):
    return C.square([w, h], True).translate(c) if r <= 0 else C.square([w - 2*r, h - 2*r], True).offset(r, M.JoinType.Round).translate(c)
def alongY(s, y0, y1): return s.extrude(y1 - y0).transform([[1,0,0,0],[0,0,1,y0],[0,1,0,0]])       # drawn in x, z
def alongX(s, x0, x1): return s.extrude(x1 - x0).transform([[0,0,1,x0],[1,0,0,0],[0,1,0,0]])       # drawn in y, z
def alongZ(s, z0, z1): return s.extrude(z1 - z0).translate([0, 0, z0])                             # drawn in x, y
def box(x0, x1, y0, y1, z0, z1): return M.Manifold.cube([x1-x0, y1-y0, z1-z0]).translate([x0, y0, z0])
def mx(m): return m + m.mirror([1, 0, 0])
def inner(g): return rrect(2*(W+g), ROOF-FLOOR+2*g, (0, (ROOF+FLOOR)/2), 8+g)
def loft(s0, s1, y0, y1): return M.Manifold.hull(alongY(s0, y0-.001, y0) + alongY(s1, y1, y1+.001))
def turned(prof, c):                      # solid of revolution about the y axis, prof in (radius, y)
    return poly(prof).revolve(128).transform([[1,0,0,c[0]],[0,0,1,0],[0,1,0,c[1]]])
def cyl(r, z0, z1, x, y, r2=None): return M.Manifold.cylinder(z1-z0, r, r if r2 is None else r2, N).translate([x, y, z0])
desk = alongX(poly([(y, STAND + y*np.tan(np.radians(LEAN))) for y in (-20, 70)] + [(70, -90), (-20, -90)]), -60, 60)
pcb = [(-13,-20.04),(13,-20.04),(18.35,-15.5),(18.35,17),(12,22.7),(-12,22.7),(-18.35,17),(-18.35,-15.5)]

# ------------------------------------------------------------------ bought parts, as solid blocks
def screen():
    g = alongY(C.circle(17.8, N) + rrect(24, 6, (0, -17.3)), 1.6, 3.63)
    b = alongY(poly(pcb), 3.63, SCREEN_BACK)
    tips = M.Manifold()
    for i in range(8): tips += alongY(C.circle(.9, N).translate([-8.89 + 2.54*i, 21.4]), 1.63, 3.63)
    plugs = alongY(rrect(20.3, 2.5, (0, 21.4)), SCREEN_BACK, SCREEN_BACK + 16.5)
    return dict(glass=g, board=b, tips=tips, plugs=plugs)
def chip(p=P):
    b, f = ESP_BACK, FLOOR; L = p['esp_l']; o = p['usb_out']; u = f + 3.2; w = p['esp_w']
    r = dict(board=alongZ(rrect(w, L, (0, b - L/2), .8), u, u + p['esp_t']),
             usb=alongY(rrect(8.9, 3.2, (0, f+1.6), 1.2), b+o-7.35, b+o),
             plugs=mx(box(6.37, 8.87, b-21.55, b-1.25, u+p['esp_t'], u+p['esp_t']+16.5)),
             antenna=box(p['ant_x']-p['ant_w']/2, p['ant_x']+p['ant_w']/2, b-L, b-L+p['ant_l'], u-p['ant_h'], u))
    solder = M.Manifold()                                                         # solder tips of the pins, on the belly side
    for i in range(8): solder += cyl(.35, u-1.6, u+.01, 7.62, b-2.52-2.54*i, .9)
    r['solder'] = mx(solder)
    by = b - p['boot_from_back']
    one = lambda x: box(x-1.5, x+1.5, by-2, by+2, u-p['boot_h']+.4, u) + cyl(.8, u-p['boot_h'], u, x, by)
    r['boot'], r['reset'] = one(p['boot_x']), one(-p['reset_x'])
    return r
def wires():
    """The seven used wires, drawn with a 4 mm bend at each plug."""
    order = [('R',10.2),('L',3.8),('L',6.3),('R',3.8),('R',6.3),('R',8.9),('R',16.5)]  # example positions along the board
    from scipy.interpolate import CubicSpline
    out = M.Manifold(); Y1, Z1 = SCREEN_BACK+16.5, FLOOR+3.2+1.27+16.5
    pinR = [0,1,2,5]; k = {'L':0,'R':0}
    for i in range(7):
        x = -8.89 + 2.54*(i+.5); s = -1 if i < 3 else 1; n = i if i < 3 else pinR[i-3]
        xe, ye = s*7.62, ESP_BACK - 2.5 - 2.54*n
        side = s*(12 + 1.4*(i if i < 3 else 6-i))
        a = np.linspace(0, np.pi/2, 7)
        pts = [(x, Y1-.2, 21.4)] + [(x, Y1+.3+3.9*np.sin(t), 21.4-3.9*(1-np.cos(t))) for t in a]
        pts += [(x*.6+side*.4, Y1+3.6, 12.5), (side, 19.5, 5), (xe*.5+side*.5, ye, 0), (xe, ye, -4), (xe, ye, Z1-.2)]
        pts = np.array(pts); t = np.r_[0, np.cumsum(np.linalg.norm(np.diff(pts, axis=0), axis=1))]
        q = CubicSpline(t, pts)(np.linspace(0, t[-1], 46))
        balls = [M.Manifold.sphere(.7, 12).translate(v) for v in q]
        out += M.Manifold.batch_boolean([M.Manifold.hull(u+v) for u, v in zip(balls, balls[1:])], M.OpType.Add)
    return out

# ------------------------------------------------------------------ front half: holds everything
def clip_profile(g, t, hook, k=None):
    k = CLIP_FOOT if k is None else k              # (y, distance outward from the inner wall); same clip as today's, moved 8 mm forward
    r, i, tip = IN+.5, IN, 5.0
    return [(r,-.6),(12.5,-.6),(11.5,-g),(tip+4.2+g*.625,-g),(tip+4.2-hook*.625,hook),(tip+2.6,hook),(tip,-.9),(tip,-g-t+TAPER),(tip+4.2,-g-t+TAPER),(i-3,-.6-t-k),(i-2.2,-.7-t-k),(i-1.1,-t-1.2-k),(i-.4,-t-1.9-k),(i,-t-2.9-k),(r,-t-2.9-k)]
CLIP_Z = 7.0                               # half the clip's width
def side(prof, z0, z1):                    # (y, outward) profile put on the +x wall
    return alongZ(poly([(W+o, y) for y, o in prof]), z0, z1)
def front(sk, p=P):
    f = sk - box(-60, 60, SEAM, 60, -60, 60) - box(-60, 60, -9, 0, -60, 60) - desk
    f -= loft(inner(-3.5), inner(0), FACE, FACE+3.5) + alongY(inner(0), FACE+3.5, 40)     # the thick face runs into the walls over 3.5 mm
    f -= mx(box(23.6, W, 4.6, 7.2, -CLIP_Z-.3, CLIP_Z+.3))                        # room for the tips of the clips
    # screen: seat and pocket for the solder tips untouched; eased bevel into the flat face, with 0.35 left at the edge so it doesn't end in a single thin layer
    gd = p['glass_d']; r = (gd-2.2)/2
    f -= alongY(C.circle(r, N).translate([0, p['window_up']]), -1, 1.61) + alongY(C.circle(r, N), 1.6, 5) + turned([(0,-1),(r+2.35,-1),(r+1.35,0),(r+.95,.35),(r+.60,.7),(r+.30,1.0),(r,1.25),(r,1.6),(0,1.6)], (0, p['window_up']))
    f -= alongY(C.circle((gd+p['glass_gap'])/2, N), 1.6, 5.3)
    f -= alongY(rrect(27, 10.5, (0, -15.65), 1), 1.6, 3.75)                       # ribbon side, ends 0.6 below the glass
    f -= alongY(rrect(21.6, 5.4, (0, 21.7), 1), 1.2, 5.0) + alongY(rrect(21.6, 5, (0, 17.5)), 1.6, 5.0)
    f -= alongY(poly(pcb).offset(.45, M.JoinType.Miter) ^ inner(0), 3.4, 8)       # bed for the screen's board
    # chip, front end. The middle stays empty for the antenna: 11 wide, open from the floor up to the board.
    # The board stops only with its bare edge, more than 5.5 from the middle. A lip lies on its flat side.
    F = FLOOR; stop_y = ESP_BACK - p['esp_max'] - .15; under, over = F+3.05, F+3.2-.05+p['slot']; a = p['ant_room']/2
    stop = box(-9.3, 9.3, 2, stop_y, F-1, over+.1)
    stop += alongX(poly([(2,-20.5),(7.2,-20.5),(7.2,over+1.6),(5.6,over),(2,over)]), -5.9, 5.9)                       # lip over the flat side, with a slope
    stop += mx(alongX(poly([(2,-20.5),(5.2,-20.5),(5.2,over+.7),(4.5,over),(2,over)]), 5.8, 9.3))                      # shorter where the plugs are
    stop += mx(alongX(poly([(2,F-1),(7.4,F-1),(5.3,F+1.6),(5.3,F+2.4),(4.65,under),(2,under)]), a, 9.3))                # two shelves with ramps
    stop -= box(-a, a, FACE, 12, F, over)                                         # room for the antenna
    f -= box(-a, a, FACE, 12, F, over)
    f += stop - alongY(poly(pcb).offset(.45, M.JoinType.Miter), 3.4, 8) - alongY(rrect(27, 10.5, (0, -15.65), 1), 1.6, 3.75)
    # channels for the clips: they guide the lid first, and the clip only bends for the last few mm
    h = p['hook'] + .35; g = CLIP_Z + .3
    cut = side([(6.2,-.5),(6.2,h),(9.2-h*.625,h),(9.5125,-.5)], -g, g)
    cut += side([(11.0,-.5),(11.0,0),(13.0,h),(30,h),(30,-.5)], -g, g)
    cut += M.Manifold.hull(box(W-.5, W+h, SEAM-1.2, SEAM-1.19, -g, g) + box(W-.5, W+h+.15, SEAM, SEAM+.01, -g-1, g+1))
    f -= mx(cut)
    f -= loft(inner(0), inner(.6), SEAM-.8, SEAM+.01)                             # sloped edge all round, so the lid finds its way
    f += mx(latch(p))
    for n in HOLES: f -= poke(n)
    f -= mx(notch(SEAM-.8, SEAM, 28.2))
    return f
def latch(p, bend=0.0):
    """Arm beside the board with a hook at its end. 1.6 to 1.2 thick, 22 long, prints standing up like today's clips."""
    x0 = (p['esp_w'] + p['esp_gap'])/2; x1 = x0 + LT[0]; xt = x0 + LT[1]; F = FLOOR; b = ESP_BACK; tip = p['esp_w']/2 - LATCH
    lo, mid, hi = F+.6, F+5.6, F+7.9
    arm = alongX(poly([(3.2,lo),(3.2,mid),(5.6,mid),(8.2,hi),(b+1.6,hi),(b+1.6,lo)]), x0, x1)
    arm = arm ^ alongZ(poly([(x0,3),(x0,b+2),(xt,b+2),(xt,b),(x1,8),(x1,3)]), F, hi+1)
    arm += M.Manifold.hull(box(x1-.1, x1+1.4, 3.2, 6.0, lo, mid) + box(x1-.1, x1, 3.2, 9.0, lo, mid))   # root
    hook = alongZ(poly([(x0+.1,b+.15),(tip,b+.15),(tip,b+.6),(x0,b+1.6),(x0+.1,b+1.6)]), lo, hi)
    over = alongZ(poly([(x0+.1,b-.85),(x0,b-.85),(tip,b-.7),(tip,b+.2),(x0+.1,b+.2)]), F+3.2+p['slot']-.05, hi)             # reaches over the board's corner
    return arm + hook + over
def notch(y0, y1, x=27.6): return box(x, 40, y0, y1, -21, -10)                          # coin slot at the seam, behind the arms

# ------------------------------------------------------------------ back half: only a lid
def back(sk, p=P, logo=True, deep=None):
    """The back of the first print, cut behind the seam and pulled apart there. So it fits the same front, and ribs, clips and finger reach as far as before."""
    b = slim_back(sk, p, logo); deep = DEEP if deep is None else deep; cut = SEAM + 1.0
    if not deep: return b
    mid = b.transform([[1,0,0,0],[0,0,1,0],[0,1,0,0]]).slice(cut)
    b = b.trim_by_plane([0, -1, 0], -cut) + alongY(mid, cut-.001, cut+deep+.001) + b.trim_by_plane([0, 1, 0], cut).translate([0, deep, 0]) - desk
    whole = alongY(sk.transform([[1,0,0,0],[0,0,1,0],[0,1,0,0]]).slice(cut), SEAM+2.4, cut+deep) + (sk.translate([0, deep, 0]) ^ box(-60, 60, cut+deep-.01, 60, -60, 60))
    b += mx(notch(SEAM+2.4, SEAM+2.4+deep+.01)) ^ whole                             # the coin slot keeps its width, or a coin can't twist in it
    F, I, u = FLOOR, IN + deep, ESP_BACK + 2.1                                     # u: a plug's body must come in this far, to the mouth of the socket
    b += alongX(poly([(I+.5,F+6),(23.5,F+6),(23.5,F+7),(I-3,F+6+(I-3-23.5)*.55+1),(I,F+6+(I-23.5)*.55+2.5),(I+.5,F+6+(I-23.5)*.55+2.5)]), -4, 4)     # the finger is longer now, so thicker toward its foot
    t = p['clip_t'] + CLIP_FOOT                                                    # the clips bend from the same height as in the first print, so they click the same
    b += mx(side([(IN,1.5),(IN,-.6),(24.9,-.6),(24.9,-.6-t),(IN-2.2,-.7-t),(IN-1.1,-t-1.2),(IN-.4,-t-1.9),(IN,-t-2.9),(I+.5,-t-2.9),(I+.5,1.5)], -CLIP_Z, CLIP_Z))
    b -= alongY(rrect(15, 9.2, (0, F+1.6), 3), u, I+.1) + alongX(poly([(u+.1,F-3.0),(u+.1,F-.4),(u-2.6,F-.4)]), -7.5, 7.5)
    return b - alongX(poly([(I,F+4),(I,F+6.8),(u+.3,F+6.8),(u-1.5,F+4.85),(u-1.5,F+4)]), -7.5, 7.5)
def slim_back(sk, p=P, logo=True):
    g = p['play']; F = FLOOR; rim_t = g + 1.6
    b = sk - box(-60, 60, -9, SEAM, -60, 60) - box(-60, 60, D, 60, -60, 60) - desk
    b -= alongY(inner(0), 0, IN-3.5) + loft(inner(0), inner(-3.5), IN-3.5, IN)     # the back wall runs into the sides over 3.5 mm
    ring = (alongY(inner(-g) - inner(-rim_t), 22.0, IN) + alongY(inner(.5) - inner(-rim_t), SEAM+.0, IN+.3))
    ring -= (alongY(inner(1), 21, 22.8) - loft(inner(-g-.7), inner(-g), 21.99, 22.8))
    ring -= box(-12, 12, 0, IN, 15, 40)                                           # screen wires
    ring -= box(-14.6, 14.6, 0, IN, -40, F+4)                                     # chip and latches
    ring -= mx(box(20, W-0.0, 0, IN, -CLIP_Z-.6, CLIP_Z+.6)) + mx(box(20, 40, 0, SEAM, -CLIP_Z-.6, CLIP_Z+.6))
    b += ring
    b += mx(side(clip_profile(g, p['clip_t'], p['hook']), -CLIP_Z, CLIP_Z))
    end = SCREEN_BACK + p['reach_gap']
    # ribs: close to the edge of the screen's board, with a slanted tip, so they push cables toward the middle instead of pinning them
    rib = alongZ(poly([(16.2,IN+.5),(16.2,end+5),(17,end),(18.5,end),(23.6,22),(24.7,24.2),(24.7,IN+.5)]), 9.8, 12.2)
    low = rib.mirror([0,0,1]) - box(0, 60, -5, end+p['low_ribs'], -60, 0)           # the lower two are shorter: at full length they kept the real back from clicking shut
    b += mx(rib + low)
    # finger over the chip, same as today
    b += alongX(poly([(IN+.5,F+6.8),(IN,F+6.8),(IN-1.8,F+4.85),(IN-5.5,F+4.85),(IN-6.5,F+5.5),(IN-6.5,F+7),(IN-2.8,F+7),(IN,F+9.8),(IN+.5,F+9.8)]), -4, 4)
    # blocks outside the latches: with the lid on, the latches can't open
    # On a photo of the first build the latches stood further out than drawn, 0.4 was tight. Now 1.1, still less than the 1.2 that lets the board go
    x1 = (p['esp_w']+p['esp_gap'])/2 + LT[1] + 1.15                               # inner side of the blocks + .05
    b += mx(alongZ(poly([(x1-.05,IN+.5),(x1-.05,24.4),(x1+1.2,23.0),(x1+3.6,23.0),(x1+3.6,IN+.5)]), F+.25, F+7.1) + box(x1-.05, x1+3.6, SEAM+.4, IN+.5, F-.6, F+7.1))
    b -= mx(box(6.8, x1-.05, 20, ESP_BACK+1.9, F+.2, F+8.3))                       # room for the hooks
    # USB: straight through, and the socket's mouth ends 1.8 inside the back
    b -= alongY(rrect(15, 9.2, (0, F+1.6), 3), IN, D+1)
    b -= box(-7.5, 7.5, 20, IN+.1, F-.5, F+4.8)
    b -= alongX(poly([(IN+.1,F-3.1),(IN+.1,F-.4),(IN-2.7,F-.4)]), -7.5, 7.5)       # slope instead of a 15 mm bridge over the opening
    for a in (-44,-22,0,22,44):
        s, c = np.sin(np.radians(a)), np.cos(np.radians(a)); q = lambda r, d: C.circle(d/2, N).translate([r*s, r*c-17.0])
        b -= alongY(C.batch_hull([q(7.2,2.2), q(18.2,2.6)]), IN-.2, D+1)
    b -= mx(notch(SEAM, SEAM+2.4))
    if logo:
        s = open(os.path.join(HERE, 'print-case-back.svg')).read(); w, h = map(float, re.search(r'viewBox="0 0 ([\d.]+) ([\d.]+)"', s).groups()); flat = C()
        for d in re.findall(r'\sd="([^"]+)"', s):
            for q in re.split('[Zz]', d):
                v = np.array(re.findall(r'-?[\d.]+', q), float).reshape(-1, 2)
                if len(v) > 2: c = poly(np.c_[v[:,0]-w/2, h/2-v[:,1]]); flat = (flat-c)+(c-flat)
        b -= flat.extrude(9).transform([[-1,0,0,0],[0,0,1,D-.6],[0,1,0,15.6]])
    return b

# ------------------------------------------------------------------ toothpick holes for BOOT and RESET
def poke(n, r=POKE):
    (x0, x1), (y0, y1) = HOLES[n]; F = FLOOR
    c = lambda r, z0, z1, r2=None: M.Manifold.hull(M.Manifold.batch_boolean([cyl(r, z0, z1, x, y, r2) for x in (x0, x1) for y in (y0, y1)], M.OpType.Add))
    return c(r, -60, F+.01) + c(r+.4, F-6.2, F-5.7, r) + c(r+.4, -60, F-6.19)      # with a small slope at the mouth, so the toothpick finds its way
def cable(w=12.35, h=6.5):                  # biggest plug body the USB-C standard allows; pass 14.4, 8.6 for a fat one
    y = ESP_BACK + P['usb_out'] + .1
    return alongY(rrect(w, h, (0, FLOOR+1.6), 3), y, y+35), alongY(rrect(8.3, 2.5, (0, FLOOR+1.6), 1.2), y-6.5, y)

def tm(m):
    g = m.to_mesh(); return trimesh.Trimesh(g.vert_properties[:, :3], g.tri_verts, process=False)
if __name__ == '__main__':
    a, c = skin.skins(); os.makedirs(OUT, exist_ok=True)
    parts = dict(front=front(a), back=back(c), wires=wires())
    parts.update({'screen-'+k: v for k, v in screen().items()}); parts.update({'chip-'+k: v for k, v in chip().items()})
    for n, m in parts.items():
        assert m.status() == M.Error.NoError; t = tm(m); t.export(f'{OUT}/{n}.stl')
        print(f'{n:14s} pieces {len(m.decompose())} watertight {t.is_watertight} volume {m.volume()/1000:.2f} cm3', t.bounds.round(1).tolist())
    # turned for printing: front half face down, back half on its back
    PR = os.path.join(HERE, '..', 'print'); os.makedirs(PR, exist_ok=True)
    face, back_ = [[1,0,0,0],[0,0,-1,0],[0,1,0,0]], [[1,0,0,0],[0,0,1,0],[0,-1,0,D+DEEP]]
    up = {'front-half': parts['front'].transform(face), 'back-half': parts['back'].transform(back_), 'back-half-slim': back(c, deep=0).transform([[1,0,0,0],[0,0,1,0],[0,-1,0,D]])}
    at = {'front-half': (90, 47), 'back-half': (90, 129)}     # places on the 180 x 180 plate
    scene = trimesh.Scene()
    for n, m in up.items():
        b = m.bounding_box(); m = m.translate([0, 0, -b[2]]); c = ((b[0]+b[3])/2, (b[1]+b[4])/2)
        t = tm(m); t.merge_vertices(); assert t.is_watertight; t.export(f'{PR}/{n}.stl')
        if n not in at: continue
        t = tm(m.translate([at[n][0]-c[0], at[n][1]-c[1], 0])); t.merge_vertices(); t.metadata['name'] = n; scene.add_geometry(t, node_name=n, geom_name=n)
    scene.export(f'{PR}/belly-button.3mf')
    m = up['back-half']; b = m.bounding_box(); t = tm(m.translate([90-(b[0]+b[3])/2, 90-(b[1]+b[4])/2, -b[2]])); t.merge_vertices(); one = trimesh.Scene()     # only the back, for a new one
    one.add_geometry(t, node_name='back-half', geom_name='back-half'); one.export(f'{PR}/back-half-only.3mf')
