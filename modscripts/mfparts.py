"""Modulare Combot-Teile: je Teilgruppe eigene PIEs + Atlas, Skelett-Offsets und echte MF-Animationen als Daten.
mfparts.py OUT  ->  OUT/components/bodies/mfp_*.pie, OUT/texpages/page-9xx-*.png, OUT/mfmodular/parts.json, anims.json,
                    OUT/features/mfp_*.pie (abgeschlagene Teile), OUT/components/bodies/mfproxy.pie (Huellkoerper)"""
import sys,os,json,glob,struct,re,math;sys.path.insert(0,'/home/claude/w/mf_src');sys.path.insert(0,'/home/claude/exe');sys.path.insert(0,'/home/claude/w')
import numpy as np,tbd,pieout,mfskel as M,anim
import mftable
import mfunit   # (21.11.) echte MF-Teilwerte (Trefferpunkte, Schilde, Nahkampfschaden, Takt, Treffsicherheit)
# (Wunsch 20.11. 23:03 "ALLE Texturenzuweisungen 1:1 mit MF ... Nicht mehr milAgro oder Neuropa Teile mit blauer rimtech Textur"):
# Art (Torso/Beine/Arm), Konzern und Seite jeder Netzgruppe kommen aus der Teiletabelle von MF selbst (objinfo.tbd, siehe mftable.py)
MFTAB,_=mftable.build()
def reclass(f,F):
    first={g[1]:g[0] for g in M.groups(F['T']) if len(g)>1};tmp=[]
    for kind in ('torso','leg','arm'):
        for g in F['cls'][kind]:
            k=first.get(g['ks'][0]);t=MFTAB.get((f,k))
            if not t:print('  ! nicht in der MF-Teiletabelle (weggelassen):',f,k,kind);continue
            tk,corp,side=t[0];g['grp']=k
            # dieselbe Netzgruppe fuer alle drei Konzerne (MF: Hedoth-/Alien-Teile, MultiClaw, ProtoBlast) -> Konzern -1
            g['corp']=corp if len({c for _,c,_ in t})==1 else -1
            if tk=='arm':g['side']=1 if side==1 else -1
            else:g.pop('side',None)
            tmp.append((k,tk,g))
    F['cls']={'torso':[],'leg':[],'arm':[]}
    for k,tk,g in sorted(tmp,key=lambda x:x[0]):F['cls'][tk].append(g)
    return F
OUT=sys.argv[1];SC=2.6   # (16.11. 18:27) Combots waren "winzig" - 1.8 -> 2.6
# (19.11. 23:00 "Die Groessenordnung auch" - MF-Bild: Panzer stehen an den Fuessen der Combots): im Spiel 1,6-fach angezeigt (Engine, parts.json
# "show"); Huellkoerper (Auswahl, Treffer, Waffenanker) waechst mit; die Baustation zeigt sie weiter in der gewohnten Groesse
SHOW=1.6
P=tbd.palettes('/home/claude/w/mf_src/GobjectPalettes.tbd')[7]
# (Wunsch 16.11. 21:25/21:41) Original-MF-Farben je Konzern - Teilvariante gi%3: 0 = Rimtech (X, blau/creme), 1 = Mil-Agro (Y, rot/grau),
# 2 = Neuropa (Z, lila-grau/oliv). Paletten aus GobjectPalettes.tbd (Spielerfarben-Saetze 6-13 / 14-21 / 22-29), passend zu den MF-Bildern.
_PALS=tbd.palettes('/home/claude/w/mf_src/GobjectPalettes.tbd')
# (16.11. 22:50 "Die Texturen sind falsch zugewiesen"): je Combot einheitlich - Teamfarben-Rampe (1..127) = Spielerfarbe (tcmask, wie
# in MF), Zweitfarbe (128..225) = Schema des Konzerns, dem das Teil gehoert (Rimtech creme, Mil-Agro grau, Neuropa oliv; Paletten 6/14/22)
# (19.11. 15:17 "Texturen passen nicht zu den MF Fraktionen"): 14/22 waren die BLAUEN Spielerfarben-Saetze von Mil-Agro/Neuropa.
# Konzernfarben wie auf den MF-Bildern: Rimtech blau/creme (6), Mil-Agro ROT/grau (15), Neuropa LILA/oliv (24)
CORP_PAL={0:_PALS[6],1:_PALS[15],2:_PALS[24]}
CORP_NAME={0:'Rimtech',1:'Mil-Agro',2:'Neuropa',-1:'Hedoth'}
# (Wunsch 16.11. 21:41) Neuropa "Hedoth": das Auge leuchtet lila (in MF-Palette gruen: Indizes 236-239) -> lila Rampe
EYE_IDX=(236,237,238,239)
_np=[tuple(c) for c in CORP_PAL[2]]
for _i,_c in zip(EYE_IDX,((96,18,150,255),(176,80,250,255),(205,130,255,255),(236,200,255,255))):_np[_i]=_c
CORP_PAL[2]=_np
# (19.11. 23:59 / 20.11. 00:54) Konzernfarben nach dem MF-Bild des Nutzers: hdtex.promo_palette, nach Nutzung gewichtet (vor der Hauptschleife)
# (16.11. 21:41) hochaufgeloeste Texturen (3x, Panzerplatten/Glanz) ohne Teamfarben-Maske - Konzernfarben wie auf den MF-Bildern
import hdtex
pieout.TS=128   # (19.11. 23:59) feinere Vorlage fuer mfretex.py (die Seiten werden dort neu gebacken und danach entfernt)
# (Wunsch 17.11. 14:22 "Die Combots aus MF sollen nicht mit der WZ Farbmaske der Spielerfarbe ueberschrieben werden"): keine
# Teamfarben-Rampe/tcmask mehr - die Rampe 1..127 behaelt die Originalfarbe des Konzerns (Rimtech blau, Mil-Agro rot, Neuropa lila)
# for _c in (0,1,2):CORP_PAL[_c]=hdtex.team_palette(CORP_PAL[_c],_PALS[7])
PD=os.path.join(OUT,'components','bodies');TP=os.path.join(OUT,'texpages');MD=os.path.join(OUT,'mfmodular');FD=os.path.join(OUT,'features')
for d in (PD,TP,MD,FD):os.makedirs(d,exist_ok=True)
v3=lambda v:[round(float(x),4) for x in v]
C=np.array([[1,0,0],[0,0,1],[0,-1,0]],float)   # MF (x,y,z) -> Modell (x,z,-y)
pretty=lambda f:re.sub(r'(?<!^)(?=[A-Z])',' ',f)

