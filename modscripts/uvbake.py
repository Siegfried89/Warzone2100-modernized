import sys, numpy as np
sys.path.insert(0,'/home/claude/w')
import animpose as ap
def uvmap(pie_path, W, H, frame=None):
    """Rasterisiert alle Ebenen in den Texturraum: je Texel Punkt (Modell, im Bild 'frame' oder lokal), Normale, Ebene"""
    t=open(pie_path,encoding='latin-1').read()
    LV=ap.levels(t)
    pos=np.full((H,W,3),np.nan); nor=np.zeros((H,W,3)); lid=np.full((H,W),-1)
    for li,lv in enumerate(LV):
        P=lv['points']
        if frame is not None and lv['frames']:
            M=ap.frame_matrix(lv['frames'][frame]); P=(M[:3,:3]@P.T).T+M[:3,3]
        # Eckennormalen
        tris=[]
        for l in lv['polys']:
            q=l.split(); c=int(q[1]); idx=[int(x) for x in q[2:2+c]]; uv=[float(x) for x in q[2+c:2+3*c]]
            for a in range(1,c-1):
                tris.append(((idx[0],idx[a],idx[a+1]),(uv[0:2],uv[2*a:2*a+2],uv[2*a+2:2*a+4])))
        vn=np.zeros_like(P)
        for (i0,i1,i2),_ in tris:
            n=np.cross(P[i1]-P[i0],P[i2]-P[i0]); vn[[i0,i1,i2]]+=n
        vn/=np.maximum(np.linalg.norm(vn,axis=1,keepdims=True),1e-9)
        for (ii,uvs) in tris:
            u=np.array([x[0] for x in uvs])*W; v=np.array([x[1] for x in uvs])*H
            x0,x1=int(max(0,np.floor(u.min()))),int(min(W-1,np.ceil(u.max()))); y0,y1=int(max(0,np.floor(v.min()))),int(min(H-1,np.ceil(v.max())))
            den=(v[1]-v[2])*(u[0]-u[2])+(u[2]-u[1])*(v[0]-v[2])
            if abs(den)<1e-9 or x1<x0 or y1<y0: continue
            gx,gy=np.meshgrid(np.arange(x0,x1+1)+.5,np.arange(y0,y1+1)+.5)
            w0=((v[1]-v[2])*(gx-u[2])+(u[2]-u[1])*(gy-v[2]))/den; w1=((v[2]-v[0])*(gx-u[2])+(u[0]-u[2])*(gy-v[2]))/den; w2=1-w0-w1
            ok=(w0>=-0.02)&(w1>=-0.02)&(w2>=-0.02)
            p=w0[...,None]*P[ii[0]]+w1[...,None]*P[ii[1]]+w2[...,None]*P[ii[2]]
            n=w0[...,None]*vn[ii[0]]+w1[...,None]*vn[ii[1]]+w2[...,None]*vn[ii[2]]
            n/=np.maximum(np.linalg.norm(n,axis=-1,keepdims=True),1e-9)
            sp=pos[y0:y1+1,x0:x1+1]; sn=nor[y0:y1+1,x0:x1+1]; sl=lid[y0:y1+1,x0:x1+1]
            sp[ok]=p[ok]; sn[ok]=n[ok]; sl[ok]=li
    return pos,nor,lid
