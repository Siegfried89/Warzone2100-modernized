"""mftable.py - (Wunsch 20.11. 23:03 "ALLE Texturenzuweisungen 1:1 mit MF ... Nicht mehr milAgro oder Neuropa Teile mit blauer rimtech
Textur"): die Teiletabelle von Metal Fatigue selbst (objinfo.tbd, Anfang des Datenblocks). Je Teilsorte verweist MF auf seine Netzgruppen
(GRP in RobotParts<Datei>.tbd): Arme 6 Verweise = [links X, Y, Z], [rechts X, Y, Z]; Beine und Torsos je 3 = X, Y, Z
(X = Rimtech, Y = Mil-Agro, Z = Neuropa; 22 Arm-, 16 Bein-, 13 Torso-Sorten). Daraus: (Datei, GRP-Chunk) -> [(Art, Konzern 0..2, Seite)],
Seite 0 = links (-x), 1 = rechts (+x). Vorher wurden Art/Konzern aus der Form geraten (mfskel/arm_corps) - falsch u. a. bei den Beinen mit
Waffe (Laser, PowerPulse, DrunkMissile, Armor, HighSpeed Neuropa = "Arme"), dem Haubitzen-Torso und der Plasmakanone (X/Y)."""
import sys,struct,json,glob,os,zlib
SRC='/home/claude/w/mf_src'
def chunks(fn):
    d=open(fn,'rb').read();p=12;ch={}
    while p+8<=len(d):
        cid=d[p:p+4];sz=struct.unpack('<I',d[p+4:p+8])[0];ch[cid.decode()]=d[p+8:p+8+sz];p+=8+sz+(sz&1)
    return ch
def table(b):
    n=struct.unpack_from('<I',b,0)[0]
    return [struct.unpack_from('<II',b,4+8*k) for k in range(n)]
GRP=0xd9228448
def build():
    OWN={}
    for fn in sorted(glob.glob(SRC+'/RobotParts*.tbd')):
        c=chunks(fn);T=table(c['TYPE']);I=table(c['IMPT'])
        tobj={o:(k,t) for k,(t,o) in enumerate(T)}
        f=os.path.basename(fn)[10:-4]
        for hx,o in I:
            if o in tobj and tobj[o][1]==GRP: OWN[hx]=(f,tobj[o][0])
    ch=chunks(SRC+'/objinfo.tbd')
    REFAT={o:hx for hx,o in table(ch['EXPT'])}
    addrs=sorted(a for a,hx in REFAT.items() if hx in OWN)
    runs=[];cur=[]
    for a in addrs:
        if cur and a-cur[-1]==4: cur.append(a)
        else:
            if cur: runs.append(cur)
            cur=[a]
    runs.append(cur)
    TAB={};n3=0
    for r in runs:
        refs=[OWN[REFAT[a]] for a in r]
        if len(r)==6:
            for i,(f,k) in enumerate(refs): TAB.setdefault((f,k),[]).append(('arm',i%3,i//3))
        elif len(r)==3:
            kind='leg' if n3<16 else 'torso'; n3+=1
            for i,(f,k) in enumerate(refs): TAB.setdefault((f,k),[]).append((kind,i,0))
    return TAB,runs


if __name__=='__main__':
    TAB,runs=build()
    import collections
    print(len(TAB),'Netzgruppen;',dict(collections.Counter(v[0][0] for v in TAB.values())))