# ---------- Arm-Knochenzuordnung (+x/-x) ----------
_B=M.load_file('/home/claude/w/mf_src/RobotPartsBasic.tbd');_AB=anim.load_anims('/home/claude/w/mf_src/RobotPartsBasic.tbd');_W=_AB[0]
def _spec(t,l,a,ab):return dict(lo=M.leg_offsets(l),to=M.torso_offsets(t),aR=M.arm_offsets(a),aL=M.arm_offsets(a),armbones=ab)
_sp=_spec(_B['cls']['torso'][0],_B['cls']['leg'][0],_B['cls']['arm'][0],((9,10,11),(12,13,14)))
_ya=[];_yl=[]
for fr in range(_W['nf']):
    T=M.pose(_sp,_W['ang'][fr],_W['pos'][fr]);_ya.append(T[11][1][1]);_yl.append(T[3][1][1])
ARMB=((9,10,11),(12,13,14)) if np.corrcoef(_ya,_yl)[0,1]<0 else ((12,13,14),(9,10,11))
print('Arm-Knochen (+x,-x):',ARMB)

# ---------- Werte je Teil ----------
MELEE={'Axe':110,'KatanaSword':90,'LaserSword':100,'HammerHand':130,'PowerFist':120,'BladeArm':80,'MultiClaw':85,'RotaryBlade':95,'ElectroGrip':70,
       'Alien':80}   # (20.11.) Hedoth-Grundarm: Klaue (MF: kein Schuss-Klang)
RANGED={'Basic':(20,'BabaMG'),'GattlingGun':(14,'BabaHeavyMG'),'HomingMissile':(45,'BabaRocket'),'LongMissile':(60,'BabaRocket'),'DrunkMissile':(35,'BabaRocket'),
        'Howitzer':(75,'BabaCannon'),'Flak':(30,'BabaCannon'),'CarpetBomb':(55,'BabaCannon'),'PlasmaCannon':(70,'BabaCannon'),'EnergyBlaster':(40,'BabaMG'),
        'Laser':(38,'BabaMG'),'SniperLaser':(85,'BabaMG'),'PowerGun':(30,'BabaMG'),'PowerPulse':(36,'BabaMG'),'ProtoBlast':(40,'BabaMG'),'BlastPulse':(44,'BabaMG'),
        'Tracer':(22,'BabaMG'),'EMP':(15,'BabaMG')}
SHIELD={'Shield':25,'PowerShield':40,'EnergyShield':35,'ForceField':50}
ABIL={'SelfRepair':'repair','JetPack':'fly','JumpJet':'jump','Camo':'cloak','Sonar':'sonar','Recon':'recon','HTHupgrade':'hth','Steady':'steady','ForceField':'forcefield','HighStrength':'strength'}
LEGSPEED={'HighSpeed':110,'JetPack':100,'JumpJet':95,'HighStrength':62,'Armor':66}
def vol(g):
    d=g['mx']-g['mn'];return float(abs(d[0]*d[1]*d[2]))**(1/3)
def torso_st(f,g):
    v=vol(g);hp=int(240+v*20);ak=12+int(v);ah=10+int(v*0.8)
    if f=='HighStrength':hp=int(hp*1.4)
    if f=='Armor':ak+=14;ah+=10
    if f in SHIELD:ak+=SHIELD[f]//5
    return dict(hp=hp,ak=ak,ah=ah)
def leg_st(f,g):
    return dict(spd=LEGSPEED.get(f,75),hp=50)
def arm_st(f):
    if f in MELEE:return dict(dmg=MELEE[f],rng=192,melee=1,base='BabaMG')
    if f in SHIELD:return dict(dmg=15,rng=192,melee=1,base='BabaMG',blk=SHIELD[f])
    d,b=RANGED.get(f,(20,'BabaMG'));return dict(dmg=d,rng=384,melee=0,base=b)

# ---------- (16.11. 22:51) Arme vollstaendig: Konzern je Armgruppe ueber die Form des Oberarms (wie RobotPartsBasic: 0..2 rechts,
# 3..5 links, Konzern = gi%3), fehlende Gelenk-Abstaende aus dem MF-Standardskelett, Anbauteile (Klingen usw.) an die Hand ----------
def _bbox(F,k):
    V=np.array([v[:3] for x in F['O'][k]['meshes'] for v in x['V']]);return np.r_[V.min(0),V.max(0)]
_ARMREF=[(g['side'],_bbox(_B,g['ks'][0]),gi%3) for gi,g in enumerate(_B['cls']['arm'][:6])]
def arm_corp(F,g):
    bb=_bbox(F,g['ks'][0]);c=[r for r in _ARMREF if r[0]==g['side']] or _ARMREF
    return min(c,key=lambda r:float(np.abs(r[1]-bb).sum()))[2]
