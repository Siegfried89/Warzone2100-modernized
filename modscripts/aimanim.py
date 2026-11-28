"""aimanim.py OUT - Wunsch 14.11. Punkt 4: zweite Schuss-Animation der Scav-MG-Schuetzen - militaerisch ueber Kimme und Korn zielen.
Aus jeder Schuss-Animation components/bodies/fireknee*.pie entsteht fireknee*-aim.pie: Waffe, Unterarme und Muendungsfeuer auf
Schulter-/Augenhoehe und etwas an den Koerper (Kolben an der Schulter), Oberarme halb mit. Die Engine (component.cpp) nimmt sie fuer
MG-Schuetzen; das schwere MG (BabaHeavyMG) schiesst weiter aus der Huefte (bisherige Animation).   aimanim.py OUT"""
import sys, os, glob
import numpy as np
import re
def parse(path):
    L=open(path,encoding='latin-1').read().split('\n')
    levels=[]; i=0
    while i<len(L):
        l=L[i].strip()
        if l.startswith('LEVEL ') :
            lv={'pts':None,'anim':None,'name':l}
            levels.append(lv)
        elif l.startswith('POINTS') and levels:
            n=int(l.split()[1]); levels[-1]['pts']=np.array([[float(v) for v in L[i+1+k].split()[:3]] for k in range(n)]); i+=n
        elif l.startswith('ANIMOBJECT') and levels:
            t,c,f=map(int,l.split()[1:4]); fr=[]
            for k in range(f):
                v=L[i+1+k].split(); fr.append([float(x) for x in v[:10]])
            levels[-1]['anim']=(t,c,np.array(fr)); levels[-1]['animline']=i; i+=f
        i+=1
    return L,levels
def rx(a):
    c,s=np.cos(a),np.sin(a); return np.array([[1,0,0],[0,c,-s],[0,s,c]])
def ry(a):
    c,s=np.cos(a),np.sin(a); return np.array([[c,0,s],[0,1,0],[-s,0,c]])
def rz(a):
    c,s=np.cos(a),np.sin(a); return np.array([[c,-s,0],[s,c,0],[0,0,1]])
def xform(lv,frame):
    pts=lv['pts']
    if lv['anim'] is None: return pts
    r=lv['anim'][2][frame]
    pos=np.array([r[1],r[3],r[2]])/1000.0
    pitch=np.radians(-r[4]/1000.0); dirr=np.radians(-r[6]/1000.0); roll=np.radians(-r[5]/1000.0)
    R=rx(pitch)@ry(dirr)@rz(roll)
    S=np.array(r[7:10])
    return (R@(pts*S).T).T+pos
OFF={2:(0,2600,800),6:(0,2600,800),3:(0,4600,1100),7:(0,4600,1100),10:(0,4600,1100),11:(0,4600,1100)}   # (x, y, z) in 1/1000
def make(src,dst):
    L,lv=parse(src)
    out=list(L)
    for k,l in enumerate(lv, start=1):
        if k not in OFF: continue
        if l['anim'] is None:
            # Ebene ohne Schluesselbilder (Muendungsfeuer): Punkte direkt verschieben (PIE: x, y = oben, z)
            dx,dy,dz=OFF[k]
            src_lines=[i for i,x in enumerate(out) if x.strip().startswith('POINTS')]
            continue_flag=True
            # die k-te POINTS-Zeile gehoert zu Ebene k
            pi=src_lines[k-1]; n=int(out[pi].split()[1])
            for j in range(n):
                v=out[pi+1+j].split()
                x,y,z=float(v[0]),float(v[1]),float(v[2])
                out[pi+1+j]='\t%.3f %.3f %.3f'%(x+dx/1000.0,y+dy/1000.0,z+dz/1000.0)
            continue
        t,c,fr=l['anim']; i0=l['animline']
        dx,dy,dz=OFF[k]
        for j in range(len(fr)):
            v=out[i0+1+j].split()
            # Datei: frame px py pz (py = Hoehe? -> imdload: pos.y = pz, pos.z = py)
            px,py,pz=int(v[1]),int(v[2]),int(v[3])
            v[1]=str(px+dx); v[3]=str(pz+dy); v[2]=str(py+dz)
            out[i0+1+j]='          '+' '.join(v)
    open(dst,'w',encoding='latin-1',newline='').write('\n'.join(out))

OUT = sys.argv[1]
n = 0
for src in sorted(glob.glob(os.path.join(OUT, "components", "bodies", "fireknee*.pie"))):
    if src.endswith("-aim.pie"):
        continue
    make(src, src[:-4] + "-aim.pie"); n += 1
print("Ziel-Animationen (Kimme und Korn): %d" % n)
