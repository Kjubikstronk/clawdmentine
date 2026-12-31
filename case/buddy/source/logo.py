"""Sinks the one-colour logo into the back of the case.
Run: python logo.py skin-back.stl print-case-back.svg skin-back-logo.stl   (needs numpy, trimesh, manifold3d)
The SVG may only hold M, L and Z with sizes in mm. The back prints face down, so the logo has to be sunk in, not raised."""
import re,sys,numpy as np,trimesh,manifold3d as M
SINK,DEPTH,MIDDLE_Z=0.6,40.0,19.0      # mm: how deep, where the flat back is, height of the logo's middle
src,svg,out=sys.argv[1:4]; s=open(svg).read()
w,h=map(float,re.search(r'viewBox="0 0 ([\d.]+) ([\d.]+)"',s).groups())
loops=[]
for d in re.findall(r'\sd="([^"]+)"',s):
    assert not re.search(r'[^MLZz\d\s.,-]',d)
    for q in re.split(r'[Zz]',d):
        p=np.array(re.findall(r'-?[\d.]+',q),float).reshape(-1,2)
        if len(p)>2: loops.append(np.c_[p[:,0]-w/2,h/2-p[:,1]])       # as read by someone behind the case: x right, y up
flat=M.CrossSection()
for p in loops:                         # even-odd fill, as in the SVG
    x,y=p.T; c=M.CrossSection([p if (x*np.roll(y,-1)-y*np.roll(x,-1)).sum()>0 else p[::-1]]); flat=(flat-c)+(c-flat)
# x across is reversed when you look at the back; (a,b,c) -> x=-a, y=c, z=b
tool=flat.extrude(20).transform([[-1,0,0,0],[0,0,1,DEPTH-SINK],[0,1,0,MIDDLE_Z]])
m=trimesh.load(src)
body=M.Manifold(M.Mesh(m.vertices.astype(np.float32),m.faces.astype(np.uint32))); assert body.status()==M.Error.NoError
r=body-tool; g=r.to_mesh(); n=trimesh.Trimesh(g.vert_properties[:,:3],g.tri_verts,process=False)
print('logo',w,h,'area',round(flat.area(),1),'loops',len(loops),'watertight',n.is_watertight,'pieces',len(r.decompose()),'body top y',m.bounds.round(2).tolist())
n.export(out)