def arm_corps(F):
    """Konzern je Arm-Gruppe einer Datei. Erst Abgleich des Oberarms mit den Grundarmen; bekommen dabei drei gleich gebaute Arme
    derselben Seite denselben Konzern (Waffenarme mit eigenem Oberarm, z. B. Laser/Drunk Missile/Howitzer: je Konzern ein Arm),
    gilt die Reihenfolge Rimtech, Mil-Agro, Neuropa (wie bei den Torsos T0..T2)."""
    A=F['cls']['arm'];c=[arm_corp(F,g) for g in A]
    sig={}
    for i,g in enumerate(A):sig.setdefault((g['side'],len(g['ks'])),[]).append(i)
    for ix in sig.values():
        if len(ix)%3==0 and len(set(c[i] for i in ix))<len(ix):
            for n,i in enumerate(ix):c[i]=n%3
    return c
RIG={1:[(1.0,0.1,-4.8),(0.0,-0.2,-5.7),(-0.2,-0.9,-2.5)],-1:[(-0.8,0.1,-4.9),(0.0,-0.2,-5.7),(0.2,-0.9,-2.5)]}
def _ok(q):return q is not None and float(np.abs(np.array(q)).max())<8.0
def arm_chain(g):
    out=[]
    for i in range(3):
        k=g['ks'][i] if i<len(g['ks']) else None
        q=g['q'].get(k) if k is not None else None
        out.append(np.array(q[0],float) if q and _ok(q[0]) else np.array(RIG[g['side']][i],float))
    return out
def arm_attach(g):
    """Anbau-Offsets (weitere Quads nach dem Gelenk-Quad) je Elternteil: [(parent, offset)]"""
    out=[]
    for i,k in enumerate(g['ks'][:3]):
        for q in (g['q'].get(k) or [])[1:]:out.append((i,np.array(q,float)))
    return out

# ---------- Teile exportieren ----------
parts=[];page_no=900;ANIMS={};first_page=None
def pie_text(pts,polys,page):
    L=['PIE 3','TYPE 10200','INTERPOLATE 0','TEXTURE 0 %s 0 0'%page,'SPECULARMAP 0 %s'%page.replace('.png','_sm.png'),'LEVELS 1','LEVEL 1','POINTS %d'%len(pts)]+['\t%.2f %.2f %.2f'%tuple(p) for p in pts]
    pl=[]
    for tri,q in polys:
        pl.append('\t200 3 %d %d %d %.5f %.5f %.5f %.5f %.5f %.5f'%(tri[0],tri[1],tri[2],q[0][0],q[0][1],q[1][0],q[1][1],q[2][0],q[2][1]))
        pl.append('\t200 3 %d %d %d %.5f %.5f %.5f %.5f %.5f %.5f'%(tri[0],tri[2],tri[1],q[0][0],q[0][1],q[2][0],q[2][1],q[1][0],q[1][1]))
    return '\n'.join(L+['POLYGONS %d'%len(pl)]+pl)+'\n'
def pack(A):
    return [dict(idx=a['idx'],nf=a['nf'],t=round(float(a['t'][-1]),3),pos=[v3(p) for p in a['pos']],
                 w=[[int(x) for x in row] for row in a['raw']]) for a in A]
def rest_offsets(kind,d,n):
    """Ruhelage der Einzelteile (Modellraum) fuer das am Boden liegende Teil"""
    z=np.zeros(3);o=[z]*n
    if kind=='leg':
        hR=np.array(d['hipR']);hL=np.array(d['hipL']);kA=np.array(d['kneeA']);aA=np.array(d['ankA']);kB=np.array(d['kneeB']);aB=np.array(d['ankB'])
        pos=[z,hR,hR+kA,hR+kA+aA,hL,hL+kB,hL+kB+aB]
        o=[pos[min(i,6)] for i in range(n)]
    elif kind=='torso' and n>1:
        o=[z]*n;o[1]=np.array(d.get('neck',(0,-0.2,6.6)))   # Kopf auf den Hals setzen
    elif kind=='arm':
        ch=[np.array(c) for c in d['chain']]+[z,z,z]
        pos=[z,ch[0],ch[0]+ch[1]]
        o=[pos[min(i,2)] for i in range(n)]
    return [(C@p)*SC for p in o]
def feature_pie(kind,d,geoms,page):
    """geoms: [(pts,polys)] je Einzelteil -> ein PIE, am Boden liegend"""
    offs=rest_offsets(kind,d,len(geoms));pts=[];polys=[]
    for (p,pl),off in zip(geoms,offs):
        base=len(pts);pts+= [np.array(x,float)+off for x in p]
        for tri,q in pl:polys.append(([i+base for i in tri],q))
    A=np.array(pts)
    if kind!='torso':   # um 90 Grad um X kippen -> liegt am Boden
        A=np.stack([A[:,0],-A[:,2],A[:,1]],1)
    A[:,1]-=A[:,1].min()
    return pie_text(A,polys,page)

# (20.11. 00:54 "sehen noch ziemlich schwach in der Farbe aus"): Nutzung der Palettenindizes je Konzern ueber alle Teile zaehlen, dann die
# Rampen nach Nutzungs-Anteil auf die Bild-Farben legen (die haeufig benutzten Toene werden die kraeftigen Mittel-/Hell-Toene)
_HIST={0:np.zeros(256),1:np.zeros(256),2:np.zeros(256)}
for _fn in sorted(glob.glob('/home/claude/w/mf_src/RobotParts*.tbd')):
    if os.path.basename(_fn)[10:-4]=='Frame':continue
    try:_F=reclass(os.path.basename(_fn)[10:-4],M.load_file(_fn,True))
    except Exception:continue
    for _kind in ('torso','leg','arm'):
        for _gi,_g in enumerate(_F['cls'][_kind]):
            _corp=_g['corp']
            if _corp<0:continue
            _HIST[_corp]+=hdtex.index_histogram([_F['O'][k] for k in _g['ks']])
