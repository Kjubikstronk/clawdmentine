"""Bake a quarter turn on the plate into the 3MFs, and write the print-ready STLs turned the same way."""
import zipfile,re,trimesh,numpy as np
for f in('buddy','snap'):
    z=zipfile.ZipFile(f'{f}.3mf'); o=zipfile.ZipFile(f'{f}_turned.3mf','w',zipfile.ZIP_DEFLATED)
    for i in z.infolist():
        d=z.read(i)
        if i.filename.endswith('.model'):
            s=d.decode(); assert 'transform' not in s
            s=re.sub(r'<vertex x="([^"]+)" y="([^"]+)"',lambda m:'<vertex x="%.5f" y="%s"'%(180-float(m[2]),m[1]),s); d=s.encode()
            for q in re.split(r'<object ',s)[1:]:
                v=np.array([[float(a) for a in t] for t in re.findall(r'<vertex x="([^"]+)" y="([^"]+)" z="([^"]+)"',q)]); t=np.array([[int(a) for a in t] for t in re.findall(r'<triangle v1="(\d+)" v2="(\d+)" v3="(\d+)"',q)])
                if not len(v): continue
                m=trimesh.Trimesh(v,t); print(f,m.bounds.round(1).tolist(),m.is_watertight,m.body_count,round(m.volume))
                top=m.section([0,0,1],[0,0,20]) if m.bounds[1][2]>30 else None
                if top is not None: print('  slice pieces at z=20:',[(np.ptp(e,axis=0)[:2].round(1).tolist()) for e in top.discrete if np.ptp(e,axis=0).max()<12])
        o.writestr(i.filename,d); 
    print(f,z.namelist()); o.close()
for n in('front','back'):
    m=trimesh.load(f'{n}.stl'); x,y,zz=m.vertices.T
    c=(-1.5)
    a=np.c_[x,-zz,y] if n=='front' else np.c_[x,zz,40-y]      # flat side down
    b=np.c_[-a[:,1],a[:,0],a[:,2]]; b[:,:2]-=(b[:,:2].max(0)+b[:,:2].min(0))/2
    q=trimesh.Trimesh(b,m.faces,process=False); print(n,q.volume>0,q.bounds.round(1).tolist()); q.export(f'{n}-half.stl')
