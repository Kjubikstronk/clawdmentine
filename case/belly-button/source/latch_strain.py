"""How much do the latches and clips stretch when they bend? Run: python latch_strain.py
Way 1, beam: the real cross-sections are cut out of the model every 0.1 mm. Way 2, flat finite elements on the same outline.
Stretch does not depend on how stiff the plastic is. Force does: E = 2400 MPa is a guess for PLA across its layers."""
import numpy as np, manifold3d as M, belly as K
from scipy.sparse import coo_matrix; from scipy.sparse.linalg import spsolve
EM = 2400.; XZ = [[1,0,0,0],[0,0,1,0],[0,1,0,0]]
def profile(m, ys):
    """thickness limits in x and height in z of each cut, and the bending stiffness about z"""
    T = m.transform(XZ); r = []
    for y in ys:
        a = i1 = i2 = 0
        c = T.slice(float(y)); b = c.bounds()
        for p in c.to_polygons():
            x, z = p.T; X, Z = np.roll(x, -1), np.roll(z, -1); q = x*Z - X*z; a += q.sum()/2; i1 += (q*(x+X)).sum()/6; i2 += (q*(x*x+x*X+X*X)).sum()/12
        r.append((b[0], b[2], abs(a), abs(i2 - i1*i1/a), abs(i1/a)))
    return np.array(r)
def beam(m, y0, tip, d, inner=True):
    ys = np.arange(y0, tip, .1) + .05; p = profile(m, ys); I = p[:, 3]; far = np.maximum(p[:, 1]-p[:, 4], p[:, 4]-p[:, 0]); arm = tip - ys
    F = d/((arm**2/(EM*I)).sum()*.1); e = F*arm*far/(EM*I); k = e.argmax(); return F, e.max()*100, ys[k]
def fem(m, y0, tip, d, n=10):
    ys = np.linspace(y0, tip, int((tip-y0)/.15)+1); p = profile(m, np.clip(ys, y0+.01, tip-.01)); w = p[:, 2]/(p[:, 1]-p[:, 0]); R = len(ys); s = np.linspace(0, 1, n+1)
    X = np.array([[(p[r, 0] + t*(p[r, 1]-p[r, 0]), ys[r]) for t in s] for r in range(R)]); nid = np.arange(R*(n+1)).reshape(R, n+1)
    nu = .35; D = EM/(1-nu*nu)*np.array([[1,nu,0],[nu,1,0],[0,0,(1-nu)/2]]); g = 3**-.5; I, J, V = [], [], []
    def Bm(c, u, v):
        dN = .25*np.array([[-(1-v),1-v,1+v,-(1+v)],[-(1-u),-(1+u),1+u,1-u]]); Jc = dN @ c; G = np.linalg.solve(Jc, dN); B = np.zeros((3, 8)); B[0, ::2] = G[0]; B[1, 1::2] = G[1]; B[2, ::2] = G[1]; B[2, 1::2] = G[0]; return B, np.linalg.det(Jc)
    # bending in 4-node elements is too stiff, so shear is taken at the middle only
    el = []
    for r in range(R-1):
        for j in range(n):
            q = [nid[r, j], nid[r, j+1], nid[r+1, j+1], nid[r+1, j]]; c = np.array([X[r, j], X[r, j+1], X[r+1, j+1], X[r+1, j]]); dof = np.ravel([(2*a, 2*a+1) for a in q]); k = np.zeros((8, 8)); t = (w[r]+w[r+1])/2; B0, _ = Bm(c, 0, 0)
            for u in (-g, g):
                for v in (-g, g): B, dj = Bm(c, u, v); B[2] = B0[2]; k += B.T @ D @ B * dj * t
            el.append((dof, B0)); I += list(np.repeat(dof, 8)); J += list(np.tile(dof, 8)); V += list(k.ravel())
    N = 2*R*(n+1); A = coo_matrix((V, (I, J)), (N, N)).tocsr(); U = np.zeros(N); load = 2*nid[-1]; fix = np.r_[2*nid[0], 2*nid[0]+1, load]; U[load] = d; free = np.setdiff1d(np.arange(N), fix)
    U[free] = spsolve(A[free][:, free], -(A[free][:, load] @ U[load])); F = (A @ U)[load].sum(); ey = np.array([B[1] @ U[dof] for dof, B in el]).reshape(R-1, n)
    surf = 1.5*ey[:, 0] - .5*ey[:, 1]; k = abs(surf[3:-3]).argmax()+3; return abs(F), abs(surf[k])*100, ys[k]
if __name__ == '__main__':
    P = K.P; tip = K.ESP_BACK + .15; full = K.latch(P) ^ K.box(0, 40, 3.9, tip + .3, -60, 0)
    clean = full - K.box(0, (P['esp_w']+P['esp_gap'])/2 + .005, 0, 60, -60, 0)       # the arm without its hook
    for d, t in ((K.LATCH, 'board in the middle'), (K.LATCH + P['esp_gap']/2, 'board pushed to one side')):
        for n, f in (('beam', beam), ('fem ', fem)): F, e, y = f(clean, 3.9, tip, d); print(f'latch, {t}: bends {d:.1f} mm, {n}: stretch {e:.2f} %, {F:.1f} N per latch, most at y = {y:.1f}')
    c = K.side(K.clip_profile(P['play'], P['clip_t'], P['hook']), -K.CLIP_Z, K.CLIP_Z)
    q = c ^ K.box(0, K.W - P['play'] - .001, 8.0, K.IN - 2.6, -20, 20)                # today's clip bends the same way, 2.0 thick all along
    flip = q.transform([[1,0,0,0],[0,-1,0,K.IN],[0,0,1,0]]); F, e, y = beam(flip, 2.6, 20, P['hook']); p = profile(flip, [3.0])[0]
    print(f'clip: bends {P["hook"]:.1f} mm, beam: stretch {e:.2f} %, {F:.1f} N per clip; its foot is {p[1]-p[0]:.2f} thick and snaps at about {35*p[3]/((p[1]-p[0])/2)/20:.0f} N pushed at the tip (35 MPa across the layers)')