for _c in (0,1,2):CORP_PAL[_c]=hdtex.promo_palette(CORP_PAL[_c],_c,_HIST[_c])
MISSILE_PAL=hdtex._promo_ramp(list(CORP_PAL[0]),128,225,((205,203,190),(242,240,228),(253,253,246)),_HIST[0])
for _i in range(226,256):
    _r,_g,_b=MISSILE_PAL[_i][:3]
    if _r>150 and _g<90 and _b<90:MISSILE_PAL[_i]=(int(_r*0.82),int(max(_g,40)*1.3),int(max(_b,35)*1.3),MISSILE_PAL[_i][3] if len(MISSILE_PAL[_i])>3 else 255)
for fn in sorted(glob.glob('/home/claude/w/mf_src/RobotParts*.tbd')):
    f=os.path.basename(fn)[10:-4]
    if f=='Frame':continue
    try:F=reclass(f,M.load_file(fn,True))   # (20.11. 23:03 "ALLE") auch die Hedoth-Teile (16-Bit-Texturen)
    except Exception as e:print('skip',f,e);continue
    O=F['O']
    arms=F['cls']['arm'];ACORP=[h['corp'] for h in arms]
    for kind in ('torso','leg','arm'):
        for gi,g in enumerate(F['cls'][kind]):
            page_no+=1
            corp=g['corp']
            objs={k:O[k] for k in g['ks']}
            _pal=CORP_PAL[max(corp,0)]   # Konzern -1 (Hedoth): Echtfarb-Texturen, die Palette wird nicht gebraucht
            # (Wunsch 20.11. 00:54 "die Raketen genauso diesen weiss und rotton haben"): Raketenwerfer-Arme von Rimtech weiss statt creme,
            # Rot wie auf dem Bild (statt reinem Signalrot)
            if kind=='arm' and corp==0 and 'Missile' in f:_pal=MISSILE_PAL
            im,pos,H,spim=hdtex.atlas_hd(objs,_pal,list(objs),pieout.TS,team=False,clean=True)  # (19.11. 23:59) saubere Bemalung wie die MF-Bilder
            page='page-%d-mfp%s.png'%(page_no,'%s%s%d'%(f.lower()[:5],kind[0],gi));im.save(os.path.join(TP,page));spim.save(os.path.join(TP,page.replace('.png','_sm.png')))
            if first_page is None:first_page=page
            pid='%s_%s%d'%(f,kind[0].upper(),gi);files=[];geoms=[]
            # Arme: Anbauteile (ab Teil 3) an die Hand setzen; links ohne eigene Daten -> gespiegelte Daten des rechten Arms desselben Konzerns
            extra_off={}
            if kind=='arm' and len(g['ks'])>3:
                ch=arm_chain(g);att=arm_attach(g)
                if not att:
                    mate=[h for h in arms if h is not g and h['side']==-g['side'] and h['corp']==corp and len(h['ks'])==len(g['ks'])]
                    for h in mate:
                        a2=arm_attach(h)
                        if a2:att=[(pi,np.array([-o[0],o[1],o[2]])) for pi,o in a2];break
                for j in range(3,len(g['ks'])):
                    if j-3<len(att):
                        pi,o=att[j-3];rel=o-(ch[0]+ch[1] if pi==0 else (ch[1] if pi==1 else 0))
                        extra_off[j]=tuple(float(v) for v in rel)
            for j,k in enumerate(g['ks']):
                name='mfp_%s_%d.pie'%(pid.lower(),j)
                pts,polys=pieout._lvl_geom([(O[k],k,extra_off.get(j,(0,0,0)),False)],pos,H,page,(0,0,0),SC,0)
                open(os.path.join(PD,name),'w').write(pie_text(pts,polys,page));files.append(name);geoms.append((pts,polys))
            d=dict(id=pid,file=f,kind=kind,pies=files,side=g.get('side',0),corp=corp,grp=g['grp'])   # grp: MF-Netzgruppe (Chunk) in RobotParts<file>.tbd
            # (20.11. 21:43) Anbauteile der Arme sind in den Rahmen der Hand verschoben gebaut -> Versatz merken (Engine/mfanim3.py setzt
            # sie mit dem echten MF-Skelett an ihr eigenes Gelenk und nimmt den Versatz wieder heraus)
            if extra_off:d['rel']={str(j):[round(float(v),4) for v in o] for j,o in extra_off.items()}
            if kind=='leg':
                o=M.leg_offsets(g);d.update({kk:v3(vv) for kk,vv in o.items()});d['st']=leg_st(f,g);d['st'].update(mfunit.st('leg',f,corp))   # (21.11.) echte MF-Werte (mfunit.py)
            elif kind=='torso':
                o=M.torso_offsets(g);d.update({kk:v3(vv) for kk,vv in o.items()});d['st']=torso_st(f,g);d['st'].update(mfunit.st('torso',f,corp))
                # (16.11. 18:36) Kopf sass im Torso-Ursprung (unsichtbar im Rumpf) -> Halspunkt = Haltepunkt nahe der Mittelachse
                _nk=[v for v in g['q'][g['ks'][0]] if abs(v[0])<1.0 and abs(v[1])<3.0]
                d['neck']=v3(_nk[0] if _nk else (0.0,-0.2,6.6))
                # (16.11. 21:41) Neuropa: wo liegt das (lila) Auge? Dreiecke, deren Textur dort Augen-Farbe hat -> Mittelpunkt im Teil
                if corp==2:
                    for j,k in enumerate(g['ks']):
                        acc=[]
                        for x in O[k]['meshes']:
                            w_,h_=x['w'],x['h'];raw=x.get('tex')
                            if raw is None or x['bpp']!=8 or w_<=0:continue
                            tx=np.frombuffer(raw[:w_*h_],np.uint8).reshape(h_,w_);V=x['V'];I=x['idx']
                            ey,ex=np.where(np.isin(tx,EYE_IDX))
                            if len(ex)==0:continue
                            ec=[((xx+0.5)/w_,(yy+0.5)/h_) for xx,yy in zip(ex,ey)]
                            for t in range(0,len(I),3):
                                us=[V[I[t+q]][6] for q in range(3)];vs=[-V[I[t+q]][7] for q in range(3)]
                                du=math.floor(min(us)+1e-4);dv=math.floor(min(vs)+1e-4)
                                a=np.array([us[0]-du,vs[0]-dv]);b=np.array([us[1]-du,vs[1]-dv]);c=np.array([us[2]-du,vs[2]-dv])
                                den=(b[1]-c[1])*(a[0]-c[0])+(c[0]-b[0])*(a[1]-c[1])
                                if abs(den)<1e-9:continue
                                P3=[np.array((V[I[t+q]][0]*SC,V[I[t+q]][2]*SC,-V[I[t+q]][1]*SC)) for q in range(3)]
                                for (cu,cv) in ec:
                                    l1=((b[1]-c[1])*(cu-c[0])+(c[0]-b[0])*(cv-c[1]))/den;l2=((c[1]-a[1])*(cu-c[0])+(a[0]-c[0])*(cv-c[1]))/den;l3=1-l1-l2
                                    if min(l1,l2,l3)>=-1e-6:acc.append(tuple(l1*P3[0]+l2*P3[1]+l3*P3[2]))
                        if len(acc)>len(d.get('_eyeacc',[])):
                            d['_eyeacc']=acc;d['eye']=dict(piece=j,pos=v3(np.mean(np.array(acc),axis=0)),glow='mfeyeglow.pie')
                    d.pop('_eyeacc',None)
            else:
                d['chain']=[v3(x) for x in arm_chain(g)];d['st']=arm_st(f);d['st'].update(mfunit.st('arm',f,corp))
                # (Wunsch 16.11. 21:41) Rimtech: langer lila Energieschild am Unterarm (Engine zeichnet effects/mfenergyshield.pie dort)
                if f=='EnergyShield' and len(geoms)>1:
                    d['fx']=dict(piece=1,pos=v3(np.mean(np.array(geoms[1][0],float),axis=0)),model='mfenergyshield.pie')
            # (16.11. 22:51 "so viele Einzelteile"): Name = Teil + Konzern (die Seite waehlt der Designer ueber RECHTER/LINKER ARM)
            _kw={'torso':'Torso','leg':'Legs','arm':'Arm'}[kind];_pn=pretty(f)
            # gleicher Konzern + Seite schon mit weniger Teilen in derselben Datei (Armor A6..A8 = grosser Panzerarm) -> "Heavy"
            if kind=='arm' and any(h is not g and h['side']==g['side'] and h['corp']==corp and len(h['ks'])<len(g['ks']) for hi,h in enumerate(arms)):_pn='Heavy '+_pn
            d['name']='%s (%s)'%(_pn if _pn.endswith(_kw) else _pn+' '+_kw,CORP_NAME[corp])
            ab=[ABIL[f]] if f in ABIL else []
            if f in SHIELD:ab.append('shield')
            d['abil']=ab
            d['feature']='MFP_'+pid
            open(os.path.join(FD,'mfp_%s.pie'%pid.lower()),'w').write(feature_pie(kind,d,geoms,page))
            parts.append(d)
    ANIMS[f]=None

