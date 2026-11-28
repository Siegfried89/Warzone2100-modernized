"""Metal-Fatigue-Sounds (sound.tbd) -> ogg, audio.json-Eintraege, Waffen-Sounds. mfsound.py OUT"""
import sys,os,re,json,struct,wave,subprocess,numpy as np
OUT=sys.argv[1];SD='/home/claude/w/mf_src/snd';AD=os.path.join(OUT,'audio','mf');os.makedirs(AD,exist_ok=True)
d=open('/home/claude/w/mf_src/sound.tbd','rb').read()
pos=[m.start() for m in re.finditer(b'RIFF',d)];feat=[];n=0
import io
for p in pos[1:]:
    if d[p+8:p+12]!=b'WAVE':continue
    sz=struct.unpack('<I',d[p+4:p+8])[0];blob=d[p:p+8+sz];tag=struct.unpack('<H',blob[20:22])[0]
    if tag!=1:n+=1;continue
    w=wave.open(io.BytesIO(blob));sr=w.getframerate();x=np.frombuffer(w.readframes(w.getnframes()),'<i2').astype(float)/32768
    if len(x)<100:n+=1;continue
    env=np.abs(x);pk=env.max();ip=int(np.argmax(env));att=ip/sr;win=int(sr*0.01)+1;sm=np.convolve(env,np.ones(win)/win,'same')
    b=np.where(sm[ip:]<0.1*pk)[0];dec=(b[0]/sr) if len(b) else len(x)/sr-att
    spec=np.abs(np.fft.rfft(x));fr=np.fft.rfftfreq(len(x),1/sr);cen=(spec*fr).sum()/spec.sum()
    # Sprachanteil: Huellkurve schwankt stark ueber Zeit
    fl=int(sr*0.05);fr_=np.array([env[i:i+fl].mean() for i in range(0,len(env)-fl,fl)]) if len(env)>fl*4 else np.array([1,1])
    mod=fr_.std()/(fr_.mean()+1e-9)
    feat.append(dict(n=n,dur=len(x)/sr,att=att,dec=dec,cen=cen,mod=mod,blob=blob));n+=1
print(len(feat),'PCM-Sounds')
def cvt(s):
    wavf=os.path.join(AD,'mfs%03d.wav'%s['n']);open(wavf,'wb').write(s['blob'])
    subprocess.run(['ffmpeg','-hide_banner','-loglevel','error','-y','-i',wavf,'-ac','1','-c:a','libvorbis','-q:a','3','-fflags','+bitexact','-flags:a','+bitexact',os.path.join(AD,'mfs%03d.ogg'%s['n'])],check=True);os.remove(wavf)
# (16.11. 20:08) Zuordnung nicht mehr nach Klangmerkmalen geraten, sondern aus den MF-Daten: objinfo.tbd verweist je Objekt ueber
# CRC32-Schluessel auf die Eintraege der Sound-Tabelle (sound.tbd, IMPT). Felder je Objekt: +0x98 Schuss, +0x9c Nahkampf-Treffer,
# +0xa4 Zerstoerung, +0x90 Bestaetigung/Auswahl, +0xa8 Bewegung, +0x94 Arbeit, +0xac Dauer-Brummen (MP3), +0xb4 Sonderfunktion.
# Ausgewertet mit /home/claude/mfre (Liste siehe MF-Analyse.md, Abschnitt "Sounds"). Nummer = Eintrag in sound.tbd.
MF_FIRE = {   # MF-Armteil (Mod-Waffe MFA_<Teil>) -> Schuss bzw. Treffer-Sound laut objinfo
 'GattlingGun': 44, 'CarpetBomb': 6, 'HomingMissile': 50, 'LongMissile': 49, 'DrunkMissile': 51, 'Howitzer': 38, 'Laser': 42,
 'PowerPulse': 42, 'PlasmaCannon': 54, 'SniperLaser': 42, 'EnergyBlaster': 25, 'PowerFist': 75, 'ElectroGrip': 21, 'RotaryBlade': 18,
 'Flak': 44, 'PowerGun': 7, 'Tracer': 71, 'EMP': 22, 'BlastPulse': 22, 'ProtoBlast': 42,
 # (20.11. 22:11 "vergiss nicht die sounds. Da hat auch NICHTS gestimmt"): Nahkampfarme ohne eigenen Schuss-Klang (+0x98) sind beim
 # "Schuss" still - den Treffer-Klang (+0x9c, Klingen 103 / schwere Schlaege 104) spielt die Combot-Animation genau im Treffer-Moment
 # (MF-Ereignis 0x200, Engine modcombot). Vorher klang er beim Ausholen.
 'BladeArm': 'silent', 'KatanaSword': 'silent', 'LaserSword': 'silent', 'Armor': 'silent', 'Basic': 'silent', 'Shield': 'silent',
 'EnergyShield': 'silent', 'Axe': 'silent', 'HammerHand': 'silent', 'MultiClaw': 'silent', 'HighSpeed': 'silent', 'Alien': 'silent',
}
MF_EXPL = {'CarpetBomb': 30, 'Howitzer': 32, 'HomingMissile': 29, 'LongMissile': 33, 'DrunkMissile': 31, 'PlasmaCannon': 29}
# MF-Klaenge als Alternativen fuer WZ-Waffen (wie die Mayday-MGs), nach WZ-Waffenart (altsound.py liest das)
# (16.11. 22:50 "manche MF-Sounds sind falsch - wie ein Laser, aber die Scavenger haben ihn als MG"): im Spektrum geprueft und
# raus: 71 (MF-Leuchtspur = absteigendes "Piu"), 54 (MF-Plasmakanone, Laser-Pfeifen) und 4 (Teppichbomber, Sirenen-Kreuz).
MF_ALT = {'MACHINE GUN': [44], 'A-A GUN': [44], 'CANNON': [69], 'ROCKET': [49, 52], 'SLOW ROCKET': [49, 51], 'MISSILE': [50, 52],
          'HOWITZERS': [38], 'MORTARS': [38], 'ENERGY': [42], 'ELECTRONIC': [22], 'BOMB': [6], 'GAUSS': [7]}
