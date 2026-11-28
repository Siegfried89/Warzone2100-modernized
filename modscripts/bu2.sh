U=uni3
python3 -I sc_pre.py uni uni3
rm -rf out_u && python3 wz_scale.py --data base mp extra --structure-json uni/structure.json --out out_u --replace-structs repl --effects effsrc1 effsrc2 --body-json $U/body.json --weapons-json $U/weapons.json --propulsion-json $U/propulsion.json --sensor-json $U/sensor.json --range-factor 0.5 --speed-factor 0.5 --templates-json $U/templates.json --research-json $U/research.json --features feat/features --features-json $U/features.json --sprite-scav --punk --sprite-run levels 2>&1 | tail -12 | cut -c1-200
python3 -I gen/make_tex32.py tex/texpages/page-32-soldier.png pages32 >/dev/null 2>&1; cp -r pages32/texpages out_u/; cp tex/page-7-scavspr.png pagesP/texpages/page-32-punk.png extra/texpages/* out_u/texpages/
python3 -I sc_post.py out_u
python3 -I sc_maps.py /tmp/claude-0/cmp/base/wrf out_u
rm -f out_u/stats/structure_orig.json
for f in repair; do cp uni3/$f.json out_u/stats/$f.json; done
for f in construction ecm brain propulsiontype weaponmodifier structuremodifier; do [ -f uni/x_$f.json ] && cp uni/x_$f.json out_u/stats/$f.json; done
# Dateien aus mp.wz, die in der Kampagne fehlen (Modelle, Effekte, Meldungen)
python3 -I - <<'P'
import os, glob, shutil
n = 0
for d in ("components", "structs", "effects", "anims", "messages", "audio"):
    for src in glob.glob(os.path.join("/tmp/claude-0/cmp/mp", d, "**", "*"), recursive=True):
        if not os.path.isfile(src): continue
        rel = os.path.relpath(src, "/tmp/claude-0/cmp/mp")
        if os.path.exists(os.path.join("/tmp/claude-0/cmp/base", rel)) or os.path.exists(os.path.join("out_u", rel)): continue
        os.makedirs(os.path.dirname(os.path.join("out_u", rel)), exist_ok=True); shutil.copyfile(src, os.path.join("out_u", rel)); n += 1
print("aus mp kopiert:", n)
P

# Bagger-Modelle (Ultimate Scavengers, crane2 = gelber Bagger mit massivem Arm), Textur umbenannt wegen page-111-Konflikt
M=/tmp/claude-0/mods/x_ultimatescavs-1-15.mod.wz
sed 's/page-111.png/page-411-scavcrane.png/I' $M/components/bodies/craneBody2.pie > out_u/components/bodies/cranebody2.pie
sed 's/page-111.png/page-411-scavcrane.png/I' $M/components/weapons/craneArm2.pie > out_u/components/weapons/cranearm2.pie
cp $M/texpages/page-111.png out_u/texpages/page-411-scavcrane.png

python3 -I - <<'P'
import json
f = "out_u/stats/construction.json"; c = json.load(open(f))
for k in ("Spade1Mk1", "CyborgSpade", "scavCrane1"):
    if k in c: c[k]["designable"] = 0
if "scavCrane2" in c: c["scavCrane2"]["designable"] = 1
json.dump(c, open(f, "w"), indent="\t", sort_keys=True)
P
python3 -I dedupe.py
python3 -I backfix.py out_u
python3 -I variants.py out_u
python3 -I colour.py out_u
python3 -I bbaagunner.py out_u
python3 -I wild.py out_u
python3 -I newguys.py out_u
python3 -I more.py out_u
python3 -I pits.py out_u
python3 -I rocketpit.py out_u     # (17.11. 14:45) Raketenstellung: hellere Sandsaecke (eigene Seite 473) - NACH sc_post.py/pits.py
python3 -I boomgate.py out_u      # (17.11. 14:14) Bahnuebergangs-Schranken (Features fuer die Stadtkarte)
python3 -I scavyel.py out_u
python3 -I scavyelbb.py out_u
python3 -I npsoldier.py out_u     # (17.11. 16:10) New-Paradigm-Soldaten (Helm, Wuestentarn, Weste, 3 Gesichter abwechselnd); NACH scavyelbb.py
python3 -I bbshoulder.py out_u    # (17.11. 16:43) Bazooka-Infanterie: Feuer-Pose ueber der Schulter, weisses Rohr auf allen Bazooka-Seiten; NACH more.py/scavyelbb.py/npsoldier.py
python3 -I scavladder.py out_u
python3 -I mfveh.py out_u
python3 -I mfparts.py out_u
python3 -I mfanim3.py out_u      # (20.11. 21:43 "NICHTS stimmt") MF-Animationen 1:1: Skelett je Einzelteil, Gang-Stufen, Angriffe je Arm, Klaenge; NACH mfparts.py, VOR eyeglow/mfblade/conceptarms/gdiwalker
python3 -I eyeglow.py out_u      # (16.11. 21:41) Neuropa-Auge: lila Lichthof + kurze Strahlen (Engine modcombot)
python3 -I mfblade.py out_u      # (19.11.) Laserschwert: leuchtende blaue Klinge als Anbau (fx) an der Hand; NACH mfparts.py
python3 -I mfui.py out_u
python3 -I mfwzbtn.py out_u    # (17.11. 14:14) die zwoelf Combot-Befehlstasten im WZ-Stil (statt MF-Schrifttasten)
python3 -I mflayericons.py out_u   # (21.11. 18:04) MF-Ebenen-Symbole (Orbit/Oberflaeche-Gitter/Untergrund) fuer die Ebenen-Knoepfe oben rechts; NACH mfwzbtn.py
python3 -I mfsound.py out_u
python3 -I tanker.py out_u geo
python3 -I landfill.py out_u
python3 -I outpost.py out_u
python3 -I sandbag.py out_u
python3 -I hesco.py out_u        # (23.11. 00:58) Hesco-Barriere als ziehbare Mauer A0HescoWall: Kran-Gegengewicht-Zellen (2 Lagen) mit Drahtgitter + Normalen-/Glanzkarte, oben 95 % Erde; NACH sandbag.py
python3 -I barbedwire.py out_u   # (26.11.) Stacheldraht A0BarbedWire (ziehbare Mauer, Concertina-Rolle auf Y-Pfosten); NACH hesco.py
python3 -I wallwalk.py out_u     # (26.11.) Scav-Mauer mit Wehrgang A0BaBaWallWalk (Laufsteg/Gelaender aus dem Scav-Kraftwerk, ersetzt die Scav-Mauer) + MG-Turm A0BaBaWalkTower (Mauerturm); NACH barbedwire.py
python3 -I container.py out_u
python3 -I pipeline.py out_u
python3 -I trench.py out_u
python3 -I craterpile.py out_u    # (17.11. 14:14) Erdhaufen am Krater (Engine modterrain::craterPiles); NACH trench.py
python3 -I craterdecal.py out_u   # (18.11. 13:04) Kraterfleck (Viertel Kachel, weicher Rand) + Erdbrocken; NACH craterpile.py
python3 -I craterrim.py out_u     # (22.11. 23:41) Erdwall um jeden Krater (effects/modcraterrim.pie; Engine zeichnet dazu Truemmer Wreck0-5 + 2 kleine Erdhaufen); NACH craterpile.py
python3 -I earthtrench.py out_u   # Erdgraeben (Bagger), nach trench.py (nutzt Textur + Klasse)
python3 -I ammobox.py out_u       # Munitionskisten (kupfergruen, Patronen)
python3 -I nest.py out_u          # MG-Nester (Gruben + MG-Schuetze), NACH trench.py/pits
python3 -I pak.py out_u           # PAK (Panzerabwehrkanone im Sandsack-Hufeisen), NACH ammobox.py/trench.py
python3 -I pitweapons.py out_u    # (17.11. 16:10) runde Grube, MG mit Schuetze (vom Scav-MG-Turm), bewaffnete Gruben (Raketen/AT), MG-Posten; NACH pak.py
python3 -I depot.py out_u         # Munitionsdepot (Sandsack-Quadrat mit Kisten), NACH ammobox.py
python3 -I depot2.py out_u        # Munitionsdepot in 3 Varianten (Quadrat/Sechseck/Moerserstellung + Kisten), NACH depot.py
python3 -I hedgehog.py out_u      # Panzerigel als 3D-Modell (A0BaBaHedgehog), alte Panzersperren bleiben (Wunsch 16.11.)
python3 -I casing.py out_u        # Messing-Huelsen fuer Artillerie (Wunsch 16.11. 20:50)
python3 -I giantrocks.py out_u      # Riesenfelsen (Features, x3 und x5)
python3 -I laserglow.py out_u       # Laser breiter/kraeftiger (Kreuzflaechen)
python3 -I crane.py out_u           # Scav-Baukran (Gittermast, drehbarer Ausleger, Bau-Bonus) - nutzt turretSpinMs
python3 -I wzcrane.py out_u         # Kran: Original-WZ-Modell (micrane) zerlegt in Mast + drehenden Ausleger (Wunsch 16.11.), NACH crane.py
python3 -I lookout.py out_u         # (18.11. 15:22) Scav-Aussichtsturm (blbrlook) als baubarer einfacher Sensorturm
python3 -I searchlight.py out_u   # (26.11.) Scheinwerferturm A0BaBaSearchlight (Scav-Ausguck + drehender Scheinwerfer als Sensor, nachts Lichtkegel per Engine); NACH lookout.py
python3 -I tracks.py out_u          # (18.11. 15:22) Fahrspuren: Textur page-1360 + 3 Spurstuecke (Engine modtracks)
python3 -I helis.py out_u           # (18.11.) Hubschrauber aus Ultimate Scavengers fuer Spieler baubar (Forschung, Fabrik, Landeplatz, Vorlagen)
python3 -I wreckball.py out_u       # Abriss-Fahrzeug (Abrissbirne) - Teil WreckBall + Schablone WreckerTruck
python3 -I gantry.py out_u         # Combot-Reparaturgeruest (Portal mit Roboterarmen, Reparaturstation)
python3 -I gdiart.py out_u         # GDI-Artillerie-Cyborg (Supercyborg-Torso mit drei Rohren in Reihe, Moerser-Artillerie)
python3 -I gdiwalker.py out_u     # (20.11. 23:46) entfernt die fruehere MF-Geh-Variante (GDI-Walker = Juggernaut, nichts mit MF); nur MFA_GDIArt_A0 als Wert fuer alte Spielstaende; NACH gdiart.py
python3 -I drums.py out_u
python3 -I houses.py out_u      # Haeuser/Hochhaeuser besetzbar (Wunsch 24)
python3 -I power.py out_u
python3 -I refinery.py out_u
python3 -I tutorial.py out_u      # (22.11. 18:27) Herausforderung "Tutorial: Warzone modernized" (Karte Wuestenland, Engine modtutorial)
python3 -I unittestmap.py maps_out out_u   # (28.11. 17:34) Testgelaende fuer den Test-Knopf im Einheiten-Designer: Karte maps_out/2c-Testgelaende.wz (-> Benutzerdaten\\maps) + modtest/unittest.json (Engine modunittest)
python3 -I fuelstation.py out_u   # (20.11.) Tankstelle = Scav-Reparaturzentrum, ab Start baubar (Engine modfuel: heilt bis 50 %)
python3 -I mfshaft.py out_u
python3 -I shaft.py out_u
python3 -I drilltruck.py out_u
python3 -I mfdrill.py out_u        # (22.11. 17:43 bestaetigt) MF-Drill-Truck: Schale + drehende Bohrtrommel, Rumpf B2MFDrill fuer beide Bohrer-Vorlagen; NACH mfveh.py/drilltruck.py (26.11.: stand nicht im Paketbau - wieder aufgenommen)
python3 -I passable.py out_u
python3 -I mgimpact.py out_u
python3 -I projspeed.py out_u
python3 -I cannonimpact.py out_u
python3 -I scavtruck.py out_u
python3 -I tanker.py out_u stats
python3 -I mayday.py out_u
python3 -I hullmg.py out_u     # (17.11. 16:56) Rumpf-MG der Panzer: tiefer kraeftiger Mayday-Schuss + Waffe TankHullMG; NACH mayday.py, VOR mfwrf.py
python3 -I hall.py out_u
python3 -I altsound.py out_u      # MF-/Mayday-Sounds als zusaetzliche Schussgeraeusche neben den WZ-Originalen (Wunsch 16.11.), NACH hall.py
python3 -I incoming_snd.py out_u   # Anflug-Pfeifen der Artilleriegranate (Wunsch 16.11.), VOR mfwrf.py
python3 -I truckbeep_snd.py out_u   # (20.11. 19:06) leises Lkw-Rueckfahr-Piepen beim Abliefern des Oeltankers (Engine modoil), VOR mfwrf.py
python3 -I recover.py out_u        # Bergen: Feature ModTurretPart + Reparatur-Zischen (Wunsch 16.11.), VOR mfwrf.py
python3 -I tanksnd.py out_u        # (17.11. 15:34) Motor + Ketten fuer mittlere/schwere Ruempfe (Mayday-Diesel + WZ-tread), VOR mfwrf.py
python3 -I factanim.py out_u       # animierte Fraktionssymbole 3 Groessen + Auswahl-Klang (Wunsch 16.11.), VOR mfwrf.py, NACH tanksnd.py (Scav-Klang nutzt tank_m_start)
python3 -I clink_snd.py out_u     # (22.11. 16:37) "Kliing" der Messinghuelse beim Aufprall (Engine effects.cpp); VOR mfwrf.py
python3 -I armorhit_snd.py out_u  # (23.11. 03:05) laut klapperndes Metall bei Treffern auf Panzerung (Engine modarmorhit.cpp, armorhit_0..5.ogg); VOR mfwrf.py
python3 -I mfwrf.py out_u   # NACH hall.py/mayday.py: traegt alle audio/mf/*.ogg (auch die Hall-Fassungen) in die Ladeliste ein
python3 -I wrecks.py out_u
python3 -I radio.py out_u   # Funkgebrabbel (NACH mfwrf.py wegen audio.wrf)
python3 -I voice_install.py out_u   # Schlachtrufe (NACH radio.py, gleicher audio.wrf-Block)
python3 -I weather.py out_u         # Wetter: Himmel Gewitter/Sand/Nacht/Schnee + Donner/Regen/Wind/Sand (NACH voice_install.py, gleicher audio.wrf-Block)
python3 -I nighttime.py out_u       # (17.11. 20:21) Nighttime-Mod: Sternenhimmel page-305 (Engine-Einstellung Tageszeit); Musik separat: nighttime_music.py
python3 -I mfflier.py out_u         # MF-Flieger (Hoverjet 23-31): schwebende Kampfflieger, Luftkampf; NACH mfveh.py, VOR cryofarm.py
python3 -I availfix.py out_u       # MF-Fahrzeug-Vorlagen (MFV..): Bauteile verfuegbar machen (sonst unsichtbar in der Fabrik)
python3 -I mfstruct.py out_u
python3 -I civilians.py out_u
python3 -I cityarty.py out_u     # (17.11.) Belagerungs-Artillerie auf dem Klippenring der Stadtkarte (Wunsch 22); NACH civilians.py, VOR modsetup.py
python3 -I citytiles.py out_u
python3 -I orbittiles.py out_u     # (17.11.) Grundstock 256/257 - die alten MF-Inselkacheln (islandtiles.py) sind entfallen
python3 -I mfasteroid.py out_u     # (16.11. 22:58) Orbit-Inseln = echte MF-Asteroiden (misc.tbd) - NACH orbittiles.py
python3 -I concretetiles.py out_u   # (16.11. 23:30) Betonboden unter ATC/Kran/Fabrik/Kraftwerk/Raffinerie (Engine modconcrete) - NACH mfasteroid.py
python3 -I cratertiles.py out_u     # (17.11.) verbrannte Kratertextur schwarz/schwarzbraun (Engine modterrain) - NACH concretetiles.py
python3 -I legfix.py out_u   # NUR New-Paradigm-Sunpunk (n, nb): schwarzer Naht-Streifen am Hosenbein; blaue Varianten bleiben wie Version 94
python3 -I scavprune.py out_u   # Scav-Lkw: nur Pickup (Standard) + Radlader (Reserve); B/C/E-Tank entfernt
python3 -I scavnohover.py out_u   # (17.11.) Scav-Fraktion: keine Luftkissen- und Laser-Vorlagen
python3 -I scavrate.py out_u      # (17.11.) Scav-Bus-Kanone feuert im normalen WZ-Takt (3 s statt 1 s)
python3 -I infbuild.py out_u   # Infanterie kann bauen (Spaten auf allen Kampf-Infanterie-Vorlagen, nur Graeben/Sandsack/MG-Nest)
python3 -I mfshield.py out_u   # MF-Schadensarten: Schilde (mech./Energie) auf MF-Rumpfen/Beinen, Energieanteil der MF-Waffen
python3 -I powerdown.py out_u   # PowerDown: Fabriken/Forschung/Raffinerie brauchen Strom (modgrid)
python3 -I energy.py out_u      # Energiewirtschaft: Lavafeld, Solarpaneel, Energiebank (modlava)
python3 -I substation.py out_u  # (17.11. 20:35) Umspannwerk A0Substation (zentraler Netzknoten, Engine modgrid); NACH energy.py
python3 -I rocketsilo.py out_u  # (17.11. 20:56) Raketensilo + Scav-Rakete (Engine modrocket); Pioniere in den Orbit
python3 -I nightlights.py out_u # (17.11. 20:44) warmweisse Nachtlichter effects/modnightlight.pie (Engine modnightlights)
python3 -I cryofarm.py out_u     # Kryo-Farm A0CryoFarm (MF-Modell) - NACH powerdown.py/energy.py/mfparts.py (27.11.: MF-Besatzung gestrichen)
python3 -I barracks.py out_u    # (20.11. 19:06) Kryo-Farmen werden Kasernen (Infanterie-Ausbildung, Engine barracks), ab Start baubar; NACH cryofarm.py
python3 -I rosette.py out_u     # (17.11. 14:14) Mod-Rosette im WZ-Stil: Bilder images/modrosette.img (Engine modrosette.cpp)
python3 -I fleeticons.py out_u   # (17.11. 22:13) leuchtende Neon-Icons fuer das Flotten-Menue (images/modfleets.img, Engine titleui/modfleets.cpp)
python3 -I forgeicons.py out_u   # (23.11. 17:55) Sinnbilder fuer alle Knoepfe der Hull Forge im Stil der WZ-Designer-Bilder (images/modforge.img)
python3 -I nullturret.py out_u    # (28.11. 02:00 "das Modell des Markers ... es sollte unten zu sein") Platzhalter-Turm der Waffenplaetze unten geschlossen
python3 -I scavflag.py out_u    # (17.11. 15:46) kleine rot-gelbe Scav-Flagge am Sammelpunkt (Engine renderDeliveryPoint)
python3 -I mftcmask.py out_u    # Masken fuer ALLE Texturseiten (muss nach allen Skripten laufen, die Seiten anlegen)
mkdir -p out_u/script && cp mfmission.js out_u/script/mfmission.js   # JS-Missionsbibliothek (include("script/mfmission.js"))
python3 -I wueste.py out_u    # Scav-Karte 3 "Wueste": Missionsskript (nur aktiv auf der Karte Wueste); NACH civilians.py und der mfmission-Kopie
python3 -I modsetup.py out_u   # EINE gemeinsame Einstiegsdatei (script/modsetup.js) fuer Kampagne + Gefecht; NACH allen Skripten, die rules.js/gameinit.js patchen
python3 -I outpostdepots.py out_u   # (17.11. 15:46) Munitionsdepot neben jedem Scav-Aussenposten der Karte (modsetup.js); NACH modsetup.py
python3 -I supcomtrans.py out_u   # (17.11. 14:56) UEF-Transporter C-6 Courier / C-14 Star Lifter (Supreme Commander) fuer die Transportschleife; NACH modsetup.py
python3 -I scunits.py out_u       # (27.11. 19:27) alle SupCom-Einheiten (lokal umgewandelt, supcom_local/scunits) als Rumpfe SC_* fuer Hull Forge/Einheiten-Designer; NACH supcomtrans.py
python3 -I introvtol.py out_u    # (17.11. 21:53) Transport-VTOL aus dem WZ-Intro nachgebaut (Rumpf IntroVTOLBody, Vorlage Intro Dropship); NACH supcomtrans.py
python3 -I wz2120bodies.py out_u  # (17.11. 22:42) WZ2120-Ruempfe (Auswahl mit stimmigen Texturen), Forschung Alternative Hulls I/II; NACH modsetup.py
python3 -I w2hovervtol.py out_u    # (22.11. 20:01) WZ2120-Rumpfe: eigene Luftkissen-/VTOL-Anbauteile aus WZ2120 (32 Modelle, Vanilla-Texturseiten); NACH wz2120bodies.py
python3 -I npbright.py out_u       # (28.11. 17:36) Bug/Scorpion/Mantis mit der hellen WZ2120-Seite page-1341 (gleiche UV) + Teamfarben-Maske; NACH wz2120bodies.py, VOR impostors.py
python3 -I deco.py out_u          # (17.11. 22:42) Schlachtfeld-Deko wie im WZ-Intro (Laterne, Truemmer, schraeges Wrack; Engine modlava verteilt sie im Gefecht); NACH introvtol.py
python3 -I hydro.py out_u         # (17.11. 22:42) Wasserkraftwerk A0HydroPlant (nur am Wasser, Engine modnuke); NACH modsetup.py
python3 -I transport.py out_u   # Flugkontrollturm + Transport-Leuchtfeuer (Engine modferry); NACH modsetup.py
python3 -I tunnel.py out_u      # (22.11. 01:11) Tunnelmund A0TunnelMouth (Bohrer graebt Tunnel wie Nydus-Kanaele, Engine modtunnel); NACH modsetup.py
python3 -I bigoilstore.py out_u   # (22.11. 18:27) Grosses Oellager A0BaBaOilStoreBig (3 schwarze Lagerhallen, 48 Faesser, Engine modoil); NACH refinery.py und modsetup.py (schaltet dort frei)
python3 -I olivebarracks.py out_u   # (26.11. 17:31) olivgruene Kaserne A0CryoFarmOlive (gleiche Schattierung, Helligkeit x0,62, Oliv), ab Start baubar; NACH barracks.py/modsetup.py, VOR mfstructsnd.py
python3 -I scavsensors.py out_u   # (26.11. 17:31) Scavengers: Spaehturm A0BaBaLookout + Sensorturm Sys-SensoTower01 ab Start (modsetup.js); NACH modsetup.py
python3 -I vanillabuild.py out_u   # (22.11. 20:50) Vanilla-Kartengebaeude baubar: Huette (Scav), Oelturm, Labore 177-179; Siedlungen je Kartensatz (Engine modsettle); Ruinen ModRuin_<B>x<T> + schwarzer Rauch (Engine modruin), Abrissfahrzeug ab Start; NACH modsetup.py
python3 -I atcradar.py out_u    # (17.11. 21:05) VTOL-Radar (VTOL-Schlagturm) auf dem Flugkontrollturm; NACH transport.py
python3 -I atctex.py out_u      # (20.11. 02:13) Flugkontrollturm: eigene scharfe Textur (Real-ESRGAN aus der 256er Vorlage, Classic-Look bleibt)
python3 -I heavymg.py out_u     # schweres MG fuer Scav-Infanterie (Punkt 4); NACH modsetup.py
python3 -I scavinf.py out_u     # (17.11. 16:43) Scav-Infanterie: nur 2 Vorlagen (MG / Bunkerbrecher), alle Modelle abwechselnd; NACH heavymg.py, VOR combotsonly.py
python3 -I aimanim.py out_u     # (17.11.) MG-Schuetzen zielen ueber Kimme und Korn (fireknee*-aim.pie); NACH allen Infanterie-Varianten
python3 -I resmsg.py out_u      # Forschungsmeldungen Kampagne+Gefecht vereinigt (keine 'Message RES_ not found')
# arty.py: (22:33) verschoben ans Ende (nach allen Waffen-Skripten inkl. Mechs/Schiffe/Infanterie), siehe unten vor clean.py
python3 -I excavator.py out_u   # (16.11. 19:07) gelber Bagger auf die guten Ketten des Scav-Krans (cranebody1)
python3 -I gate.py out_u        # (16.11. 19:55) Scav-Mauer-Tor (Klick auf geraden Mauerabschnitt mit Baufahrzeug = Tor)
python3 -I buildlist.py out_u   # (16.11. 19:54) gedrehte Stellungs-Kopien aus dem Baumenue (Ziehen dreht jetzt)
python3 -I mfstructsnd.py out_u # (16.11. 20:08) MF-Auswahl-/Einsturzklaenge der Gebaeude mit MF-Modell (Engine modsound)
python3 -I mftanks.py out_u      # (16.11. 22:00) die drei schweren MF-Panzer (Rimtech, Mil-Agro, Neuropa-Schwebepanzer) als Ausnahme baubar
python3 -I combotsonly.py out_u  # (16.11. 21:25) vorerst nur Combots: MF-Fahrzeuge/-Flieger aus; Scav-Infanterie fuer den Spieler baubar; NACH modsetup.py
python3 -I ships.py out_u        # (17.11. 15:30) NTW-Schiffe Fisch/Delfin/Wal mit Schiffsantrieb (Propellor), Ausnahme von "nur Combots"; NACH combotsonly.py
python3 -I destroyer.py out_u    # (17.11. 20:08) ORIGINAL-Schiff "Destroyer" aus morefort.zip (PR #4421) statt der Fregatte; NACH ships.py
python3 -I flail.py out_u        # (17.11. 19:36) Minenraeumer (Systemturm MineFlail, Walze mit Ketten) + Vorlage Python Mine Flail; NACH frigate.py
python3 -I apc.py out_u          # (17.11. 21:01) Halbketten-Schuetzenpanzer ScavAPC (Scav-Pickup + Scav-Ketten, offener Laderaum, 8 Mann, Engine modapc)
python3 -I scavapcnx.py out_u     # (22.11. 23:41) Lkw-Schuetzenpanzer ScavAPCNexus aus dem Nexus-Auto: Kran-Textur (gelb), Box hoeher mit Kran-Gegengewicht, Ladeflaeche + 1 Achse; NACH apc.py
python3 -I nexusdeck.py out_u      # (23.11. 00:16) Rumpf ScavNexusDeck = Deckplatte des Vanilla-Nexus-Fahrgestells ohne Ketten, frei kombinierbar; VOR scavpropimd.py
python3 -I nuclear.py out_u      # (17.11. 21:13/21:17) Atomkraftwerk (Reaktor + 2 Kuehltuerme + 2 Fabrik-Kuppeln, 2x2) (19.11. ohne Uranbergwerk - Uran: Harvester), Engine modnuke; NACH modsetup.py
python3 -I satellite.py out_u    # (17.11. 21:34) NASDA-Lasersatellit (Solarfluegel, Oelfaesser als Tanks), Laser ueber die Uplink-Zentrale (Engine modsat); NACH nuclear.py
python3 -I nukemissile.py out_u   # (18.11.) Atomrakete nach dem WZ-Zwischensequenz-Bild (effects/modnukemissile.pie)
python3 -I nukesilo.py out_u      # (18.11.) Atomraketen-Silo A0NukeSilo + Waffen NukeMissile/NukeBlast (Engine modnuke); NACH satellite.py
python3 -I nuketel.py out_u       # (18.11.) mobiler Atomraketen-Werfer (ueberlanger Python-Rumpf, 8 Achsen, Rakete richtet sich auf); NACH nukesilo.py
python3 -I nukecloud.py out_u     # (18.11. 20:46) Atompilz als fester Pilz (Stamm, Kappe, Staubring; Engine modicbm), Textur aus den WZ-Rauchbildern
python3 -I flyingwing.py out_u    # (18.11.) eigener Nurfluegel-Bomber "Manta" (Modell + Textur page-1347)
python3 -I manta.py out_u         # (18.11.) Rumpf Body-Manta (schwerer Senkrechtstarter, 2 Bombenschaechte), Forschung, Vorlage; NACH flyingwing.py
python3 -I shields.py out_u       # (18.11.) Schildsystem wie Supreme Commander: Kuppel/Aufblitzen/Emitter, 3 Schildgeneratoren, Toene (Engine modshield); NACH voice_install.py
python3 -I shockwave.py out_u     # (22.11. 21:19) Druckwelle grosser Oel-/Munitionsexplosionen: Kuppel-Halbkugel mit eigener Textur + Bodenring (Engine modshockwave)
python3 -I mechs.py out_u        # (17.11. 15:46) Battle Mechs (NRS-Mech: Beine mit Laufanimation + 7 Waffen-Torsi), Ausnahme von "nur Combots"; NACH combotsonly.py
python3 -I conceptarms.py out_u  # (17.11. 15:46) Concept-Art-Arme: Breitschwert + runder Energieschild, Vorlage "Combot Paladin"; NACH mechs.py
python3 -I combotshield.py out_u  # (19.11. 23:00) Combot-Energieschilde: blaue Ovale im SupCom-Stil (Engine zeichnet sie durchscheinend + leuchtend); NACH conceptarms.py/eyeglow.py
python3 -I mfretex.py out_u       # (19.11. 23:59 "Texturen und UV auch nach dem Screenshot ausrichten") MF-Combotteile: eigene UV je Teil, Verdeckung/Lichtkanten eingebacken, alte Kachelseiten weg; NACH conceptarms/gdiwalker, VOR mfsmooth
python3 -I mfsmooth.py out_u 1     # (19.11. 23:00) MF-Combotteile weicher/runder: glatte Normalen (harte Kante ab 80 Grad) + 1 Stufe gewoelbte Unterteilung; Beute-Teile x show; NACH allen mfp_*-Skripten
python3 -I mfmirror.py out_u      # (20.11.) Combot-Teile von MF (linkshaendig) nach WZ spiegeln - sonst schauen sie nach hinten; NACH mfsmooth.py (letzter mfp_*-Schritt)
python3 -I mfreach.py out_u       # (21.11. 15:25 "Combots funktionieren so nicht") Schlagweite der Nahkampfarme aus den MF-Angriffen -> Waffenreichweite + Treffer-Moment; NACH mfmirror.py
python3 -I juggernaut.py out_u   # (18.11. 19:09-19:30) GDI Juggernaut: Mech-Beine + Scorpion-Aufbau, 3 lange Rohre bzw. 3 Haubitzen-Stummel; ersetzt den GDI-Artillerie-Cyborg; NACH mechs.py und gdiart.py
python3 -I mechwhite.py out_u     # (19.11. 20:53) Battle Mechs = NRS-Mech (Bild 2) in Weiss/Rot, Cockpit mit Scheiben, Laser an Armen tiefer, Gang nach Strecke; GDI Juggernaut eigener Rumpf (alte Beine); NACH juggernaut.py
python3 -I compbodies.py out_u    # (23.11. 01:35) Rumpf-Baukasten: Vorlagen composites/Mechbauprojekt_1/_2.json + Laufwerk MechWalker (Mech-Beine mit Huehnergang, Engine modcompbody/walkerModel); NACH mechwhite.py
python3 -I mechslim.py out_u      # (29.11. 00:29) zwei schlanke Mech-Beine "Light Mech Legs" (80 %) / "Scout Mech Legs" (66 %, Stelzen) mit Huehnergang (mechwhite.gait_legs); NACH compbodies.py
python3 -I solarfix.py out_u     # (16.11. 21:25) MF-Solarpaneele: Paneele oben auf dem Mast, Glanzkarte (spiegeln/schimmern)
python3 -I specmaps.py out_u     # (17.11.) Glanzkarten fuer WZ-Ruempfe (Python ...) und Waffen (Punkt 24)
python3 -I tracksanim.py out_u     # (17.11.) laufende Ketten: kachelbare Glied-/Profilstreifen + Textur-Animation in den Ketten-Modellen (Engine waehlt das Bild nach Strecke)
python3 -I fatboy.py out_u        # (18.11. 16:24) Fatboy aus WZ-Teilen: 4 Kettenlaufwerke, 4 Kanonen + 4 Flak, Schild, fahrende Fabrik (Engine modmobilefactory); NACH tracksanim.py
python3 -I headlights.py out_u    # (18.11. 17:09) Scheinwerfer-Lage je Rumpf (Art-Revolution-Vorbild / gemalte Lampen) + Lichthof page-1362 (Engine modheadlights); NACH fatboy.py
python3 -I cnc3units.py out_u      # (19.11.) C&C3-Einheiten aus WZ-Teilen: Harvester (Uran an den Lavafeldern im Untergrund, MG auf der Kabine); NACH fatboy.py/headlights.py/nuclear.py
python3 -I infready.py out_u      # (18.11. 20:06/20:23) 3D-Infanterie haelt das Gewehr im Stand und Lauf im Anschlag 45 Grad nach oben wie die Sprites; VOR impostors.py
mkdir -p cache_preinf/components/bodies cache_preinf/texpages && cp -f out_u/components/bodies/exbloke3d*.pie out_u/components/bodies/runanim3d*.pie out_u/components/bodies/fireknee3d*.pie cache_preinf/components/bodies/ && cp -f out_u/texpages/page-32*.png cache_preinf/texpages/   # Stand vor infhead.py (zum schnellen Nachpruefen)
python3 -I infhead.py out_u       # (18.11. 20:24/21:05) Infanterie-Koepfe neu (headshape.py: Schaedel, Stirn, Nase, Kinn, Ohren, glatte Normalen, eigene Texturaufteilung), Haare/Stacheln mit; VOR infskin.py
mkdir -p cache_prebody && cp -f out_u/components/bodies/exbloke3d.pie out_u/components/bodies/runanim3d.pie out_u/components/bodies/fireknee3d.pie cache_prebody/   # alte Laufanimation (Stand vor infbody.py) fuer rodinscav.py
python3 -I infbody.py out_u       # (21.11. 00:21) Scavenger-Oberkoerper muskuloeser: Rumpf neu in V-Form (Brust, Latissimus, Trapez, Schulterblaetter), Oberarme mit Deltamuskel/Bizeps/Trizeps, Rumpf 0,5 kuerzer, Zielen: Arme an den Schultern; Masse in scavbody.py; NACH infhead.py, VOR infskin.py
python3 -I infskin.py out_u       # (18.11. 20:06) Scavenger-Haut hell und warm wie die Sprites, mit Licht und Muskeln; NACH allen Infanterie-Texturen, VOR impostors.py
python3 -I infkneel.py out_u      # (21.11. 12:44) kniende Schuss-Animation nach den Scav-Sprites (fireknee3d*-kneel.pie); Engine: im Wechsel, in Graeben/Stellungen nur die Ziel-Animation; NACH infbody.py, VOR infscale.py
python3 -I infscale.py out_u      # (18.11. 22:58) ALLE Infanteristen 25 % groesser (Modelle, Waffenpunkte, Animationswege); NACH infhead/infskin, VOR impostors.py
python3 -I rodinscav.py out_u      # (21.11. 23:30/23:40) Scavenger aus dem Rodin-Modell (hyper3d.ai, rodin_in/ nur lokal): zerlegt, verkleinert (QEM), eigene UV + Farbe gebacken, IK-Posen wie die Sprites; ersetzt exbloke3d/runanim3d/fireknee3d (+ -shoulder Kopfhoehe, -kneel, -aim ueber Kopf nur hinter Deckung; Engine wechselt ab), dazu RPG-Fassung exbloke3drpg mit dem Bunker-Buster-Rohr aus exbloke3dyb (Koerper B1BaBaScavRPG01); NACH infscale.py (Endgroesse), VOR impostors.py
python3 -I rodinscav.py out_u --char np   # (22.11. 00:50) NP-Soldat (Wuestentarn, Weste, Helm) aus Rodin (rodin_np/ nur lokal), gleiches Geruest/alle Animationen wie der Rodin-Scav: ersetzt exbloke3dpa/-pab, alte Varianten (alternativeModels) raus
python3 -I rodinscav.py out_u --char project   # (22.11. 00:50) Projekt-Soldat (Sci-Fi-Helm, olivgruene Weste) aus Rodin (rodin_project/ nur lokal), gleiches Geruest/alle Animationen wie der Rodin-Scav: neue Koerper B1ProjectTrooper01/B01, Vorlagen ProjectTrooper(RPG/HMG), freigeschaltet wie NP
python3 -I rodinscav.py out_u --char coll   # (22.11. 00:50) Kollektiv-Krieger (Schaedel-Cyborg, Chrom) aus Rodin (rodin_coll/ nur lokal), gleiches Geruest/alle Animationen wie der Rodin-Scav: neue Koerper B1CollectiveWarrior01/B01, Vorlagen CollectiveWarrior(RPG/HMG)
python3 -I rodinscav.py out_u --char nexus   # (22.11. 00:50) Nexus-Soldat (schwarze taktische Ausruestung) aus Rodin (rodin_nexus/ nur lokal), gleiches Geruest/alle Animationen wie der Rodin-Scav: neue Koerper B1NexusTrooper01/B01, Vorlagen NexusTrooper(RPG/HMG)
python3 -I rodinscav.py out_u --char scav --lp   # (22.11. 18:36) Low-Poly-Fassung (~1/4 Dreiecke, 512er Seite) als <modell>_lp.pie - ersetzt im Paket das Original (lowpolydefault.py)
python3 -I rodinscav.py out_u --char np --lp   # (22.11. 18:36) Low-Poly-Fassung (~1/4 Dreiecke, 512er Seite) als <modell>_lp.pie - ersetzt im Paket das Original (lowpolydefault.py)
python3 -I rodinscav.py out_u --char project --lp   # (22.11. 18:36) Low-Poly-Fassung (~1/4 Dreiecke, 512er Seite) als <modell>_lp.pie - ersetzt im Paket das Original (lowpolydefault.py)
python3 -I rodinscav.py out_u --char coll --lp   # (22.11. 18:36) Low-Poly-Fassung (~1/4 Dreiecke, 512er Seite) als <modell>_lp.pie - ersetzt im Paket das Original (lowpolydefault.py)
python3 -I rodinscav.py out_u --char nexus --lp   # (22.11. 18:36) Low-Poly-Fassung (~1/4 Dreiecke, 512er Seite) als <modell>_lp.pie - ersetzt im Paket das Original (lowpolydefault.py)
python3 -I infmaps.py out_u       # (22.11. 20:26) Normalen-/Glanzkarten fuer alle Rodin-Infanteristen (High- und Low-Poly-Seiten); NACH rodinscav.py --lp, VOR lowpolydefault.py
python3 -I scavcars.py out_u      # (22.11. 23:41 / 23.11. 00:16) Scav-Fahrzeuge aus Kartenautos (alle exakt geradegerueckt, Suzuki aus den Texturkoordinaten neu aufgebaut): Pickup mit Turm-MG + Rodin-Schuetze, Chevy/blauer PKW/Suzuki mit Dachluken-MG (Rodin-Schuetze), Camper-Van (Van-Groesse) mit 2 kleinen Fenster-MGs; NACH bbaagunner.py/modsetup.py und rodinscav.py --lp (Schuetze = Rodin-LP fireknee3d-aim)
python3 -I rodingunner.py out_u   # (24.11. 15:19) Scav-MG-Halterung (Turm, Nester, Posten): Rodin-Schuetze statt des alten Scav (PIE 4, 2 Ebenen); NACH scavcars.py
python3 -I collgunner.py out_u    # (23.11. 02:16) Kollektiv-Laserschuetze als Waffenaufsatz (Rodin-LP-Krieger in Ziel-Haltung + Gewehr, rote Laserbolzen modredlaser.pie, Waffe CollectiveLaserGunner fuer alle); NACH rodinscav.py --lp/infmaps.py, VOR arty.py/glowlevels.py (Auge)
python3 -I menuclean.py out_u     # (16.11. 22:50) Baumenue aufraeumen (MF-Deko raus, je MF-Stellung eine Ausfuehrung, doppelte Varianten raus)
python3 -I bunkermine.py out_u   # (17.11. 18:02-18:18) Betonbunker-Ausbau des Scav-Bunkers (Forschung), Mine A0Mine, Landezonen-Lichter rot/blau; VOR impostors.py
python3 -I pitbunker.py out_u     # (24.11. 15:33) Ausbau: Betonbunker in die Sechseck-Sandsackstellung, Scav-Bunker in die quadratische (modupgrade); NACH bunkermine.py
python3 -I trains.py out_u       # (21.11. 00:21) Zugsystem: Schienenbus- und Feuerwehr-Lok, Truppenwaggon, MG-Flachwagen, Gleisstuecke, Gleis A0RailTrack, Lokschuppen A0RailDepot (Engine modrail); NACH bunkermine.py (A0Mine), VOR impostors.py
python3 -I bridges.py out_u      # (22.11. 18:27) Strassen- und Eisenbahnbruecken ueber Wasser (Engine modbridge); NACH trains.py
python3 -I roads.py out_u          # (22.11. 20:50) Strassen A0Road (Engine modroad: fertig = Strassenkachel, Krater zerstoeren sie); NACH trains.py/modsetup.py
python3 -I impostors.py out_u   # (17.11. 18:02) alle Einheiten weit herausgezoomt als Sprite (8 Blickrichtungen, Atlas page-1300..); NACH allen Modell-/Vorlagen-Skripten
python3 -I wzhd/wzhd.py --pack out_u   # (18.11. 12:03) Original-WZ-Knoepfe in HD + Glow, eigene Knoepfe im WZ-Stil (images/wzhd.img)
python3 -I trucksfree.py out_u   # (18.11.) Lkw + Oeltanker sofort ausbildbar (alle Teile frei)
python3 -I airwar.py out_u       # (18.11. 17:52) Luftkampf: Flieger-Waffen (ausser Bomben/Bunker-Buster) erfassen auch Luftziele (Engine modairwar); NACH allen Waffen-Skripten
python3 -I tcmaskfix.py out_u   # (18.11.) Teamfarben-Kennung ohne Maskendatei entfernen (spart vergebliche Suche + Fehler beim Kartenstart)
python3 -I arty.py out_u        # Steilfeuermodus: <Waffe>_ARTY-Fassungen (26.11.: nur grosse Kanonen + Raketenartillerie), Reichweite x Prozentsatz der Panzer-Kanone (Engine modarty); NACH allen Waffen-Skripten
python3 -I ams.py out_u          # (23.11. 03:05) AMS-Tuerme (Vindicator-Zylinder + Assault Gun / Laser-Muelleimer, grau), Raketenabwehr-Werte, leuchtende Tracer fuer alle AA-Waffen, Treffer-Funke modspark.pie; NACH arty.py
python3 -I scavpropimd.py out_u   # (21.11. 15:52 "Antriebe im Einheiteneditor unsichtbar") Fahrwerk-Modelle der Ruempfe auch fuer die -Scav-Laufwerke (sonst unsichtbar)
python3 -I propmodel.py out_u    # (20.11.) baubare Pluenderer-Laufwerke ohne Modell -> Modell des Grund-Laufwerks (Konstrukteur-Knoepfe, Assert-Flut)
python3 -I trapfix.py out_u       # (20.11. 02:13) Beton-Panzersperren ab Start baubar, alte Sprite-Igel (A0TankTrap) aus dem Baumenue
python3 -I sandbaglow.py out_u    # (20.11. 02:13) alle Sandsaecke 20% niedriger (Graeben, Gruben, Mauern, Nester, Raketen-/Moerserstellung); am Ende
python3 -I glanzbau.py out_u      # (20.11. 11:35) Glanz- und Normalenkarten fuer die Gebaeude (Bauwerks-Texturseiten), Modelle verknuepft; NACH allen Bauwerks-Skripten
python3 -I factorycenter.py out_u  # (24.11. 16:42) Scav-Fabrikmodell (Fabrik, Cyborg-Fabrik, Scav-Fabrik) auf die Feldmitte; NACH glanzbau.py
python3 -I scavlabtex.py out_u    # (29.11. 00:25) Scav-Forschungseinrichtung (page-400) kraeftig aufhellen; VOR glint.py (nimmt page-400 jetzt mit: klassisch hell)
python3 -I glint.py out_u         # (26.11.) Scav-Seiten + Solarpaneele: Glanzkarten "_glint" (Engine: klassisch hell + nur Sonnenreflexe) statt gerichteter Beleuchtung; NACH glanzbau/factorycenter, VOR pieorder/ktx2pack
python3 -I pieorder.py out_u      # (20.11.) Sicherheit: NORMALMAP vor SPECULARMAP in allen PIE-Koepfen, fehlende Karten melden; ganz am Ende
python3 -I oilicons.py out_u      # (21.11. 18:31) Bildkacheln der Oel-Uebersicht aus den echten Modellen (images/modoil.img)
python3 -I scavspeed.py out_u     # (22.11. 16:18) Scav-Ketten/-Halbketten mit Tempo und Gewicht der normalen Fassung (Panzer so langsam wie Vanilla); NACH allen Antriebs-Aenderungen
python3 -I scavwheels.py out_u     # (22.11. 23:16) neues Laufwerk "Scavenger Wheels" (wheeledB-Scav): schwarze TEL-Raeder, je Rumpf eigenes Modell (Achsen, Lage und Radgroesse aus dem Vanilla-Rad des Rumpfes); NACH scavspeed.py
python3 -I scavtracks.py out_u     # (22.11. 23:41) neues Laufwerk "Scavenger Tracks" (trackedNX-Scav): Ketten des Vanilla-Nexus-Fahrgestells am Platz der Vanilla-Kette jedes Rumpfes; NACH scavspeed.py
python3 -I scavcampaign.py out_u  # (22.11. 16:22; hiess zuerst scavmodel.py und verdeckte damit die gleichnamige Modell-Hilfsbibliothek) Kampagnen-Scavs (B1BaBaPerson01) mit dem Rodin-Modell statt Sprite; Sprite als seltenere Variante
python3 -I kanon.py out_u        # (22.11. 17:46) Kampagne = Kanon: Mehrspieler-Werte raus (auch Forschung), Verteidigungsbauten mit Vanilla-Werten; GANZ AM ENDE
python3 -I loadfix.py out_u      # (23.11. 04:00) Lade-Fehler vermeiden: verzweigte Forschungs-Kategorien (Power nach kanon.py) verwerfen, gleiche Reichweiten -> gleiche Trefferchancen; NACH kanon.py
python3 -I defrange.py out_u     # (27.11. 22:05 "Reichweite von Verteidigungsanlagen wieder erhoehen") Verteidigungsbauten mit Direktfeuer x1,5 Reichweite + Sicht (Kopien <Waffe>-Def), Artillerie bleibt; NACH kanon.py/loadfix.py
python3 -I lowpolydefault.py out_u   # (22.11. 20:01) Low-Poly-Infanterie ist Standard: X_lp.pie ersetzt X.pie (Originalnamen), High-Poly + ihre Seiten nur in hp_reserve/ (AR-Mod spaeter); VOR clean.py
python3 -I rodinonly.py out_u   # (23.11. 23:24) nur noch Rodin-Infanterie: alle Scav-Koerper zeigen das Rodin-Modell, alte Modelle/Animationen/Seiten raus (Referenz in archiv/alte_scavs); NACH lowpolydefault.py
python3 -I crouchrun.py out_u   # (26.11. 19:32) Laufen geduckt NUR im Oberkoerper: Rodin-Laufanimationen Rumpf/Kopf/Arme/Waffe +16 Grad (Engine kippt die Figur nicht mehr); NACH lowpolydefault/rodinonly
python3 -I scavfactory.py out_u   # (23.11. 19:29) Scav-Fabrik: alle Teile der Scav-Fahrzeugvorlagen (Jeeps, Raketen-Jeeps/-Buggies, Busse, Feuerwehr, Autos ...) fuer Scavenger-Spieler (modsetup.js); NACH kanon.py/lowpolydefault.py
python3 -I scavflash.py out_u     # (26.11.) Muendungsfeuer fuer eingebaute Scav-Waffen (Anschluss an der Laufmuendung von Trike/Buggy/Jeep), Bus-Kanone + Scav-Hubschrauber-MG in Vanilla-Groesse
python3 -I mdwall.py out_u         # (28.11. 19:17, 20:17 korrigiert) Mayday-Betonmauer mit Warnstreifen "Concrete Rampart" (A0MaydayWall): symmetrisch, Reliefpfeiler, dunkelgruene Nischen, Gang, Zaun beidseitig; 4 WZ-Stuecke (gerade/Kreuz/T/Ecke) + Textur page-1430; NACH kanon.py, VOR modsetupend/ktx2pack
python3 -I mdprops.py out_u        # (28.11. 21:49) Mayday-Kleinteile: Sandsack-Mauersatz A0MaydaySandbags, Zelte weiss/braun/gruen (Kaserne 1x1), Container A0MaydayCrate, Solarpaneel A0MaydaySolar; Seite page-1432; NACH mdwall.py
python3 -I mdbuild.py out_u        # (28.11. 21:49) Mayday-Gebaeude: Bogenhalle (Kaserne 2x2), Aussichtsturm (Sensor), Portalkran A0BaBaCraneMD (Dreh-Turm), Satellitenstation (Uplink 2x2), Buerokomplex (Forschung 2x2) + eigene Ruinen ModRuin_M_*; NACH mdprops.py
python3 -I concretestart.py out_u   # (29.11. 00:29) Beton ab Start: Betonbunker + Bunker in Stellungen baubar, Beton-Varianten Ausbau UND eigenes Bauwerk (Engine validLocation), Hardcrete ab Start erforschbar; NACH pitbunker/md*.py
python3 -I underprop.py out_u      # (28.11. 18:57) Raeder/Halbketten/Ketten "(under)": WZ-Laufwerke je Rumpf darunter geschoben, Aussenkante knapp neben der Rumpfseite; Werte wie die baubaren -Scav-Fassungen; NACH scavspeed/scavwheels/scavtracks/pieorder, VOR modsetupend.py
python3 -I modsetupend.py out_u   # (26.11.) modsetup.js: doppelte Freischaltungen loeschen, enableComponent-Sperre, Freischaltungen auch beim Laden (Kampagne + Gefecht); NACH allen Skripten, die modsetup.js erweitern
python3 -I clean.py out_u
python3 -I validate.py out_u       # (17.11. 21:47) letzte Pruefung: Teamfarben-Masken 1-kanalig, Modelle (Polygone/Texturanimation), Merkmal-Typen - bricht bei Fehlern ab
python3 -I piecheck.py out_u/components out_u/structs out_u/features out_u/effects || { echo "PIE-PRUEFUNG FEHLGESCHLAGEN"; exit 1; }   # (19.11. 16:44) Anzahlen/Indizes aller Modelle (vorher: Infanterie-Modelle luden nicht)
python3 -I glowlevels.py out_u     # (22.11. 22:54) Leucht-Ebenen: rote Kollektiv-Augen + Lichthof/Strahlen, Laborscheiben 178/179 gluehen ab und zu auf, (23.11.) Kommando-Auge pulsiert (Engine modglowlevel); VOR ktx2pack.py
python3 -I labscale.py out_u      # (23.11. 18:38) Labore 177-179 und Old Factory als Bauwerk in Vanilla-Groesse (doppelte Modell-Kopien, 2x2); NACH glowlevels.py, VOR pie4fix.py
python3 -I cmdantenna.py out_u    # (23.11. 04:23) Antenne der Kommandozentrale (blhq) fuer Fahrzeuge einer Kommandeurs-Gruppe, rote Lampe als Leucht-Ebene glowlvl-blink; NACH glowlevels.py, VOR ktx2pack.py
python3 -I pie4fix.py out_u       # (23.11. 03:40) Modelle mit Ebenen-Einstellungen (Leucht-Ebenen) als PIE 4 - sonst bricht das Laden ab (Kollektiv-Krieger, Labore -> keine Partie startbar); NACH glowlevels.py, VOR ktx2pack.py
python3 -I ktx2pack.py out_u      # (22.11. 20:29) Modell-Texturseiten des Mods als KTX2 (UASTC + Mipmaps, wie Warzone selbst; schneller laden, weniger Grafikspeicher); GANZ AM ENDE