AN={}
for fn in sorted(glob.glob('/home/claude/w/mf_src/RobotParts*.tbd')):
    f=os.path.basename(fn)[10:-4]
    A=anim.load_anims(fn)
    if A:AN[f]=pack(A)
AN['_base']=pack(anim.load_anims('/home/claude/an/animbase.tbd'))
json.dump(dict(scale=SC,show=SHOW,order=M.ORDER,signs=list(M.SIGNS),armb=[list(ARMB[0]),list(ARMB[1])],parts=parts),open(os.path.join(MD,'parts.json'),'w'))
json.dump(AN,open(os.path.join(MD,'anims.json'),'w'),separators=(',',':'))
print('Teile',len(parts),'Animationsdateien',len(AN),'Seiten',page_no-900)

# ---------- Huellkoerper (Auswahlrahmen, Waffenanker); wird nie gezeichnet ----------
_K=SC/1.8*SHOW
pxy=[(int(round(x*_K)),int(round(y*_K)),int(round(z*_K))) for (x,y,z) in [(-18,0,-12),(18,0,-12),(18,0,12),(-18,0,12),(-18,55,-12),(18,55,-12),(18,55,12),(-18,55,12)]]
fcs=[(0,1,2),(0,2,3),(4,6,5),(4,7,6),(0,4,5),(0,5,1),(1,5,6),(1,6,2),(2,6,7),(2,7,3),(3,7,4),(3,4,0)]
L=['PIE 3','TYPE 10200','INTERPOLATE 0','TEXTURE 0 %s 0 0'%first_page,'LEVELS 1','LEVEL 1','POINTS 8']+['\t%d %d %d'%p for p in pxy]
L+=['POLYGONS %d'%len(fcs)]+['\t200 3 %d %d %d 0 0 0.01 0 0 0.01'%f for f in fcs]
# (20.11. 21:43) PIE-Verbindungspunkte stehen als (x, z, y): rechter Arm x+, VOR dem Combot (Modell -z), Hoehe 27; Mitte oben (Sensor)
# (20.11. 23:03) 4. Punkt: eingebaute Waffe der Beine (tief, vorn); die Engine waehlt den Punkt nach Arm / Torso- / Bein-Waffe
L+=['CONNECTORS 4','\t%.2f %.2f %.2f'%(17*_K,-8*_K,27*_K),'\t%.2f %.2f %.2f'%(-17*_K,-8*_K,27*_K),'\t0.00 0.00 %.2f'%(50*_K),'\t0.00 %.2f %.2f'%(-9*_K,11*_K)]
# Todes-Ereignis: die Dauer (Einzelbild-ms x Zyklen) bestimmt, wie lange der Engine-Todeseffekt laeuft; gezeichnet wird er von modcombot
_dmax=max(a['t'][-1] for a in anim.load_anims('/home/claude/an/animbase.tbd') if a['idx'] in (50,51,52,53,54))
_cyc=int(math.ceil(_dmax*1000/33.0))+3
LD=list(L)
LD[LD.index('LEVELS 1')]='LEVELS 1'
LD+=['ANIMOBJECT 33 %d 2'%_cyc,'          0 0 0 0 0 0 0 1 1 1','          1 0 0 0 0 0 0 1 1 1']
open(os.path.join(PD,'mfproxy_die.pie'),'w').write('\n'.join(LD)+'\n')
L.insert(L.index('LEVELS 1'),'EVENT 3 mfproxy_die.pie')
open(os.path.join(PD,'mfproxy.pie'),'w').write('\n'.join(L)+'\n')

