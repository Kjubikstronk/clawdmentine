"""Drawings of the cuts: python cuts.py   (pip install matplotlib)"""
import numpy as np, belly as K, skin, matplotlib; matplotlib.use('Agg'); import matplotlib.pyplot as plt
from matplotlib.path import Path; from matplotlib.patches import PathPatch
a, c = skin.skins(); S, E = K.screen(), K.chip()
P = [(K.front(a), '#f07020'), (K.back(c), '#f8b888'), (S['glass'], '#223'), (S['board'], '#2858c0'), (S['plugs'], '#667')] + [(E[k], v) for k, v in dict(plugs='#aab', board='#2a7a45', usb='#bbb', boot='#fff', reset='#fff', solder='#ccc', antenna='#e01010').items()]
X, Z = [[0,1,0,0],[0,0,1,0],[1,0,0,0]], [[1,0,0,0],[0,-1,0,0],[0,0,-1,0]]
def draw(ax, T, o):
    for m, col in P:
        q = m.transform(T).slice(o).to_polygons()
        if q: ax.add_patch(PathPatch(Path(np.concatenate([np.r_[p, p[:1]] for p in q]), np.concatenate([[1]+[2]*(len(p)-1)+[79] for p in q])), fc=col, ec='#40200c', lw=.7))
    ax.set_aspect('equal'); ax.axis('off')
def dim(ax, p, q, t, dy=.5): ax.annotate('', p, q, arrowprops=dict(arrowstyle='<->', color='#201008', lw=1.6)); ax.text((p[0]+q[0])/2, (p[1]+q[1])/2+dy, t, ha='center', va='bottom', fontsize=15)
def tag(ax, t, at, to): ax.annotate(t, to, at, fontsize=14, va='center', arrowprops=dict(arrowstyle='-', color='#201008', lw=1.2))
f, ax = plt.subplots(1, 2, figsize=(17, 9.4), gridspec_kw=dict(width_ratios=[1, 1.25])); f.patch.set_facecolor('#fbf6ec')
draw(ax[0], X, 2.4); ax[0].set_xlim(-17, 46); ax[0].set_ylim(-43, 32); ax[0].set_title('Cut from the side, through BOOT', fontsize=17)
tag(ax[0], 'screen', (-16, 8), (2.4, 8)); tag(ax[0], 'antenna', (-16, -26), (5, -26)); tag(ax[0], 'lid', (36, 10), (29, 10)); tag(ax[0], 'finger over\nthe chip', (35, -14), (25, -22.5)); tag(ax[0], 'USB socket', (35, -27), (28, -27)); tag(ax[0], 'toothpick hole', (-4, -40), (18.5, -32)); tag(ax[0], 'BOOT', (9.5, -13), (18, -26.6))
draw(ax[1], Z, 26); ax[1].set_xlim(-17, 17); ax[1].set_ylim(-31, 1.5); ax[1].set_title('Around the antenna, seen from the belly', fontsize=17)
dim(ax[1], (-5.5, -9.5), (5.5, -9.5), '11 mm free', -1.5); dim(ax[1], (-3.1, -7.3), (3.7, -7.3), '', 0); ax[1].text(.3, -8.6, '6.8 mm antenna with solder', ha='center', fontsize=12)
tag(ax[1], 'shelf: the board\nstops here', (-16.5, -13), (-7.4, -4.8)); tag(ax[1], 'BOOT', (3.6, -14.5), (2.1, -17.6)); tag(ax[1], 'latch', (13, -14), (10.2, -14)); tag(ax[1], 'hook', (12.5, -29.5), (9.3, -28))
plt.tight_layout(); plt.savefig(K.HERE + '/../images/cuts.png', dpi=75)