# (20.11.) Klaenge der Combot-Animationen (mfanim3.py -> anims.json "snd"): Schritt, Servos, Treffer, Zerstoerung je Teil, Jetpack
_an=os.path.join(OUT,'mfmodular','anims.json');ANIM_SND=set()
if os.path.exists(_an):
    _s=json.load(open(_an)).get('snd',{})
    ANIM_SND|={_s[k] for k in ('step','servoA','servoB','move','select') if isinstance(_s.get(k),int)}
    for _v in _s.get('parts',{}).values(): ANIM_SND|={x for x in _v.values() if isinstance(x,int)}
ANIM_SND|={100,101,102,103,104,65,21}
use={v for v in MF_FIRE.values() if isinstance(v,int)}|set(MF_EXPL.values())|ANIM_SND|{x for v in MF_ALT.values() for x in v}|{26,29,30,31,32,33,68,64,105,8,47,11,48}\
    |{0,1,11,13,17,24,45,53,55,59,63,68,72,73}   # Gebaeude-Auswahl/Einsturz (mfstructsnd.py)
for s in feat:
    if s['n'] in use:cvt(s)
json.dump({k:['mfs%03d.ogg'%n for n in v] for k,v in MF_ALT.items()},open(os.path.join(AD,'mf_alt.json'),'w'))
# audio.json erweitern (Kopie der Basis)
a=json.load(open('/tmp/claude-0/cmp/base/audio/audio.json'))
# Lautstaerke: Schritte und Servos leiser und naeher (sonst stampft eine Gruppe Combots lauter als die Waffen)
VOL={100:(45,1100),101:(60,1300),102:(60,1300),65:(70,1600)}
a['MFSounds']={'_name':'Metal Fatigue sounds','data':[{'fileName':'mfs%03d.ogg'%n,'loop':False,'range':VOL.get(n,(100,1800))[1],'volume':VOL.get(n,(100,1800))[0],'z_comment':'MF sample %d'%n} for n in sorted(use)]}
# stiller Klang fuer Nahkampf-"Schuesse" (der Treffer klingt aus der Animation)
subprocess.run(['ffmpeg','-hide_banner','-loglevel','error','-y','-f','lavfi','-i','anullsrc=r=22050:cl=mono','-t','0.05','-c:a','libvorbis','-q:a','1','-fflags','+bitexact','-flags:a','+bitexact',os.path.join(AD,'mfsilent.ogg')],check=True)
a['MFSounds']['data'].append({'fileName':'mfsilent.ogg','loop':False,'range':100,'volume':1,'z_comment':'Nahkampf: Treffer-Klang kommt aus der Combot-Animation'})
# Combot-Sounds (vom Nutzer zugeordnet): 64 = Bewegungsbefehl (auch Auswahl), 105 = Angriffsbefehl
import shutil
a['MFSounds']['data']=[e for e in a['MFSounds']['data'] if not e['fileName'].startswith(('mfclick','mfui'))]
# Combot-Designer (Zuordnung nach Klanganalyse): 8 = kurzes Klacken (Teil einsetzen), 47 = Rasseln (Teil entfernen), 11 = Klonk, 48 = Fertig
for src_n,dst in ((64,'mfclick_move.ogg'),(105,'mfclick_attack.ogg'),(8,'mfui_attach.ogg'),(47,'mfui_detach.ogg'),(11,'mfui_clank.ogg'),(48,'mfui_done.ogg')):
    src=os.path.join(AD,'mfs%03d.ogg'%src_n)
    if not os.path.exists(src):
        for s_ in feat:
            if s_['n']==src_n:cvt(s_)
    shutil.copy(src,os.path.join(AD,dst))
    a['MFSounds']['data'].append({'fileName':dst,'loop':False,'range':1800,'volume':100,'z_comment':'Combot '+dst})
os.makedirs(os.path.join(OUT,'audio'),exist_ok=True);json.dump(a,open(os.path.join(OUT,'audio','audio.json'),'w'),indent=1)
# Waffen-Sounds zuordnen (MF-Daten, siehe oben)
ws_p=os.path.join(OUT,'stats','weapons.json');ws=json.load(open(ws_p))
gi=0
for k,v in list(ws.items()):
    m=re.match(r'MF[WAB]_([A-Za-z]+)',k)   # (20.11.) B = eingebaute Waffe von Torso/Beinen
    if not m or m.group(1) not in MF_FIRE:continue
    part=m.group(1);gi+=1
    v['weaponWav']='mfsilent.ogg' if MF_FIRE[part]=='silent' else 'mfs%03d.ogg'%MF_FIRE[part]
    if part in MF_EXPL:v['explosionWav']='mfs%03d.ogg'%MF_EXPL[part]
json.dump(ws,open(ws_p,'w'),indent='\t',sort_keys=True);print('Waffen mit MF-Sound (aus objinfo):',gi)