# ---------- Stats: Torso=Body, Beine=Propulsion, Arm=Waffe (nicht im normalen Designer sichtbar) ----------
OUTS=os.path.join(OUT,'stats')
if os.path.exists(os.path.join(OUTS,'body.json')):
    bs=json.load(open(os.path.join(OUTS,'body.json')));ps=json.load(open(os.path.join(OUTS,'propulsion.json')));ws=json.load(open(os.path.join(OUTS,'weapons.json')))
    fs=json.load(open(os.path.join(OUTS,'features.json')))
    # (20.11. 23:03, wie MF) Torsos und Beine mit eingebauter Waffe: eigene Waffe "MFB_<Teil>" (kein Arm - feuert als weitere Waffe des
    # Combots mit; frueher liefen Laser-/PowerPulse-/DrunkMissile-Beine und der Haubitzen-Torso faelschlich als "Arme"). Die Baustation
    # (Engine moddesigner) und die fertigen Vorlagen haengen sie an; hoechstens drei Waffen je Combot (zwei Arme + eine eingebaute).
    BUILTIN={'torso':('Howitzer','Flak','Tracer','EMP','DrunkMissile'),'leg':('Laser','PowerPulse','PowerGun','BlastPulse','DrunkMissile')}
    for d in parts:
        if d['kind']=='arm' or d['file'] not in BUILTIN[d['kind']]:continue
        dmg,base=RANGED[d['file']]
        if d['file']=='Howitzer' and 'Mortar1Mk1' in ws:base='Mortar1Mk1'   # Steilfeuer wie die MF-Haubitze
        w=json.loads(json.dumps(ws.get(base,ws['BabaMG'])))
        w.update(id='MFB_'+d['id'],name=d['name'].replace(' Torso','').replace(' Legs','')+' built-in',designable=0,damage=dmg)
        w.pop('model',None);w.pop('mountModel',None)
        if d['file']=='Howitzer':w.update(longRange=1536)
        if d['file'] in ('Flak','Tracer'):w['flags']=sorted(set(w.get('flags',[]))|{'ShootAir'})
        ws[w['id']]=w;d['weapon']=w['id']
    for d in parts:
        pid='MF%s_%s'%({'torso':'T','leg':'L','arm':'A'}[d['kind']],d['id']);st=d['st']
        if d['kind']=='torso':
            b=json.loads(json.dumps(bs['Body5REC-Scav']));b.update(id=pid,name=d['name'],model='mfproxy.pie',designable=0,size='HEAVY',hitpoints=st['hp'],weaponSlots=3,armourKinetic=st['ak'],armourHeat=st['ah']);bs[pid]=b
        elif d['kind']=='leg':
            p=json.loads(json.dumps(ps['MFWalker'])) if 'MFWalker' in ps else json.loads(json.dumps(ps['BaBaLegs']));p.update(id=pid,name=d['name'],designable=0,speed=st['spd'],hitpointPctOfBody=st['hp']);p.pop('model',None);ps[pid]=p
        else:
            w=json.loads(json.dumps(ws.get(st['base'],ws['BabaMG'])));w.update(id=pid,name=d['name'],designable=0,damage=st['dmg'])
            w.pop('model',None);w.pop('mountModel',None)
            if st['melee']:
                w.update(longRange=st['rng'],shortRange=128,firePause=30,longHit=85,shortHit=95)
                w['fireOnMove']=0   # (20.11. 21:43) wie MF: zum Zuschlagen bleibt der Combot stehen (sonst Schlag-Animation im Gleiten)
            ws[pid]=w
        if True:   # auch Torsos liegen als Beute herum (Forschung durch erbeutete Teile)
            fs[d['feature']]=dict(id=d['feature'],name='Salvage '+d['name'],type='OIL DRUM',model='mfp_%s.pie'%d['id'].lower(),width=1,breadth=1,damageable=0,hitpoints=0,armour=0,tileDraw=0,lineOfSight=0)
    # (20.11. 23:03) alte Spielstaende: Teile, die frueher faelschlich "Arme" waren (jetzt Beine/Torso, siehe mftable.py), hatten
    # Waffen "MFA_<alt>" und Beute "MFP_<alt>". Ein Spielstand mit unbekannter Waffe laesst sich nicht laden -> die alten Kennungen
    # bleiben als reine Werte bestehen (kein Teil, nicht waehlbar).
    LEGACY={'Armor_A6':'Armor_L0','Armor_A7':'Armor_L1','Armor_A8':'Armor_L2','HighSpeed_A0':'HighSpeed_L2'}
    for _f,_k in (('DrunkMissile','L'),('Laser','L'),('PowerPulse','L'),('Howitzer','T')):
        for _n in range(3):LEGACY['%s_A%d'%(_f,_n)]='%s_%s%d'%(_f,_k,_n)
    for _old,_new in LEGACY.items():
        if 'MFA_'+_old not in ws:
            _st=arm_st(_old.split('_')[0])
            w=json.loads(json.dumps(ws.get(_st['base'],ws['BabaMG'])));w.update(id='MFA_'+_old,name='(old) '+pretty(_old.split('_')[0])+' Arm',designable=0,damage=_st['dmg'])
            w.pop('model',None);w.pop('mountModel',None);ws[w['id']]=w
        if 'MFP_'+_old not in fs and 'MFP_'+_new in fs:
            _fe=json.loads(json.dumps(fs['MFP_'+_new]));_fe['id']='MFP_'+_old;fs['MFP_'+_old]=_fe
    for f,o in (('body.json',bs),('propulsion.json',ps),('weapons.json',ws),('features.json',fs)):json.dump(o,open(os.path.join(OUTS,f),'w'),indent='\t',sort_keys=True)
    _pj=json.load(open(os.path.join(MD,'parts.json')));_wm={d['id']:d['weapon'] for d in parts if d.get('weapon')}
    for _q in _pj['parts']:
        if _q['id'] in _wm:_q['weapon']=_wm[_q['id']]
    json.dump(_pj,open(os.path.join(MD,'parts.json'),'w'))
    print('Stats ergaenzt; eingebaute Waffen:',len(_wm))

# ---------- Fertige Combot-Vorlagen (aus Teilen), alle Teile sofort verfuegbar ----------
def inject(names):
    js="\n\ttry { var _mf=%s; for (var _i=0;_i<_mf.length;_i++) { makeComponentAvailable(_mf[_i], %%s); } } catch (e) {}\n"%json.dumps(names)
    # Mehrspieler, Technikstufe 1: nur die Basis-Teile; alle anderen kommen durch Beute (Engine: modsalvage). Stufe 2+ und Kampagne: alles frei.
    jsl="\n\ttry { var _mf=%s; var _lim=(getMultiTechLevel()<2); for (var _i=0;_i<_mf.length;_i++) { if (_lim && _mf[_i].indexOf('_Basic_')<0) { continue; } makeComponentAvailable(_mf[_i], %%s); } } catch (e) {}\n"%json.dumps(names)
    g=os.path.join(OUT,'multiplay','script','rules','events','gameinit.js')
    if os.path.exists(g):
        t=open(g).read()
        t=re.sub(r"\n\t\ttry \{ var _mf=.*?\} catch \(e\) \{\}\n","\n",t,flags=re.S)
        t=t.replace("setupComponents(playnum);","setupComponents(playnum);"+(jsl%'playnum').replace('\n\t','\n\t\t'),1);open(g,'w').write(t)
    r=os.path.join(OUT,'script','rules.js')
    if os.path.exists(r):
        t=open(r).read()
        t=re.sub(r"\n\ttry \{ var _mf=.*?\} catch \(e\) \{\}\n","\n",t,flags=re.S)
        t=t.replace("// MOD-ANKER (Einhaengepunkt fuer Mod-Freischaltungen, modsetup.py entfernt ihn)","// MOD-ANKER (Einhaengepunkt fuer Mod-Freischaltungen, modsetup.py entfernt ihn)"+(js%'selectedPlayer'),1);open(r,'w').write(t)
if os.path.exists(os.path.join(OUTS,'body.json')):
    tp_=os.path.join(OUTS,'templates.json');tp=json.load(open(tp_))
    byid={d['id']:d for d in parts}
    prefix={'torso':'MFT_','leg':'MFL_','arm':'MFA_'}
    names=[prefix[d['kind']]+d['id'] for d in parts]
    files=sorted({d['file'] for d in parts if d['kind']=='arm'})
    nt=0
    for f in files:
        # (20.11. 23:03) alle Teile einer Vorlage vom selben Konzern (Rimtech, wie Torso und Beine): rechter + linker Arm dieser Sorte
        rs=[d for d in parts if d['file']==f and d['kind']=='arm' and d['side']>0 and d['corp']==0]
        ls=[d for d in parts if d['file']==f and d['kind']=='arm' and d['side']<0 and d['corp']==0]
        _hed=False
        if not rs and not ls:   # Hedoth-Arme (kein Konzern): zusammen mit Hedoth-Torso und -Beinen
            rs=[d for d in parts if d['file']==f and d['kind']=='arm' and d['side']>0 and d['corp']<0]
            ls=[d for d in parts if d['file']==f and d['kind']=='arm' and d['side']<0 and d['corp']<0]
            _hed=bool(rs or ls)
        if not rs and not ls:continue
        ra=rs[0] if rs else None
        la=ls[0] if ls else next((d for d in parts if d['file']=='Basic' and d['kind']=='arm' and d['side']<0 and d['corp']==0),None)
        ws_=[prefix['arm']+x['id'] for x in (ra,la) if x]
        legs='MFL_HighSpeed_L0' if 'HighSpeed_L0' in byid and f in ('Recon','JetPack','JumpJet') else 'MFL_Basic_L0'
        torso='MFT_%s_T0'%f if '%s_T0'%f in byid else 'MFT_Basic_T0'
        if _hed and 'Alien_T0' in byid and 'Alien_L0' in byid:torso,legs='MFT_Alien_T0','MFL_Alien_L0'
        x=json.loads(json.dumps(tp['BarbarianBuggy']))
        x.update({'id':'MFP_%s'%f,'name':'Combot %s'%pretty(f),'body':torso,'propulsion':legs,'weapons':ws_,'available':True});tp[x['id']]=x;nt+=1
    # Sorten ohne Arme (in MF Beine bzw. Torso, frueher faelschlich als "Arm" gefuehrt): Vorlage aus dem Teil selbst + Grund-Armen
    _ba=[prefix['arm']+d['id'] for sd in (1,-1) for d in parts if d['file']=='Basic' and d['kind']=='arm' and d['side']==sd and d['corp']==0][:2]
    for f in ('Laser','PowerPulse','DrunkMissile','HighSpeed','Howitzer'):
        if 'MFP_%s'%f in tp:continue
        torso='MFT_%s_T0'%f if '%s_T0'%f in byid else 'MFT_Basic_T0'
        legs='MFL_%s_L0'%f if '%s_L0'%f in byid else 'MFL_Basic_L0'
        if torso=='MFT_Basic_T0' and legs=='MFL_Basic_L0':continue
        x=json.loads(json.dumps(tp['BarbarianBuggy']))
        x.update({'id':'MFP_%s'%f,'name':'Combot %s'%pretty(f),'body':torso,'propulsion':legs,'weapons':_ba,'available':True});tp[x['id']]=x;nt+=1
    # eingebaute Waffen von Torso/Beinen an alle fertigen Vorlagen haengen (hoechstens drei Waffen)
    for x in tp.values():
        if not str(x.get('id','')).startswith('MFP_'):continue
        for cid in (x.get('body',''),x.get('propulsion','')):
            q=byid.get(cid[4:]) if cid[:4] in ('MFT_','MFL_') else None
            if q and q.get('weapon') and q['weapon'] not in x['weapons'] and len(x['weapons'])<3:
                # reicht die eingebaute Waffe weiter als alle Arme (Haubitze), steht sie vorn: die erste Waffe bestimmt die Kampfentfernung
                _r=lambda n:ws.get(n,{}).get('longRange',0)
                x['weapons']=([q['weapon']]+list(x['weapons'])) if all(_r(q['weapon'])>_r(a_) for a_ in x['weapons']) else (list(x['weapons'])+[q['weapon']])
    json.dump(tp,open(tp_,'w'),indent='\t',sort_keys=True)
    names+=[d['weapon'] for d in parts if d.get('weapon')]
    inject(names+['MFL_Basic_L0'])
    print('Fertige Vorlagen',nt,'Teile verfuegbar',len(names))

# ---------- Montagehalle (Gestell fuer den Designer): Plattform steht in structs/mfs_x25.pie, hier das Portal drumherum ----------
def box(x0,y0,z0,x1,y1,z1):
    p=[(x0,y0,z0),(x1,y0,z0),(x1,y0,z1),(x0,y0,z1),(x0,y1,z0),(x1,y1,z0),(x1,y1,z1),(x0,y1,z1)]
    f=[(0,2,1),(0,3,2),(4,5,6),(4,6,7),(0,1,5),(0,5,4),(1,2,6),(1,6,5),(2,3,7),(2,7,6),(3,0,4),(3,4,7)]
    return p,f
def gantry():
    pts=[];fcs=[]
    def add(b):
        p,f=b;o=len(pts);pts.extend(p);fcs.extend([(a+o,b_+o,c+o) for a,b_,c in f])
    R=58.0;H=118.0;t=5.0
    for sx in (-1,1):
        for sz in (-1,1):
            add(box(sx*R-t,0,sz*R-t,sx*R+t,H,sz*R+t))       # vier Pfosten
    for sz in (-1,1):
        add(box(-R-t,H-4,sz*R-t,R+t,H+4,sz*R+t))             # Querbalken vorn/hinten
    for sx in (-1,1):
        add(box(sx*R-t,H-4,-R-t,sx*R+t,H+4,R+t))             # Querbalken links/rechts
    add(box(-6,H-40,-6,6,H+4,6))                              # Kranhaken-Schaft
    add(box(-R,H*0.5-2,-R,R,H*0.5+2,-R+3))                    # Zwischenstrebe hinten
    return pts,fcs
_gp,_gf=gantry()
# Textur: Metallpixel der Bay-Seite (page-840-mfsx.png); flache Farbe genuegt
_gt='page-840-mfsx.png'
_L=['PIE 3','TYPE 10200','INTERPOLATE 0','TEXTURE 0 %s 256 512'%_gt,'LEVELS 1','LEVEL 1','POINTS %d'%len(_gp)]+['\t%.2f %.2f %.2f'%p for p in _gp]
_L+=['POLYGONS %d'%len(_gf)]+['\t200 3 %d %d %d 0.93 0.41 0.94 0.41 0.93 0.42'%f for f in _gf]
open(os.path.join(FD,'mfbay_gantry.pie'),'w').write('\n'.join(_L)+'\n')
print('Montagehalle-Gestell geschrieben')
