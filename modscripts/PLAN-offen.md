
## CA (19.11. 21:25) Mech: Arme/Laser tiefer+aussen, Glaskuppel, Huehnergang
- Arme samt Laser-Gondeln 4 nach aussen, 5,5 nach unten (Oberarm schaut ~30 % unter den Raketenkaesten heraus, Gondeln x 16,5..26).
- Cockpit: gerippte Glaskuppel (12 Felder rundum, 3 Ringe), dunkles schimmerndes Dunkelgrau statt Blau, hinten weiss, roter Streifen unten.
- Laufzyklus neu (mechwhite.py gait_legs): 16 Bilder aus starren Teilen der Stand-Ebene mit 2-Gelenk-IK (Ruecknie);
  Standphase 60 %, Ferse hebt zuerst ab, dann weich nach vorn und hoch, Zehen kurz hoch vor dem Aufsetzen; Becken wippt; gaitStride 40.
- Engine 24d3e6e: Oberkoerper dreht sich je Schritt ~3 Grad mit (component.cpp modGaitTorsoYaw), Phase passend zu den Bildern.

## CB (19.11. 22:04) Mech: Steilfeuer, Fenster wie Beispielbild, Dach
- Engine bb02e4c: modarty laesst Battle Mechs (CYBORG_SUPER mit gaitStride) in den Steilfeuermodus; Waffen heben sich ~halb so steil
  (Ruhe 30 Grad, Zielen 45 % des Abschusswinkels); Mech steht still (move.cpp Cyborg-Zweig).
- Mod: MechLRM_L/R_ARTY und MechCannon_ARTY (98 Felder, Nachladen x4, mehr Streuung).
- Cockpit: nach vorn gerichtete Halbkuppel = von vorn halbrundes Fenster mit 8 Feldern, Speichen von der Mitte unten, Innen-/Mittelbogen,
  kraeftiger heller Aussenrahmen; Glas als ein durchgehendes Spiegelbild (dunkel, leicht gruenstichig).
- Dach des hinteren Blocks: saubere weisse Platte mit Fugen, rotem Mittelstreifen, zwei Lueftungsgittern.
- (22:21) Cockpit: im aeusseren Ring nur noch zwei Streben (links/rechts, 40/140 Grad), innen bleiben die Speichen.
- (22:21) Ruecken: eigene Platte, ~70 % graue Technik (Gitter, aufgemalte Rohre, Schellen), oben weiss mit rotem Streifen;
  dazu echte Rohre (2 senkrecht, 1 quer) mit dunklen Schellen.
- (22:21) Arme samt Lasern: DX 7 (Gondeln x 19,5..29), DY -6,3.

## CC (19.11. 22:33) Steilfeuer fuer alle (Prozent), Mech rennt
- arty.py allgemein und ans Ende der Kette verschoben: jede Bodenwaffe (ausser Flammenwerfer, Flak, Flieger-Waffen, Bomben, Laser-Satellit,
  Nexus/Befehl, Atom, Moerser/Haubitzen/indirekt ab 1100) bekommt <ID>_ARTY mit Reichweite x 26,13 (= Panzer-Kanone 480 -> 12544).
  Engine 885d99d: modarty fuer alle bodengebundenen Einheiten mit Waffe (Panzer, Cyborgs, Mechs, Kommandeure, Infanterie).
- Mech-Gang: 4 Stufen Gehen->Rennen x 32 Bilder (bmech_run.pie, 128 Ebenen); body.json gaitRunStride 60, gaitBlends 4; Engine waehlt
  Stufe nach geglaetteter Geschwindigkeit (ab 55 % der Hoechstgeschw. -> Rennen), Phase laeuft mit dem Weg.
- Rennen: Standphase 36 % (Flugphase), geduckter (8), Beine holen weit nach hinten (9) und vorn (7) aus, Hub 13, Becken wippt 2.
- Engine: Traegheit (Mechs laufen mit 30 % an, volle Geschw. nach ~2 s), Oberkoerper dreht 5 Grad (Rennen 8), neigt sich beim Rennen 8 Grad vor.
- MechBody powerOutput 500 -> 750 (+50 % Hoechstgeschwindigkeit).

## CD (19.11. 23:00) Combots: schoener, groesser, Schilde, Konzerne
- Abgelehnt (IP): High-Poly-Nachbauten der MF-Combots nach den Bildern; angeboten: eigene Entwuerfe in Konzernfarben (Antwort offen).
- Engine 28e8b96: Konzern-Knoepfe RIMTECH/MIL-AGRO/NEUROPA in der Baustation (y 320); Energieschilde 2-fach gezeichnet
  (durchscheinend + additiv, pulsierend), auch in der Baustation (setEmitEffects/drawEffectPiece).
- Engine b4e367e: parts.json "show" = Anzeige-Vergroesserung im Spiel (1,6), Schrittlaenge mit; Baustation unveraendert.
- Mod: combotshield.py (blaue Ovale, page-480), mfsmooth.py (glatte Normalen ab 65 Grad + 1 Stufe PN-Unterteilung, Beute-Teile x show),
  mfparts.py SHOW 1.6 (Huellkoerper waechst mit).
- (23:21-23:34) hpcombots.py: eigene High-Poly-Combots Aegis (Rimtech, Schwert+Energieschild), Brute (Mil-Agro, Hammer+Drehkanone),
  Stalker (Neuropa, Klingenkrallen); abgerundete Koerper mit eigenen UV-Feldern je Flaeche (2048er Textur + Glanzkarte), Farben vom
  MF-Bild/den Skizzen gemessen; MF-Skelett (Basic) -> MF-Animationen; Vorlagen MFP_Aegis/MFP_Brute/MFP_Stalker sofort verfuegbar;
  Angriffsbewegung nach Katana/Hammer/Rotary-Blade. Nachbau der MF-Designs nach den Bildern abgelehnt (zweimal).

## CE (20.11. 00:45) MF-Combots weiter verbessert, Geisterklicks
- hpcombots.py (Aegis/Brute/Stalker) wieder raus (bu2.sh auskommentiert) - Nutzer: "sieht kein bisschen nach MF aus"
- mfparts.py: Konzernfarben aus den Promo-Bildern (PROMO-Rampen); hdtex.hd_piece_clean (Werkstoffe, Scale2x, ohne Korn/Kratzer), TS 128
- mfretex.py NEU: eigene UV je Teil, Umgebungsverdeckung, Licht-/Kehlkanten eingebacken, Beute-Teile mit; alte Kachelseiten entfernt
- mfsmooth.py: harte Kante erst ab 80 Grad (runder)
- Engine 7ceba70: Ziehrahmen < 14x14 = Klick (Geisterklicks), Klick-Diagnose erweitert (150 Klicks, Bildgroesse, Fenster, naechste Einheit)
- offen: Klicks bei 928/17 (oben rechts) landen im Spiel statt in einem Knopf - nach naechstem Spiel Log pruefen (Bildgroesse jetzt im Log)
- offen: "No ComponentIMD"-Assert-Flut im Konstrukteur (component.cpp:177/388) - welches Bauteil ohne Modell?
## CF (20.11. 01:05) Wunsch 00:54: Farben kraeftiger, Raketen weiss/rot, hoeher aufgeloest
- hdtex.PROMO neu (Rimtech Koenigsblau, Mil-Agro helles Rot), _promo_ramp nach Nutzungs-Anteil (index_histogram) - mfparts + mftanks
- MISSILE_PAL: Rimtech-Raketenarme weiss, Rot wie Bild
- mfretex: 1024/1024/512, Glanz/Normale halbe Groesse, Deckkraft (Alpha) bleibt erhalten (Fehler seit 208: Ausschnitte weg)
- abgelehnt: Fluegel nach Promo-Bild umformen, Bemalung nach Bild umverteilen (Nachbau des Bild-Designs); Fluegel in MF-Daten = graue Platte mit Streifen, ohne Ausschnitt
## CG (20.11. 11:35) Igel am Hang, Solarreihe, Verteidigungsnetz, Minikarte, Glanz/Relief
- Engine 32f937e / Viertel f161292:
  - Panzerigel: PIE-Merker 0x100000 (iV_IMD_MOD_GROUNDLEVELS), jede Ebene einzeln auf den Boden + Hangneigung (display3d modDrawGroundLevels),
    Grenzen des Modells ueber alle Ebenen (imdload); hedgehog.py schreibt 5 Ebenen (TYPE 101200). Ursache vorher: Mauern (WALL) ignorierten NOSTRETCH
  - Solarpaneele (incomeProvide > 0) ohne Ziehabstand (calcLineBuild wie Mauern)
  - Verteidigungslinie: modbuild::planDefenseNet (Hauptgraben 4er-Nachbarschaft, Umwege, Gruben ~alle 5 Felder abwechselnd bewaffnet,
    Verbindungsgraeben nach hinten mit Reservegrube/Kiste/MG, Front zu den Querstrichen, Beharrung der Blickrichtung); Vorschau beim Ziehen;
    Abschnitte je Bauer; alles Linienbau (kein Infanterie-Komplex)
  - Minikarte: lange Seite 112 (x Zoom/16), ab 160 Original-Kacheln bis +25 %
  - Shader tcmask*: Spiegelreflex ab Glanz 0,75 (2,2-fach, Keule 0,11)
  - imdload: NORMALMAP/SPECULARMAP in PIE 2/3 in beliebiger Reihenfolge (Paket 211 hatte bei 1008 MF-Teilen SPECULARMAP vor NORMALMAP -> Ladefehler!)
- Mod: glanzlib.py (Karten-Werkzeuge), solarfix.py (Zellen spiegelnd 0,93..1,0, Zellneigung bis ~10 Grad, Rillen), specmaps.py (Ruempfe/Waffen
  kraeftiger + Normalenkarten), glanzbau.py NEU (47 Gebaeudeseiten, ~440 Bauwerks-Modelle, 132 aus dem Grundspiel kopiert), pieorder.py NEU
  (Kopf-Reihenfolge-Sicherheit), mfretex.py NORMALMAP vor SPECULARMAP
- (erledigt 13:40, s.u.) Wirkung im Spiel pruefen (Gebaeude jetzt gerichtet beleuchtet - zu dunkel? Normalenkarten richtig herum?)
- Nachtrag 13:40-14:30 (Engine 10262e9 + 4bb6f10 / Viertel 07f64e3 + 4710d98):
  - FEHLER gefunden: Modelle ohne NORMALS in der Datei bekamen keine Tangenten -> Shader deutet die Normalenkarte als Objektraum
    ("alles zeigt nach oben", Waende wie Daecher, Glanz falsch). Betraf 704 Modelle (480 Bauwerke inkl. Solarpaneele, 224 Waffen/Ruempfe).
    imdload: bei NORMALMAP ohne NORMALS Ecken nicht zusammenlegen + MikkTSpace-Tangenten aus den Flaechennormalen. Grundspiel hat keine
    Objektraum-Karten (alle 5 Modelle mit NORMALMAP haben NORMALS).
  - FEHLER gefunden: das Spiel laeuft mit VULKAN (Log "Attempting to initialize backend: Vulkan") - der Spiegelreflex stand nur in den
    OpenGL-Shadern. Jetzt auch vk/tcmask*.frag. MERKEN: Shader-Aenderungen IMMER in data/base/shaders UND data/base/shaders/vk!
  - Glas-Regel: Glanz > 0,75 verengt die breite Keule (x(1-0,75*Spiegel)) - Solarzellen wurden im Testbild ueber ~20 Grad ganz weiss,
    jetzt funkeln einzelne Zellen. Test-Renderer: scratchpad/pierender.py (Shader-Formel, Sonne 225/-600/450, Umgebung 0,5, Licht 1)
  - Helligkeit: gerichtet = 0,5 Umgebung + Sonne (Dach ~1,27, Schattenseite 0,5) statt flach 1,0 - wie die Ruempfe seit Wunsch 24
## CH (20.11. 15:35/15:38) Abrissbirne mit Strg, blaue Meldungen weg, Ladezeit
- Engine ac46f6a / Viertel 9720200 (Build laeuft):
  - Strg (ohne Umschalt) + Bagger/Baufahrzeug (bestimmende Auswahl) ueber eigenem, begonnenem Gebaeude = Abrissbirne (CURSOR_DEST),
    Linksklick reisst sofort ab (nicht angehaengt); auch mit Rechtsklick-Befehlen. Ausnahme Munitionsdepot mit Lade-Lkw (Strg+Klick laedt).
    Strg + Ziehen reisst nur noch im Abriss-Modus flaechig ab. display.cpp modCtrlDemolishHover, order.cpp chooseOrderObj, modcrates::wouldLoadSelected
  - Konsole: im Spiel keine System-/Hinweis-Meldungen mehr im blauen Kasten (Verlauf mit ^ bleibt), Chat (Spieler/KI) weiter sichtbar.
    Obere Infozeile ("Gruppe 2 ausgewaehlt") bleibt - Nutzer fragen, falls die auch weg soll
  - Ladezeit-Messung "MOD-Ladezeit Modell-Texturen" (je Texturart PNG/Vorb./Hochl./Mip/Mip-Hochl.) - Vorladen 5,3 s -> 10,4 s seit Paket 212
  - Arty base/Igel-/Minenfeld in Plan-Kacheln (Viertel), Vulkan-Spiegelglanz, Tangenten ohne NORMALS (s. CG)
- (15:43) Infanterie haengt in Sandsackwaenden (Engine 3c323ef / Viertel f99d789): Ursache = WZ-Wegsuche glaettet mit Zwischenrichtungen,
  Wegpunkte lagen in geschlossenen Waenden/hinter Ecken (nie erreichbar, kein Neuplanen). Jetzt: astar ohne Zwischenrichtung in/neben
  Stellungen (fortNear 3x3), keine Diagonale ueber Stellungsecken, Wegpunkte dort auf Feld-/Blockmitte (modfort::pathPoint, Bits 0x20/0x40
  = Blockanfang); Sicherheitsnetz modfort::noteClamped/stuckTick: 1,5 s an der Wand ohne Annaeherung -> moveDroidToNoFormation neu
- (15:52/15:57) Engine 1aefafc / Viertel 2c94ba0:
  - Munition: leer = kein Schuss mehr (combFire, modammo::outOfAmmo; vorher 10x Feuerpause - Salvenwaffen merkten kaum etwas); Rumpf-MG der
    Panzer schweigt bei leerem Panzer; Vorrat je Waffe = 2 Minuten Dauerfeuer aus Grundwerten (Salve/Pause/Nachladen, _ARTY wie Grundwaffe),
    Summe ueber alle Waffen der Einheit; Flugzeuge ohne Mod-Munition (WZ-Aufmunitionieren). Ursache "Raketen in Sekunden leer": fester Vorrat
    24 Raketen = 6 Salven Raketen-Jeep / 3 Salven 8er-Batterie (~26 s Dauerfeuer), MG 110 s. Feuerrate selbst normal (Salve 4-8 in 0,4-0,8 s)
  - Graeben: neuer Weg SOFORT, wenn die Wand die Einheit im Spielschritt ohne Annaeherung aufhaelt (modfort::noteClamped(alte Pos.),
    afterDroidUpdates nach den Einheiten im Spielschritt), hoechstens 1x je Sekunde; Ziel selbst in der Wand und < 1 Feld -> stehen bleiben
- (16:02) Nutzer: gleiche Ausdauer (2 Min) und Flugzeug-Ausnahme NEIN -> zurueck (Vorrat wieder je Waffenart wie 16.11., Flugzeuge mit
  Mod-Munition); bleibt: leer = kein Schuss, Rumpf-MG schweigt leer. Cheat-Menue: MFP_Rimtech/MFP_MilAgro/MFP_Neuropa wieder drin
  (andere MFP_* weiter ausgeblendet). Engine 713f8b9 / Viertel d2aea2b. Installiert 16:05: 01dda1b / bad0826 / Mod 212
- (16:35) Module: Engine waehlte als Fabrik-/Kraftwerk-/Forschungsmodul das zuletzt geladene = Gegner-Kopie "-Orig" (nie erforscht) ->
  kein Modulbau moeglich (nirgends). Jetzt echtes Modul bevorzugt (initModuleStats mit ID). Baumenue: Zaehler ueber ALLE Fabrik-/
  Kraftwerksarten summiert (vorher letzte Art). sc_post.py: A0BaBaFactory/A0BaBaVtolFactory 5 Stufen, A0BaBaPowerGenerator 3 Stufen
  (gleiches Modell; im Scav-Aussehen sind Module unsichtbar - auch bei A0LightFactory sind alle Stufen dasselbe Scav-Modell -> Nutzer
  fragen, ob sichtbare Scav-Anbauten gewuenscht). Engine ae0d07c / Viertel de152ea, Paket 213 im Bau
- (16:42) Bagger: (1) Bauteile B2crane2/scavCrane2/wheeled01-Scav/tracked01-Scav nie freigeschaltet -> Vorlage "Bagger" (ConstructorDroid)
  und Abriss-Fahrzeug nie in der Fabrik; availfix.py schaltet sie ab Spielstart frei (+ B2crane2 designable). (2) Eigenstaendig: order.cpp
  orderSelectedStatsLocDir - bei >= 2 gewaehlten Baggern geht ein Bauauftrag an EINEN (frei/nur helfend zuerst, sonst wenigste Projekte,
  dann naechster zum Ende seiner Warteschlange; alle beschaeftigt -> anhaengen statt Baustelle aufgeben); modbuild::autoHelp - nach eigenem
  Bau 1 s untaetig -> hilft beim naechsten eigenen Bau <= 12 Felder (nicht nach Spieler-Fahrbefehl, keine Abrissbaustellen).
  Linienbau (Mauern ziehen) unveraendert alle gemeinsam. Engine a9003ed / Viertel bab2b8c, Paket 213 im Bau
- (16:52) Auswahl-Trefferflaeche fuer ALLE Einheiten genau (Engine 3814d83 / Viertel 2a6f9f6): modpick.cpp - beim Zeichnen meldet
  pie_Draw3DShape (Rekorder pie_SetPickRecorder) jedes Modellteil der Einheit mit Matrix; Klick/Hover trifft nur echte Dreiecke im Bild
  (+2 px Rand), bei Ueberlappung gewinnt die kamera-naechste Oberflaeche (modDroidUnderMouse, mouseTarget + itemUnderMouse). Ring/Balken
  zaehlen nicht mehr; Radar-Echos (Blips) alte Kastenpruefung. Vorfilter 2,5x Rumpfradius. Paket 213 fertig (Bagger-Freischaltung in modsetup.js)
- (16:49) Oel-Wirtschaft geprueft -> Doc "Oel-Wirtschaft - Aufbau, Regeln, Pruefliste" (claude.ai/artifact/D7C1tSzCGHT1stYpsKBb5z).
  Behoben: Viertel-Pipeline - Rohre verbanden sich nicht (Nachbar 2 Feinfelder weiter, geprueft wurde +1) -> Kanten-Nachbarn je PS
  (Engine ba04d8d / Viertel 020fdf4). OFFEN (Nutzer entscheidet): 2 Lkw-Tank-Falle (Fracht-Lkw tanken an leerer Tankstelle, Wirtschaft
  friert ein), 3 Pipeline ohne Vorrang fuer hungriges Kraftwerk (Raffinerie mit HQ-Notstrom frisst alles), 4 Gratis-Lkw/Tanker je
  Kraftwerk beliebig wiederholbar, 5 Foerdern nur mit Kraftwerk-Verknuepfung (5. Turm still), 6 Karten-Wassertuerme gemeinsames Lager
  aller Spieler, 7 Lkw laedt nach statt hungriges Kraftwerk, 8 Energie verfaellt bei vollem Speicher, 9 Raffinerie-Anschluss 5x5 statt 3x3
- (17:46) NEUER OELKREISLAUF (Engine 506cb34+10f589e / Viertel 73e3cfb+57eac02, Paket 214): Oelturm foerdert sofort, 1 Fass/180 s, 20 Plaetze,
  ohne Kraftwerk (power.cpp ruft extract nicht mehr); Rohoel nur -> Raffinerie (Pickup/Pipeline, Anschluss 3x3 = PS Feinfelder); Tanker
  (veredelt) -> hungriges Kraftwerk (<=180 s, vor dem Nachladen) > Tankstelle <6 > Lager nahe Kraftwerk > Kraftwerk > Tankstelle voll;
  Energie je Fass 100*Leistungspunkte/55*Energie-Einstellung (+10 % Lager); 180 s Laufzeit; Kraftwerk/Tankstelle starten leer;
  Strompflicht (modoil::dutyStarted) erst ab erstem Fass/echter Quelle; Raffinerie-Notbetrieb 40 s ohne Strom; Geschenke einmal
  (s_gift, Save-Tag 10), Duty Save-Tag 11; letzter Tanker -> sofort Ersatz an Fabrik; Frachter-Tank Reserve 10 %, 50 % Tempo, nur
  Tankstellen mit Vorrat; Tankstelle = ScavRepairCentre (fuelstation.py, ab Start, heilt bis 50 %; RTR bevorzugt Reparaturstation);
  modoilui: PowerDown-Blitz-Plakette, Oelfass-Warnung, Oel-Fenster oben rechts (Knopf), Ladebalken orange; Umspannwerk WZ-Texturen
  (substation.py), Tesla-Blitze + ID_SOUND_POWER_SPARK (effects.cpp). Windows-Build brach an modpick NEAR (Windows-Makro) -> PICK_*.
  Doc neu geschrieben. OFFEN (Nutzer entscheidet): Bereitschafts-Kraftwerk ohne Oel-Einnahme, Kraftwerk ohne Durchsatzgrenze, Vorrat
  ohne Obergrenze, Energie verfaellt, Pickup-Ersatz, Hinweis ohne Tankstelle, Rueckzug >50 % nur Tankstellen; spaeter Audiohinweis.
- (19:06) Engine ac6be0d / Viertel cf34c5f, Paket 215: Umspannwerk PFLICHT (modgrid subMode immer fuer Oel-Spieler, kein Direktstrom vom
  Kraftwerk), Strompflicht ab Start, keine Bereitschaft; Solar nur mit Umspannwerk-Anschluss, 1 Energie/10 s je Paneel (modlava,
  modgrid::solarPanelsConnected); letzter Pickup UND Tanker gratis Ersatz, autoTrain aus; Tanker haelt 3 s + truckbeep.ogg
  (truckbeep_snd.py); Raffinerie-Fortschrittsbalken + Dampf; Kaserne = Kryo-Farm (barracks.py, Stat "barracks", CYBORG FACTORY,
  bildet PERSON+Cyborgs, Fabriken nicht mehr fuer Oel-Spieler); Platzier-Ringe (modoilui); Oel-Fenster mit Umspannwerk/Solar.
  OFFEN: Kraftwerk ohne Durchsatzgrenze (Vorschlag 4 Faesser/3 min), Vorrat ohne Obergrenze, HQ-Notstrom behalten?, Fabrik ohne Strom
  keine Baufahrzeuge (Festfahren), Kampagne mit Strompflicht, SPAETER: grosses Oellager (schwarze Lagerhallen), Audiohinweis voller Turm.
- (19:23) Feldbau: Strg + Ziehen = Rechteck fuer jedes Gebaeude (edit3d modFieldBuild/modFieldLatch, structure calcFieldRows, hci queued
  Zeilen als DORDER_LINEBUILD, Vorschau display3d). Engine c26cc7a / Viertel e35e2a6. Paket 215 fertig (Kaserne, Lkw-Piepen, Tankstelle).
- (21:00) INSTALLIERT: Engine c26cc7a / Viertel e35e2a6 / Mod 215 (Oelkreislauf neu, Umspannwerk Pflicht, Kaserne, Feldbau, Auswahl-Treffer genau)

## CI (20.11. 21:27-23:10) Absturz Bau-Menue, Combots neu nach MF (Animation + Klaenge)
- Absturz 21:26 (Bau-Menue nach Spielstand laden): modcombot Part::shape / modicbm / modoilui hielten Modellzeiger ueber das Neuladen
  hinweg -> an modelCacheStale() gehaengt; Karten-Hoehe am Rand geklemmt (modoilui ringAt, modgrid). Engine 4616f28 / Viertel 28f0053.
- (21:43 "NICHTS stimmt ... SEHR sorgfaeltig", 22:11 "vergiss nicht die sounds") Combots komplett neu nach mfatigue.exe + MF-Daten:
  * mfanim3.py (NACH mfparts.py, ersetzt mfjetanim.py): anims.json v3 (95 Animationen, 28 Knochenplaetze, Gewichte je Knochen,
    Ereignisse), Gang-Stufen je Beinsorte aus objinfo.tbd, Angriffe je Arm (R/L), Klang-Nummern je Teil; parts.json "bones"
    (Skelett je Einzelteil aus den GRP-Verbindungen), "ground", "legweapon" (MF-Beine mit eingebauter Waffe, als Arm gefuehrt).
  * mfmirror.py (NACH mfsmooth.py): MF ist linkshaendig (x rechts, -y vorn, z hoch) -> alle mfp_*.pie + Leucht-Anbauten an z gespiegelt,
    parts.json "mirrored": 1. Vorher nur gedreht = Combot schaute nach hinten und war seitenverkehrt.
  * Engine modcombot.cpp neu (Daten/Mathe/Flug/Zeichnen): Grund-Schicht (Gang-Stufe nach Hoechsttempo, Rate = gemessenes Tempo /
    Stufentempo, standturn, attackidlestill, stand, Jet TakeOff/Fly/Idle/Land) mit Ueberblenden + Angriffs-Schicht (einmal je Schuss
    ab kurz vor dem Schuss-Moment 0x1; Duell-Schlag: Treffer-Moment 0x200 genau auf modduel HIT_DELAY_MS) + Treffer-Zucken (hit_*).
    FIRING ohne Duell loest KEINEN Angriff mehr aus (war die Dauerschleife). modduel::swingSlot().
  * Klaenge: Grund-Schicht 0x10 = Schritt (mfs100), Angriff 0x20/0x40 = Servos (102/101), 0x200 = Treffer (Teil +0x9c, sonst 103/104),
    Zerstoerung (+0xa4) beim Zusammenbruch der Leiche und beim Abschlagen, Jetpack-Schub 65. mfsound.py: Nahkampfarme ohne +0x98
    bekommen weaponWav mfsilent.ogg (Treffer klingt aus der Animation); Schritte/Servos leiser (VOL).
  * Sprungduesen: flightOffset hebt ab, wenn auf dem Weg (3 Felder voraus) ein fuer Raeder gesperrtes Feld liegt.
  * conceptarms.py setzt "anim" (Breitschwert -> Katana-Angriffe), gdiwalker.py ohne "bones" (Engine-Ersatz aus der Armkette).
  * Pruefbild: scratchpad fkt/combotview.py (setzt wie die Engine zusammen; Seite/vorn/hinten, Gang, Angriffe).
- Engine 47cf58f / Viertel 3a5c2c4, Paket 217. OFFEN: im Spiel pruefen (Blickrichtung, Seiten, Lautstaerke der Schritte).

## CJ (20.11. 23:03) "ALLE Texturenzuweisungen 1:1 mit MF", autonomes Arbeiten
- Ursache: Art/Konzern/Seite der Teile waren aus der FORM geraten (mfskel-Klassen, arm_corps). Jetzt aus der Teiletabelle von MF selbst:
  mftable.py liest objinfo.tbd (Anfang DATA): Arme 6 GRP-Verweise = [links X,Y,Z],[rechts X,Y,Z], Beine/Torsos 3 = X,Y,Z
  (22 Arm-, 16 Bein-, 13 Torso-Sorten, 203 Netzgruppen). mfparts.reclass() setzt g['corp'], g['side'], g['grp'].
  Korrigiert: Beine mit Waffe (Laser, PowerPulse, DrunkMissile, Armor, HighSpeed-Neuropa) und Haubitzen-TORSO liefen als "Arme";
  Plasmakanone X/Y vertauscht (MF-Tabelle: Chunk 11/8 = Rimtech); Hedoth-Teile (Alien, MultiClaw, ProtoBlast: 16-Bit-Texturen,
  Konzern -1) fehlten ganz -> jetzt 203 Teile (120 Arme, 46 Beine, 37 Torsos).
- Haltepunkte nach MF-NAMEN (mfanim3.py): Torso auf dem Becken 0x761d9ba0, Arme 0x5a8a5abd (rechts) / 0x6d6bbd2e (links), Muendung
  "Launch_1" (parts.json "launch", noch ungenutzt); vorher letzter Punkt des Beckens -> PowerGun-Beine: Torso 14 zu tief.
  Weitere MF-Punktnamen: SFX_1, TSFX_1, Attach, Attach_Banner, Energy_Shield, Jet_Pack, Right/LeftJumpJet, ENERGY_TRAIL_1/2, ROTARYBLADE.
- Eingebaute Waffen (MF: Torso Howitzer/Flak/Tracer/EMP/DrunkMissile, Beine Laser/PowerPulse/PowerGun/BlastPulse/DrunkMissile):
  Stat "MFB_<Teil>", body weaponSlots 3, parts.json "weapon"; fertige Vorlagen und Baustation (Engine) haengen sie an (max. 3 Waffen).
- (23:46 "Der GDI Walker hat nichts, aber auch GAR NICHTS mit MF zu tun") GDI-Walker = JUGGERNAUT (juggernaut.py, WZ-Mech-Basis).
  Die MF-Geh-Variante vom 17.11. (MFP_GDIWalker, GDIArt_*, MFT_GDIArt_T0, MFB_GDIArt_T0) war ein Ueberbleibsel -> gdiwalker.py entfernt
  sie jetzt nur noch; MFA_GDIArt_A0 bleibt als reiner Wert fuer alte Spielstaende. NIE wieder GDI-/Fraktions-Einheiten aus MF-Teilen.
  Paladin: BroadSword_A1 + RoundShield_A1 (beide Rimtech). MFP_<Sorte>: Arme vom Konzern 0.
- Pruefung: scratchpad chk/texcheck.py (jedes Einzelteil: fertige Textur gegen MF-Netztextur mit Konzernpalette) -> 801 Teile, 0 auffaellig.
- Engine edb6ede / Viertel d833f54 (Runde 3; davor b9a5596): Waffenanker nach Teil (muzzleConnector, 4. Punkt am Huellkoerper),
  Artillerie-Waffe vorn, Hedoth-Vorlage; eingebaute Waffen (Baustation, Schuss-Animation des Teils), Flug: Fuesse nie unter dem Boden
  (MF-Abheben duckt 31 Einheiten tief), Landen endet beim Aufsetzen der Lande-Animation, "standcrewless" ohne Besatzung.
- OFFEN: Muendungspunkte aus "launch"; 4. Waffe (Torso- UND Bein-Waffe zugleich) geht nicht (MAX_WEAPONS 3).
- (21.11. 00:15) INSTALLIERT: Engine 47cf58f / Viertel 3a5c2c4 (Runde 1: Animator, Klaenge, Absturz-Fix 21:26) + Mod 221
  (MF-Teiletabelle, Hedoth, eingebaute Waffen, MF-Geh-Variante des GDI-Walkers entfernt). Runde 3 (edb6ede / d833f54) baut noch:
  Baustation haengt eingebaute Waffen an, Flug ohne Einsinken, Waffenanker nach Teil, standcrewless, Hedoth-Vorlage.

## CK (21.11. 00:21 / 12:30 / 12:44) Scav-Oberkoerper, Zugsystem, Verteidigungsnetz-Knopf, Frisuren, kniende Schuss-Animation
- Verteidigungsnetz (Engine 68dc596 / Viertel 7321eb3, INSTALLIERT 21.11. 12:40): "Defend" stellt nur noch Kampfeinheiten auf (keine
  Bauwerke), neuer Schlachtplan-Knopf "Defence net" (M_DEFNET) nur fuer Bauer = Grabennetz (modbuild::planDefenseNet).
- Scav-Oberkoerper (infbody.py + scavbody.py, NACH infhead.py): Rumpf neu aus Ringen in V-Form (Taille schmaler, Brust/Latissimus breiter,
  Brustmuskeln, Trapez, Schulterblaetter, Wirbelsaeule; Masse in scavbody.RINGS/torso_geo), Rumpf 0,5 kuerzer (Guertel-Schulter 29 % ->
  26 % der Hoehe; Kopf/Arme/Waffe ruecken mit, danach x1,026 = gleiche Gesamthoehe), Oberarme neu (Deltamuskel, Bizeps vorn, Trizeps),
  Unterarme glatte Normalen; Ziel-Animation: Oberarme sitzen an den Schultern (zweigliedrig neu). Nur Scav-Seiten (punk*/soldier*),
  13 Modelle x 4 Haltungen. Hautzeichnung infskin.new_body: Licht von vorn UND hinten oben, Bauchmuskeln, Nabel, Saegemuskel,
  Schluesselbein, Latissimus-Kante, Wirbelsaeule, Rinne Deltamuskel/Bizeps; Rumpf-Texel = Zeilen ab 144 der 256er Seite.
  WICHTIG Normalen-Richtung: in diesen Modellen zeigt cross(p3-p1, p2-p1) nach INNEN (so wie die Engine sie rechnet) - neue Flaechen
  und NORMALS-Zeilen genauso (infbody.tri/normal_line). cnc3inf.py nimmt seine Vorlage aus cache_prebody (Stand vor infbody).
- (12:44) Frisuren: infhead.py hatte die Haare mit dem Kopf auf 0,68 gestaucht (kuerzere Stacheln = weniger leuchtendes Rot/Petrol).
  follow(..., P0): was von der Kopfhaut absteht, behaelt die Originalform (nur der Ansatz sitzt auf dem neuen Kopf). Textur unveraendert.
- (12:44) Kniende Schuss-Animation nach den Sprites: infkneel.py (NACH infbody, VOR infscale) -> fireknee3d<x>-kneel.pie aus
  fireknee3d<x>.pie (Oberkoerper/Arme/Waffe Bild fuer Bild, um Kniehoehe tiefer; rechtes Knie am Boden, linker Fuss vorn; Gelenke aus den
  Beinmodellen). Engine component.cpp modAimVariant: im Freien je Einheit+Gefecht abwechselnd kniend / wie bisher; in Graeben, Gruben,
  Kratern, an Sandsack-/Grabenwaenden immer die Ziel-Animation (-aim, "ueber Kopf").
- Zugsystem (Engine modrail.cpp/.h, Paket trains.py):
  * Gleis A0RailTrack (DEFENSE, "passable", ziehbar wie Mauern) + Schlachtplan-Knopf "Rail line" (modbuild::planRailLine, 8er-Nachbarschaft,
    um Hindernisse, vorhandene Gleise mitbenutzt). Gleisraster = Original-Kacheln (DIST_TILE). Verbindungen: gerade immer, schraeg nur ohne
    geraden Umweg ueber ein Nachbarfeld. Engine zeichnet Gleisstuecke (modrail_half/diag/hub.pie) entlang der Verbindungen, im Bau
    durchscheinend; Bauwerksmodell blrailtrack.pie nur fuer Vorschau/Knopf.
  * Lokschuppen A0RailDepot (Fabrik, "trainDepot": true, 1x2): baut nur Schienenfahrzeuge (validTemplateForFactory), neue Fahrzeuge aufs
    naechste freie Gleis (<= 9 Felder), neue Waggons kuppeln an eine Lok in der Naehe.
  * Loks TrainLocoBus (Schienenbus, 540/s) und TrainLocoFire (Feuerwehr-Lok, 640/s), Waggons TrainWagonTroop (10 Infanteristen, modapc)
    und TrainWagonMG (Sandsack-Ring, schweres MG); Laufwerk RailBogie; 6 Vorlagen (mit/ohne Waffe). Vorlagen ohne Turm erlaubt (design.cpp).
  * Fahren: moveDroidToBase -> modrail::routeTrain (Dijkstra im Gleisnetz zum Gleis naechst dem Klick; liegt das Ziel naeher am Zugende,
    faehrt der Zug rueckwaerts = "rev"), moveUpdateDroid -> updateTrain (Linie aus Weltpunkten, Fahrzeuge auf Streckenlage, Anfahren 170,
    Bremsen 260 /s^2, haelt vor fehlendem Gleis). Waggon auf Lok klicken = ankuppeln (max 8). Infanterie auf Lok klicken = einsteigen;
    Unload an Lok/Waggon. Zuege nicht im Spielstand: nach dem Laden kuppeln Waggons direkt hinter einer Lok wieder an.
  * Engine 3e895ee / Viertel b1614485 (enthaelt auch die kniende Animation) - baut. Paket 224 = Zuege + Frisuren + kniend + Oberkoerper.
- OFFEN Zuege: Abkuppeln, Weichen-Wahl bei mehreren Wegen (immer kuerzester), Bruecken ueber Wasser, Zusammenstoss mit Einheiten auf dem
  Gleis, KI benutzt keine Zuege, Spielstand der Zuege (Linie/Kupplung).

## CL (21.11. 15:25-16:30) Combot-Nahkampf nach MF, Oel-Autopilot, Zuege groesser, Gleise neu, Baumenue-Symbole
- Aufzeichnung 15:24: Hiebe 1,5-2 Felder vor dem Gegner (Duell ab 256, Reichweite 192 geschaetzt), ungefragte Duelle + DORDER_STOP,
  Dreier-Durcheinander, Block/Ausweichen unsichtbar. NEU: modduel.cpp (Brawl wie MF CRobot::RequestedBrawlBrain: Ziel = WZ-Angriffsziel,
  freier Gegner nimmt an und schlaegt zurueck, abwechselnd, MF-Treffsicherheit +0x3c, Takt +0x40, Parade sichtbar, Schild faengt ab).
  mfunit.py: echte MF-Werte aus objinfo.tbd (<Klasse>_UnitParams, 0x10c je Konzern: hp +0x0c, Schilde +0x2c/+0x30, Schaden +0x34/+0x38,
  Treffsicherheit +0x3c, Takt +0x40). mfreach.py: Schlagweite je Arm/Angriff = weiteste Streckung (das MF-Ereignis 0x200 liegt 0,1-0,2 s
  VOR dem Auftreffen) -> parts.json "rch", Waffenreichweite = max(2*Brust+2, 0,75*Reichweite + 0,5*Brust) x Massstab (~95-130 Welteinh.).
  modcombot: meleeHit (Teil-Schaden mit MF-Schilden, MF-Trefferpunkte je Teil), Angriffswahl nach Schlagweite, Parade-Overlay.
  OFFEN/FRAGE: in MF sind Grund-Arm (BasicHandArm) und die Faeuste Nahkampf (Reichweite 0) - bei uns ist der Grund-Arm ein MG.
- Oel 15:40: WZ setzt untaetige Fahrzeuge auf DORDER_GUARD (Halte-Art Bewachen) -> Autopilot (modoil, modcrates) hielt das fuer einen
  Spieler-Befehl, alle warteten fuer immer. Jetzt idleOrder (NONE/GUARD ohne Ziel/HOLD/STOP), Spieler-Befehl der letzten 5 s unterbricht.
  15:49: Klick Pickup/Tanker auf eigenes Oel-Gebaeude = DORDER_FORTIFY + modoil::CODE_OIL (abholen/abliefern).
- Zuege 15:48: Fahrzeuge x1,8 (trains.py VS, Engine HALF_LOCO 57 / HALF_WAGON 50 / COUPLER 9, modapc Sitze/Absitzen).
  Gleise 15:40: Damm (Schotter Oberkante 6,5, Schienen 10,9), Steine scharf zwischen den Schwellen, Erde durchscheinend (page-1372 RGBA,
  modrail_earth_*), Gleisende gerade (modrail_end), Mittelstueck nur an Kurven/Weichen, Hellholz A0RailTrackLight, Normal-/Glanzkarte
  page-1371-trains_nm/_sm (Schienen glaenzen stark). Pruefbilder scratchpad trtest/r/*.png.
- Baumenue-Reiter mit WZ-Forschungssymbolen (IMAGE_RES_*) + Ueberschrift der gewaehlten Gruppe.
- Engine master f76e944 + b1fe2e0, Viertel 3b5d099 + c421c42; Paket 225 im Bau.
- OFFEN (Rueckfrage): Betonfundament der Fabrik "blutet beim Drehen" (Ursache unklar), unsichtbare Teile im Einheiteneditor (Daten ok -
  Zeichnen pruefen), schwarzer Boden in der Ferne (Screenshot 20.11. 15:45 - unerkundet?).

## CM - 21.11. 16:20-17:00
- Schwarzer Boden in der Ferne GELOEST: Himmel (Skybox) wird NACH dem Gelaende mit Tiefentest gezeichnet und hatte eine feste
  Nahebene 330; die Kamera seit 20.11. 3..330 -> bei tiefer Kamera lag der Himmelswuerfel in der Tiefe vor jedem Boden > ~8 Felder.
  piematrix.cpp pie_SkyboxPerspectiveGet nutzt jetzt perspectiveZClose (master e7f25dd). Merke: Himmel-/Kamera-Nahebene immer gleich halten.
- Fabrik "Betonfundament blutet": GEMEINT war der weiche Betonrand, der ueber die Strasse lief (NICHT die Putzwand des Modells -
  fabwall.py war ein Missverstaendnis, zurueckgenommen und geloescht, Modelle = Original). Ursache: Strassenkacheln mit Erdrand
  (Arizona 37/47) haben Typ "gebackene Erde". modconcrete roadTile(): TER_ROAD oder Arizona 37/47/57/59 -> kein Betonrand (master 700d232).
- Unsichtbare Antriebe im Designer: baubar sind nur die -Scav-Laufwerke, Ruempfe hatten dafuer keine propulsionExtraModels.
  scavpropimd.py (vor propmodel.py) kopiert den Eintrag des Grund-Laufwerks (52 Ruempfe, 596 Eintraege).
- Hull Titan entfernt: wzmech.py in bu2.sh abgeschaltet, notitan.py (vor clean.py) raeumt Reste auf (auch HullTitanClaws_ARTY).
- Paket 225 = mfreach + Gleisfarbe + Rig/Pitbull gross + ohne Hull Titan + Fahrwerk-Fix.
- 21.11. 17:59-18:30 (master 1a2c575, viertel f39eb33): F = Baumenue (kf_ChooseBuildAlt, GAMEPLAY; Feuer frei ohne Taste,
  MOD_DEFAULTS_REV 4), Startfraktion immer Scavengers, Mod-UI-Flaechen: pie_BoxFill_alpha zeichnet NUR im Schatten-Stencil ->
  pie_UniTransBoxFill (modui/modpanel/moddesigner/hci/modoilui/modrosette/modbigmap; modlayer-Schleier absichtlich unveraendert),
  Schlachtplan in Gruppen mit Symbolen (modpaint kGroups/drawIcon), Ebenen-Knoepfe oben rechts mit MF-Symbolen (mflayericons.py,
  modui L_*; modoilui weicht per modlayer::reservedRight aus), Minikarten-Metallrahmen (radar.cpp modDrawRadarFrame),
  Bagger: Auto-Lenkung ueberging Pivot (move.cpp), Drehen >=120 Grad/s, bagger.py Leistung > Gewicht (Tempo 62 -> ~121).
- 21.11. 18:31-19:00 (master e6625a1 + lokal 1b98e1e, viertel 7e7dc3d): Befehle umbenannt (Attack Vector, Assault Line,
  Defensive Line, Barrage, Air Cover, Combot Hunt, Trench Network, Firebase, Railway, Mine Sweep, Salvage Op; selectMode
  "Salvage Op" in modrosette), Oel & Strom als Bildkacheln (oilicons.py -> images/modoil.img, modoilui tilesFor), Werteleiste
  Tooltips je Zeile, Bagger-Drehtempo/Tempo zurueck (bagger.py geloescht), move.cpp: MOVEPAUSE ohne Uhr -> weiter,
  modTryDetour (seitlicher Zwischenpunkt nach 2,5 s Block). Installiert 18:45: master 9abb04b, viertel 23ba866, Paket 227.
- 21.11. 19:25-19:50 (master 46a45b5 + 2797e6c): Platzier-Reichweiten (Mast/Umspannwerk) ueber das Ring-System (range_rings:
  Versorgung blau = s_sensor, Verbindung hellblau = s_minRange mit s_placementLink; scene_effect_surfaces rangeRings immer an).
  Eckmauern (CORNER WALL mit Kreuzmodell eines Mauersatzes, z. B. A0BabaCornerWall der Kampagne) zeigen nach Nachbarn gerade/L/T/X
  (display3d modCornerWallShape, Nachbarschritt DIST_TILE/TILE_UNITS fuer viertel); allein stehend bleibt das Kreuz.
  Prellbock am Gleisende (trains.py _buffer_stop, BUF_FACE 40, Damm bis 56, Erde laeuft auf 8 aus; neue Slots bufbeam/sh2/bufplate);
  modrail.cpp: deadEndLink/frontLen, Zugspitze haelt vor den Puffern (endStop), initLine rueckt auf Gleisende-Feldern ab,
  END-Stueck-Neigung mit 64 statt 40. Paket 228 = 227 + Prellbock (out_u gepatcht, trains.py in Kopie gelaufen).
  Installiert 19:55: master e6625a1, viertel 7e7dc3d (Paket weiter 227; 228 erst zusammen mit 2797e6c).
- 21.11. 20:22-21:27: Ausrichten (modfacing.cpp: Ziehen auf gewaehlter Einheit, Taste L "Face Toward Cursor", MOD_DEFAULTS_REV 5),
  WASD in der Verfolgerkamera (modfacing::drive aus handleCameraScrolling), Oel-Energie stetig (modoil s_bank, 1/90 je Sekunde,
  Spielstand Tag 12) - master 0977ead / viertel 66d25f2 (baut). Wirtschaft geprueft: 1 Oelturm = 1 Fass/3 min = ~33/min wie Vanilla je Turm.
  spritescav.py (eigener Sprite-Scav) vom Nutzer abgelehnt ("nur fett, nicht muskuloes") - NICHT im bu2.sh, out_u zurueck
  (archiv/scav3d_vor_spritescav). Neuer Weg: Rodin (hyper3d.ai, Nutzer im Browser-Fenster angemeldet, Creator-Abo, 32 Credits):
  Text-to-Image (Default, frei) -> Image-to-3D -> zerlegen/animieren.
  Installiert 21:27: master 243ffab, viertel d20d700, Paket 228 (Prellbock); 21:59: master 0977ead, viertel 66d25f2 (Ausrichten, WASD, Geld stetig).
- 21.11. 22:38-23:30: Rodin-Scavenger. Modell auf hyper3d.ai erzeugt (Text-to-Image -> Image-to-3D, Gen-2.5, Geometrie + Material
  bestaetigt, Paket .fbx Base+LOD, Shaded+PBR 2K; Nutzer hat den Download geklickt). Rohdaten NUR lokal in w/rodin_in/ (lod.fbx mit 5 LOD,
  shaded.png, texture_*.png). Neu: fbxread.py (binaerer FBX-Leser ohne Fremdbibliotheken), rodinscav.py (LOD4 62 500 Dreiecke ->
  Glieder per stetiger Felder + Dreiecksteilung an der Naht, QEM auf 3000 Dreiecke mit Schnittringen entlang der Naht, Deckel/Kegel an
  den Gelenken, eigene UV-Inseln + Farbe aus LOD1/shaded.png gebacken (Seite page-1382-rodinscav.png), Gewehr + Muendungsfeuer,
  IK-Posen Stand/Laufen/Schiessen/Zielen(Kopfhoehe)/Knien, Ausgabe x29/25,6 = Haarspitze 29). Zwischenspeicher w/cache_rodinscav.
  bu2.sh: NACH infscale.py. Paket 229 = 228 + Rodin-Scav (out_u gepatcht, impostors neu), installiert 23:30 in beide autoload.
- 21.11. 23:40-23:52 ("ueber Kopf zielen" + "auf Schulter abfeuern (RPG)"): rodinscav.py -aim jetzt wie das alte Modell UEBER KOPF
  (Arme hoch, Gewehr ueber Augenhoehe vor der Stirn, Rumpf 36 Grad gedreht, linke Hand am Magazin; Waffe in Weltlage "gripw").
  RPG-Fassung: Panzerfaust (RPG-7-Art: Rohr, Holz, olivgruener Gefechtskopf, Trichter) auf der rechten Schulter (mount() setzt das
  Rohr auf den Trapez), Stand/Lauf einhaendig (linker Arm frei/pendelnd), Schuss mit Muendungsfeuer + Rueckstrahl (1 Schuss je 1,44 s),
  Knien, Ueber-Kopf. Dateien exbloke3drpg/runanim3drpg/fireknee3drpg(-aim/-kneel); body.json B1BaBaScavRPG01 -> exbloke3drpg.pie
  (Sunpunk RPG bleibt exbloke3dyb). Paket 230, installiert 23:52.
  NAECHSTES (Nutzer): dasselbe Geruest fuer NP-Soldaten (militaerisch), Projekt (Sci-Fi-Helm + Kampfweste, Projekt-Gruen),
  Kollektiv (augmentiert, halb Mensch halb Maschine, unheimlich), Nexus (SWAT, schwarze taktische Ausruestung) - nur Optik tauschen.
- 21.11. 23:56 - 22.11. 00:55 (Korrektur + Fraktionen): Animationen NICHT ersetzen, sondern ALLE nebeneinander: -shoulder (Gewehr in
  Kopfhoehe) zurueck, -kneel, Huefte; -aim = ueber Kopf NUR hinter Deckung. Engine (component.cpp modAimVariant, master 5072aa5 /
  viertel 4b3539c): gibt es <Name>-shoulder.pie, wechseln im Freien Huefte/Schulter/kniend alle 4 s je Einheit versetzt; alte Modelle wie
  bisher. RPG = wieder der Bunker Buster (Rohr Ebene 10 aus exbloke3dyb.pie + Texturausschnitt auf unsere Seite, x1,08 an den breiteren
  Kerl angepasst), RPG-Animationen: Stehend Schulter, halb geduckt (-shoulder), kniend, ueber Kopf (-aim).
  Fraktionen per Rodin (Turbo Gen Text->Bild frei, Gen-2.5 Bild->3D je 0,5 + Geometrie 0,5 + Material 0,5; Text-to-Image-Seite
  /workspace/video ist nur noch Business; Prompt-Sperre bei "SWAT/Balaklava" -> "security trooper"): NP aaadb8d9, Projekt a533bc6f
  (eigener Sci-Fi-Helm - Starship-Troopers-Helm NICHT nachgebaut, geschuetztes Design), Kollektiv 84ee5b29, Nexus bc6c6b6c (Nutzer
  hat die Downloads erlaubt). rodinscav.py --char np|project|coll|nexus (CHARS: Ordner rodin_*, LOD 3/0, Gelenke gemessen, Seiten
  page-1383..1386). NP ersetzt exbloke3dpa/-pab (alternativeModels entfernt); neu: B1ProjectTrooper01/B01, B1CollectiveWarrior01/B01,
  B1NexusTrooper01/B01 + Vorlagen *(RPG/HMG), in modsetup.js freigeschaltet wie die NP-Soldaten. Paket 232.
  Installiert 22.11. 01:08: master 5072aa5, viertel 4b3539c, Paket 232.
- 22.11. 01:11-01:55 (Wunsch: Bohrer ab Start, Tunnel wie Nydus, Angriffsplaner):
  * Bohrer: drilltruck.py - Vorlage DrillTruckScav (Radlader-Rumpf Body18TRK-Scav auf tracked01-Scav, beides ab Start da),
    modsetup.js makeComponentAvailable("DrillRig") statt enableComponent -> ab Spielbeginn ausbildbar (Cobra-HT-Fassung mit Forschung).
  * Tunnel (Engine modtunnel.cpp/h, Daten tunnel.py): Bauauftrag "Tunnel Mouth" (A0TunnelMouth, 300 TP, SOFT, 150 Strom, Modell
    modtunnel.pie + page-1390) nur fuer Bohrer (modbuild::mayBuild). Abfangen in orderDroidBase: Eingang entsteht sofort am Standort,
    Bohrer taucht ab (Untergrund-Ebene), bohrt geradeaus (0,6 s/Feld, Gang im Untergrund sichtbar, Staub nur fuer eigene/Verbuendete),
    Ausgang am Ziel. Einheiten mit Bewegungsbefehl auf einen Mund (Rechtsklick auf eigenen Mund) fahren durch (0,23 s/Feld, Befehle
    unterwegs = nach Austritt). Mund zerstoert -> Einsturz: Insassen tot, anderer Mund faellt. Spielstand: modstate.json "tunnels".
    Schlachtplan-Knopf "Dig Tunnel": Linie Eingang -> Ausgang (gewaehlter oder naechster Bohrer).
  * Angriffsplaner (modpaint.cpp, namespace plan; Gruppe "Attack plan"): Staging Zone, Ferry Beacon (per Knopf; Leuchtfeuer-Bauwerk
    nicht mehr im Baumenue, transport.py), Bridgehead, Assault Line + Attack Vector (OHNE Auswahl = Planbaustein, MIT Auswahl = Sofort-
    befehl wie bisher), Dig Tunnel, Attack!, Clear Plan (2x klicken). Schilder: Prioritaet 1-5 (Klick), Sollstaerke 4/8/12/16/24/32/Hold
    (Klick), Rechtsklick entfernt (Leuchtfeuer-Ring: nur Leuchtfeuer). Neue Einheiten + untaetige in Staging-Zonen -> Plan; Gruppen ab 5
    fahren los (Tunnel > Transporter (SupCom-Pfeil) > selbst); Ziel voll -> Angriff entlang der Vektoren (Gewicht 6-Prio), naechste
    Welle sammelt sich. Spielerbefehl an eine Einheit nimmt sie aus dem Plan. Spielstand: modstate.json "planner".
    Pfeile: Vektoren mit nahen Anfaengen (<5 Felder, <40 Grad) laufen als dicker Stamm und spalten sich in 2-3 Spitzen.
  master d583867 + 724a216, viertel edf8be4 + 7e433d6, Paket 233 (Daten: DrillTruckScav, A0TunnelMouth, Leuchtfeuer raus).
  OFFEN: im Spiel pruefen (Planer-Ablauf, Transporter-Schleife, Tunnel-Einsturz, Spielstand); KI benutzt Planer/Tunnel nicht.

- 22.11. 03:17 installiert: Haupt 724a216, Viertel 7e433d6, Paket 233 (Angriffsplaner, Tunnel, Bohrer ab Start). Offen: Praxistest Planer/Tunnel, KI nutzt Planer/Tunnel noch nicht.

- 22.11. 16:30: gepusht master 07ee8e1 / viertel d325fd2 (modglow-Baender, Pfeile, Querstriche, cleanLoop, Feldverteilung, Karte Map-Options/Split/Full/Pos1/Ende, alle Oelquellen, Knopf-Kontrast, Doppelklick-Fix, Bagger flink, Sammelpunkte fest, Huelsen, Schlachtplan mit Sternen-Reitern, Map/Symbols-Bilder). Paket 234: w2prop.py (WZ2120-Laufwerke), scavspeed.py (Scav-Ketten wie Vanilla), scavmodel.py (Rodin-Scav fuer B1BaBaPerson01), Bagger-Kollisionsradius 26, Huelse klein+Glanz. ACHTUNG: body.json 253 Eintraege (Engine-Grenze 256, validate.py warnt).
- 22.11. 16:35: w2prop.py auf Wunsch zurueckgenommen ("falscher Alarm ... Python II") - WZ2120-Laufwerke wieder wie in Paket 233, aus bu2.sh entfernt. Krater: Fleck aus Arizona-Kachel tile-55, doppelt so gross (HALF 68), weicher Rand.
- 22.11. 16:40: ABSTURZ 16:28 (zweiter Spielstart, bind_textures, images/modoil.img als Funktions-Statik) behoben: master 4493997 / viertel 9c93bbc (enthaelt alles von 07ee8e1). Pruefen: andere Funktions-Statiken mit Texturen.
- 22.11. 16:45: Huelsen-Kliing (clink_snd.py + effects.cpp), master 2cc310c / viertel 33964d9; Paket 234 neu gepackt.
- 22.11. 17:31: Bohrer-Klick auf Klippen (order.cpp chooseOrderLoc + display.cpp Zeiger) master f55a988 / viertel 7b2044c gepusht, Build laeuft (waitwin b5yqa1o8a). Paket 235 INSTALLIERT (rodinscav.py: Laufanimation der alten Infanterie runanim3d.pie auf Rodin-Figuren uebertragen, Schuss-Animationen unveraendert). Aenderungsliste vs Vanilla als Artefakt "Mod-Aenderungsliste" (scratchpad/aenderungen/gen.py). Scav-Staerke: Befund = KI-Tabelle Normal 100/120/50 (Fabrik-Tempo 50 %), MP-Forschung in der Kampagne, Tempo/Reichweite x0,5, Tuerme LP x0,7 - Nutzer entscheidet, was zurueck auf Original soll. OFFEN: welches MF-Modell ist der Drill Truck (Kontaktbogen mfveh_tex.png geschickt).
- 22.11. 18:01: Paket 236 INSTALLIERT: kanon.py (Kampagnenwerte statt Mehrspieler-Erbe, auch Forschung; Verteidigungsbauten Vanilla), nocnc3.py (Sniper/Zone Trooper/Commando restlos raus, cnc3inf.py aus bu2.sh), trains.py heller (Stahl/Drehgestell, helles Dach Feuerwehr-Lok), mfdrill.py (MF-Drill-Truck: Schale 47 + Trommel 49 drehend, Rumpf B2MFDrill, B3MFV14-19 raus). Engine: master e75f943 / viertel 6693cd8 (KI Normal 100/100/100 + Bohrer-Klick auf Klippen) - Build laeuft (waitwin bd8v33tla), installieren wenn fertig + Spiel zu.
  NOCH ABWEICHEND von der Kampagne (Nutzer entscheidet): Reichweite/Tempo/Sensor x0,5, Geschossflug x5/x0,5, Splash x0,5, Basisgebaeude LP x0,7 Kosten x0,5 Bauzeit x0,3, Gelaendeobjekte LP x10, BabaHeavyMG/BabaBusCannon/LasSat Einzelwerte, Scav-Turm-Drehung x2.
- 22.11. 18:22: Paket 237 INSTALLIERT: scavspeed.py jetzt fuer ALLE -Scav-Antriebe (+ Naval 150), kanon.py erweitert (Basisgebaeude LP/Bauzeit/Kosten Vanilla, BabaHeavyMG Vanilla bei halber Reichweite, Schwenkbereich rotate Vanilla, LasSat Vanilla, Flammen-Geschosstempo Vanilla, MG3-Tower Klang mgheavy.ogg ohne Hall/Alternativen). Bus-Kanone bleibt (Wunsch). Engine-Build e75f943/6693cd8 laeuft noch (waitwin bnjaywo9y).
- 22.11. 19:10: Paket 238 INSTALLIERT (bridges.py, bigoilstore.py, rodinscav --lp fuer 5 Figuren). Karte 4c-Wuestenland.wz (wuestenland.py) in beide maps-Ordner. Engine gepusht: 018e740 (Bruecken/Zugzusammenstoss/HQ-Notstrom), 0e1a406 (Windows-Buildfix far/vector.h - seit 07ee8e1 brachen alle Windows-Builds!), 064165b (KI-Planer+Tunnel, Low-Poly-LOD, Mipmap-Kasten), 9a9eab9 (grosses Oellager); viertel 3fea2c0 (ohne Oellager-Aenderung). waitwin bhrawgr8f. MERKE: jeder Push auf master bricht den laufenden master-Build ab (Concurrency) - Engine-Aenderungen buendeln!
  OFFEN: Tutorial, Ladezeit (PNG-Dekodieren parallel; KTX2 braucht Basis Universal = Download -> Nutzer fragen), Hall-MG-Entscheidung des Nutzers.
- 22.11. 19:25: Engine 30ba495 (master) / 0b39f6d (viertel) GEPUSHT, Windows-Builds laufen (waitwin bbn911hmk): enthaelt Bruecken, Zugzusammenstoesse, HQ-Notstrom, grosses Oellager 48 Faesser, KI-Planer+Tunnel, Low-Poly-LOD, Mip 2x2-Kasten, NEU Tutorial (modtutorial.cpp: Fenster mit 11 Schritten in der Herausforderung auf Wuestenland) und paralleles PNG-Entpacken beim Vorladen (gfx_api modPngPrefetch, begrenzter Vorlauf). Alte Laeufe 28b4e78/3fea2c0/9a9eab9 abgebrochen bzw. ersetzt.
  Paket 239 baut (buk56jlaa): + tutorial.py (challenges/tutorial_modernized.json, Karte Sk-Wuestenland-T1, 3x Super Easy).
  OFFEN: KTX2 (CI-Exe hat den Basis-Transcoder schon; zum Erzeugen braucht es den Encoder = Download basis_universal f9ebbd8 -> Nutzer gefragt), Hall-MG-Entscheidung, Schwebe-/VTOL-Modelle WZ2120, Zuege fuer die KI.
- 22.11. 20:27 INSTALLIERT Engine 30ba495 / Viertel 0b39f6d; 20:35 Paket 241 (Kran/Reparaturgeruest/MF-Flieger zurueck - scavmodel.py war am 22.11. 16:22 ueberschrieben worden, neu aufgebaut und gegen Paket 227 byte-gleich geprueft; scavbody.py nur noch als scavbody.pyc (Bytecode, Quelle verloren, Sicherung backup/rescue); Kampagnen-Scav-Skript heisst jetzt scavcampaign.py; Oellager-Freischaltung nach modsetup.py; Low-Poly Standard (lowpolydefault.py, HP in hp_reserve/); Hall-MG weg; WZ2120-Luftkissen/VTOL (w2hovervtol.py)).
- 22.11. 20:45 gepusht master 3023f6e / viertel 38de5be (waitwin bygqqhunv): KI-Zuege (modai railTick), KI-Insassen bleiben drin (modapc), Fraktions-Infanterie (modfactech), asParts/asBits 16 Bit (Rumpfgrenze 500, validate.py), Bruecken mit Vanilla-Modellen (mibridge/mibridg1) + Wrack A0BridgeWreck (mibrdfuk).
  Paket (naechster Bau): bridges.py ohne Eigenbau, bigoilstore.py = Vanilla BarbWarehouse2 (2x1) + A0BaBaWarehouse1/3 baubar zum Ansehen, bbshoulder.py Vanilla-Rohr (nicht mehr weiss), Nexus-Tint 0.30, infmaps.py (Normalen-/Glanzkarten Rodin HP+LP), ktx2pack.py (KTX2 UASTC-1, cache_ktx2/; basisu in /tmp/claude-0/dl_basis/bu/bin - Nutzer hat Download+Bau erlaubt).
  OFFEN: welches "Wohnhaus" (Nutzer nennt Nummer aus der Vanilla-Uebersicht), Zweck der Lagerhallen 1/3, aeltere Eigenbau-Scav-Varianten (3000-6000 Dreiecke) ohne Low-Poly.
- 22.11. 21:40 Engine LOKAL committet (nicht gepusht, wartet auf Ende von 3023f6e/38de5be): 9c0f17b (Ruinen v1, Siedlungen modsettle, Strassen v1) + cbb3c54:
  Ruinen (modruin: ModRuin_<B>x<T> in der Grundflaeche, 4 min schwarzer Rauch fxsmokeblk, nach 15 min weg, Bauer-Rechtsklick = altes Bauwerk ohne Module, auf Ruinen darf gebaut werden),
  Strassen abreissbar (modroad: Bauwerk bleibt unsichtbar stehen; weg -> Bodenkachel zurueck; Krater zerstoeren es),
  Schlachtplan "Restore" (Gruppe Build, modbuild::startRestore: Bauer schuetten alle Krater/Loecher im Kreis zu, Brandflecken neu beleuchtet; Tunnel/Durchbrueche/Graben bleiben),
  Druckwelle (modshockwave: Kuppel-Halbkugel + Bodenring + 3 Staubringe; Oel ab 5 Faessern, Munition ab 3 Kisten; fertiges Munitionsdepot explodiert jetzt mit Vorrat).
  Paket 243 (bl5zat24m): vanillabuild.py (Abrissfahrzeug ab Start, ModRuin-Merkmale, kein A0BuildingRuin), roads.py, shockwave.py (page-1398-shockwave).
- 22.11. 21:55 "Wohnhaus" = 210 Wrecked Building 17 + 187 Old Factory (Nutzer schrieb 287) -> A0WreckedBuilding17 / A0OldFactory (2x2, ohne Zweck) in vanillabuild.py. Lagerhallen 1/3 vorerst ohne Zweck - Vorschlaege im angehefteten Dokument "Offene Entscheidungen – Warzone-Mod" (https://claude.ai/artifact/MNGAycryWv2Lk9ZFnfeEXw). Paket 244 baut (buwwi3zal).
- 22.11. 22:30 INSTALLIERT Engine 3023f6e / Viertel 38de5be (22:08) + Paket 244 (22:30). Gepusht master cbb3c54 / viertel 99a94cb (Merge-Konflikt modterrain addCrater geloest: modroad::onCrater je Feinfeld), waitwin b7hcf7snf. Speicher war voll -> alte Pakete 225-243 geloescht (241 bleibt als Rueckfall in /home/claude/w).
- 22.11. 23:10 Glow (Wunsch 22:54): Engine 8375a49 LOKAL (pie_SetGlowLevelHook + modglowlevel: Ebene mit eigenem TYPE 202 + Seite *glowlvl* = additiv; eye = Flackern + modeyerays.pie, pulse = alle 6-13 s ~2 s). Pack: glowlevels.py (vor ktx2pack): Kollektiv-Auge (UV 180/199.5 auf 512er Seite, alle 12 col-Modelle), indlab (blaugruene Turmscheiben), lasoptlab (rote Scheiben oben, Normalen-y>0.35). Vorschau glow_vorschau.png geschickt. Fahrzeugliste vanilla_fahrzeuge_*.png geschickt; OFFEN Nutzer: Van = Vanilla-Camper Nr. 22 oder Wrack Nr. 4 richten? Bewaffnung blauer PKW Nr. 3? Pickup Nr. 1 = Jeep-Groesse (48 vs 49).
- 22.11. 23:30 Nachbesserung (Wunsch 23:16): blaues Labor sanft/geschlossen (scipy closing+fill, ein Blau), Licht der Laborscheiben (Engine f01c728: LIGHT in Scheibenfarbe, Seiten page-1408-glowlvl-pulse-blue / 1409-...-red), Kollektiv-Strahlen = eyeglow.py-Form rot x0,38 (page-1410-eyerays). NEU scavwheels.py: Laufwerk wheeledB-Scav 'Scavenger Wheels' (msw_<rumpf>.pie, 46 Ruempfe, 3-5 Achsen, TEL 8), ab Start baubar. Paket 246 baut (b1lpcd0bo).
- 22.11. 23:35 INSTALLIERT Engine cbb3c54 / Viertel 99a94cb (Ruinen, Strassen, Restore, Druckwelle). Gepusht master f01c728 / viertel a6bd920 (Glow), waitwin bqducovex.
- 22.11. 23:40 Paket 246 gebaut + geprueft (Glow v2, Scavenger Wheels 48 Ruempfe). NICHT vor Engine f01c728 installieren (ohne Hook wuerden die Leucht-Ebenen deckend/schwarz gezeichnet) - zusammen mit waitwin bqducovex einspielen.
- 23.11. 00:30 (Wunsch 22.11. 23:41): scavwheels.py v2 (Achsen/Lage/Radgroesse aus dem Vanilla-Rad: Naben-Texel page-16 (408,570)/(414,665) auf Seitenflaechen zurueckgerechnet; leicht 2, mittel 3, schwer 3, super 4), scavtracks.py NEU (trackedNX-Scav: Ketten aus nextrack.pie am Platz der Vanilla-Kette), scavcars.py NEU (B2ScavPickup/Chevy/BlueCar/Suzuki/Van, Waffen BabaPickupMG (Nest-MG-Werte) / BabaCarMG (Trike-MG-Werte), Schuetze scavcar_gunner.pie = bbaaturret ohne Plattform; Chevy/Suzuki/Van aufgerichtet, Suzuki-Knick ausgeglichen, Van auf Camper-Mass 33x35x91), scavapcnx.py NEU (ScavAPCNexus: Nexus-Auto mit page-2-crane-Textur, Box +10 mit micrane-Gegengewicht (page-7 arizona), +1 Hinterachse, page-1411), craterrim.py NEU + Engine 3eb... (display3d: Wreck0-5 + Erdwall + 2 Erdhaufen je Krater). Erinnerung im Dokument: drehende Raeder in Scav-Fahrzeugen spaeter. Paket 247 baut (ba65k9xuk). Van-Bewaffnung = Car-MG (Nutzer nichts gesagt).
- 23.11. 00:02 gepusht master f3727ae / viertel f45c6df (Glow + Krater-Truemmer zusammen; alter Glow-Build f01c728 dadurch abgebrochen), waitwin bf00if9g8. Einspielen: Engine f3727ae + Paket 247 zusammen.
- 23.11. 00:15 Paket 247 gebaut + geprueft (Autos, APC, Wheels v2, Tracks, Kraterwall, Glow v2). Einspielen mit Engine f3727ae.

## 23.11. ~00:40 (Wunsch 00:16)
- scavcars.py: Schuetze = Rodin-LP-Scav (fireknee3d-aim Bild 8 eingebacken, ohne Gewehr/Muendungsfeuer), MG tiefer (Kopf schaut drueber);
  alle Kartenautos per snap() exakt gerade (Boden waagerecht + senkrechte Flaechen auf Achsen); Suzuki per straight_jeep() aus den
  Seiten-Texturkoordinaten neu aufgebaut (Heck senkrecht, Dach gerade, Seiten-UV planar); Chevy: Liegeseite bekommt Seitentextur der
  heilen Seite (mirror_side_uv); Van: 2 Fenster-MGs (rechts vorn / links hinten, Laeufe im Modell, Waffe BabaVanMG ohne Modell, 2 Slots)
  statt Dach-MG. Dach-Schuetze Fuesse H-11, Pickup-Schuetze 4 unter der Bordwand.
- nexusdeck.py: Platte laengs zentriert, Laufwerke aus Body14SUP (Dragon-Format passt zu L69 B25).
- Engine display3d.cpp: weisser Passagier-Balken (APC modapc + Transporter) - noch nicht committet (warten auf Build f3727ae).
- Paket 248 im Bau.
- 23.11. 01:25 INSTALLIERT Engine f3727ae / Viertel f45c6df + Paket 248 (beide autoload). Passagier-Balken (display3d.cpp) noch nicht committet. Hesco (hesco.py) in bu2.sh fuer Paket 249.
- 23.11. ~02:00 Rumpf-Baukasten (Wunsch 01:35): Engine e7551c6 / viertel c34b205 gepusht (modcompbody, modhullforge, imdload
  modelRegisterFromText, Laufwerk walkerModel + Hueftversatz in component.cpp/droid.cpp). Paket 249: hesco.py + compbodies.py
  (Vorlagen Mechbauprojekt 1/2, Laufwerk MechWalker). Beides zusammen installieren. Passagier-Balken ist im selben Build.

## 23.11. ~03:00 (Wunsch 02:16) - Runde 2 lokal committet (5de1ec5, NOCH NICHT gepusht: erst Runde 1 e7551c6 fertig bauen/installieren)
- Engine: MAX_WEAPONS 30; ModSlots (modslots.h/.cpp/_json.h) in DROID_TEMPLATE/DROID: Anschluss je Waffe + bis 8 Systemtuerme
  (Sensor/Schild/ECM) neben Waffen; bester Sensor/ECM in asParts; calcSum zaehlt Extras; Schild aus Extra-Sensor (modshield);
  Zeichnen (component.cpp modDrawSysTurrets) + Muendung (droid.cpp) an conn; Speichern in Vorlagen (modSlots-Schluessel),
  game.cpp, gamestate_serialize, Wracks (modsave/modrecover). Design-Bildschirm: Turm-Plaetze-Leiste IDDES_SLOTBAR 5960..5995
  unter dem Design-Fenster (nur wenn modslots::usable: >=2 Plaetze/Anschluesse, kein VTOL/Cyborg, kein Netzwerk).
  Rumpf-Baukasten: Flip X/Y/Z, MAX_SLOTS 30 mit blaetterbarer Platzliste.
- Paket 250: collgunner.py (Kollektiv-LP-Krieger als Waffenaufsatz CollectiveLaserGunner, rote Bolzen modredlaser.pie,
  gunner3dcol.pie bekommt Auge per glowlevels) + scavcars.py liest jetzt wirklich fireknee3d-aim_lp.pie (vorher HP eingebacken!).
- 23.11. 03:45 INSTALLIERT Engine e7551c6 / Viertel c34b205 + Paket 251 (PIE-4-Fix: Pakete 247-250 liessen keine Partie starten - Leucht-Ebenen in PIE 3). Gepusht master d34ab6a / viertel 3c4819d (30 Plaetze, Waffen+Systeme, 180-Grad-Bogen, Lader liest Ebenen-Einstellungen auch in PIE 2/3), waitwin ba87kgk2m.

## 23.11. ~04:00 (Wunsch 03:05) - Runde 3 lokal committet 3852c00 (NICHT gepusht, erst Runde-2-Build d34ab6a/3c4819d abwarten)
- Bogen 180 Grad fuer Waffen auf Verbundrumpfen: in Runde 2 (d34ab6a) enthalten (Mount.yaw, modcompbody::weaponArc, action.cpp).
- AMS: modpointdef erweitert ("ams"/"amsReload"/"amsChance"/"amsTracer" in weapons.json, Leuchtspur GRAVITON_TYPE_TRACER).
  Paket: ams.py (ams_cyl/ams_lascyl/ams_gun/ams_laser, page-1413-amsgrey, page-1414-modglow, modaatracer/modamstracer(_las)/modspark,
  Tracer-Regel fuer alle AirOnly-Nicht-Raketen + AMS). In bu2.sh nach arty.py.
- Funken + Metallklang: modarmorhit.cpp (Hook in projectile.cpp), GRAVITON_TYPE_SPARK; armorhit_snd.py (synthetisch, VOR mfwrf.py).
- Rumpf-Wurf: modwreck LAUNCH (noteKill in droidDamage, launchHull, charred hull = Rumpf-Modell, Mitte als Drehpunkt in display3d).
- Paket 252 im Bau (ams.py + armorhit_snd.py).
- 23.11. 03:57: Nutzer spielt seit 03:42 (Engine Runde 1 + Paket 251) - Partie startet wieder (PIE-4-Fix wirkt). Paket 252 fertig (AMS, Funken, Klang, Tracer), NICHT installiert solange das Spiel laeuft.
  loadfix.py (neu, NACH kanon.py): Forschungs-Kategorie "Power" verzweigt seit kanon.py (Kampagnen-Voraussetzungen 01->02) -> Kategorie verwerfen wie das Spiel; 60 MF-Arme mit gleichen Reichweiten -> longHit = shortHit (Spiel nutzt dann ohnehin nur shortHit). Paket 253 = 252 + loadfix.
- 23.11. 04:23 Wuensche (11 Punkte): 
  * Runde 3 (4d22374/8414a3d, baut seit 04:36): + Antennen an Fahrzeugen in Kommandeurs-Gruppen (modcmdantenna.cpp, Paket cmdantenna.py: Dach-Antenne blhq, rote Lampe glowlvl-blink), Kommando-Auge pulsiert (glowlvl-eyecmd in trlcmd1, glowlevels.py Teil 3), Kollektiv-Augenstrahlen nur von vorn + halb so lang.
  * Paket 254: AMS-Zylinder 90 Grad gedreht (dunkles Rechteck bei den Laeufen), Antenne, Kommando-Auge. Paket 255: Krater-Erdwall folgt der Trichterflanke (craterrim.py).
  * Runde 4 (145ff44, lokal): Rumpf-Baukasten neu (WZ-Rahmen/Knoepfe/Schrift, Gruppen MOVE/ROTATE/PART/SUPER HULL/VIEW, Maus: links drehen, rechts/Mitte verschieben, Rad Zoom, Klick waehlt, Rechtsklick loescht Platz; PARTS-Liste Rechtsklick loescht Teil; gelbe WZ-Platzhalter znullturret/znullgun; natuerliche Plaetze je Rumpf haengen am Teil), "Hull Forge"-Knopf im Flotten-Menue und im Hauptmenue-Designer (modfleetdesigner::request(true)); Wegfindung Stellungen (Wegpunkte in/an Stellungen nicht mehr seitlich versetzt, kein Vorgreifen ueber Stellungen); Krater: Fleck/Wall nur Vierteldrehungen, Feinraster senkt Mittel-Eckpunkt (Trichter in Kratergroesse).
- 23.11. 07:27 INSTALLIERT Engine 145ff44 / Viertel 96f0225 + Paket 255 (beide autoload).
- 24.11. 02:30 Paket 260 = 259 + Scav-Luftkissen-Antriebe wieder waehlbar (scavnohover.py)
- 24.11. 15:50 Paket 261 = 260 + Rodin-Schuetze an der Scav-MG-Halterung (rodingunner.py) + Pipelines befahrbar (pipeline.py passable)

## Paket 262 / Engine 90ac4b7 (24.11. 15:33)
- trapfix.py: Sensorturm wird nicht mehr durch den gehaerteten ueberfluessig (redStructures raus), Scav-Kanonenturm A0CannonTower ab Start (Ecktuerme der Feuerbasis)
- pitbunker.py (neu, nach bunkermine.py): gewoehnlichen Betonbunker in Sechseck-Stellung bzw. Scav-Bunker in quadratische Stellung hineinbauen (stats/structcombine.json, Engine modupgrade::combine*), Ergebnis A0BaBaBunkerPitHex/A0BaBaBunkerPitSquare nicht im Baumenue
- trench.py: flache Graeben eingegraben (Sohle -12, Brustwehr 16,5), Aushub-Wall fuer alle Graeben, BERM_R 40 / BERM_EXT 80 (Rinnen-Absenkung nur im eigenen Feld); earthtrench.py: flacher Erdgraben Sohle -9,5
- Engine: modterrain TrenchSink (Rinne/Becken statt Kasten), modoil::sinkKindOf (Tiefen je Graben-Art), modbuild::trenchVariant (1-3 ueberdachte Felder je 8er-Abschnitt beim Linienbau), artyBasePlan neu, Hull Forge Form-Fenster (Part::stretch, JSON "stretch")
- Karte maps_out/2c-LeereWueste.wz (leerewueste.py) installiert in Benutzerdaten/maps und Benutzerdaten-Viertel/maps
- factorycenter.py (neu, nach glanzbau.py): Scav-Fabrikmodell blbrbfac (Fabrik inkl. Module, Cyborg-Fabrik, Scav-Fabrik) um 14,6 nach -x auf die Feldmitte (Groesse unveraendert; Nutzer schaut danach, ob es noch minimal zu gross ist - z 130 statt 128)
- Engine 8ec42a1: gewaehlter Baukran zeigt den Bau-Bonus-Umkreis (9 Felder) als blauen Ring

## ZURUECKGESTELLT (Wunsch 24.11. 17:12 "stell die Frisur hinten an"): Rodin-Scav-Frisur + Augen
- (17:46 "BITTE die originalen Scav-Infanterie-SPRITES verwenden. GANZ wichtig. Vergiss die originalen WZ-3D-Modelle.") EINZIGE Vorlage:
  die 2D-Sprites tex/page-7-scavspr.png - weder exbloke.pie (Vanilla-3D) noch die alten Mod-3D-Scavs.
- Wunsch 17:01: Frisur sieht aus wie Super-Saiyajin (Flammen rot/orange/gelb, im Rodin-Emissive), nicht Punk; Augen leuchten. Neu nach den
  WZ-SPRITES (tex/page-7-scavspr.png: schmaler Irokese, leicht nach hinten, Farben pink/magenta-rot mit Orange und hellrosa Spitzen,
  Seiten kahl), NICHT nach den alten 3D-Scav-Modellen; Rodin erlaubt.
- Befund: rodin_in/lod4.npz Haar-Flaechen per Farbe (Saettigung > 0,72, Kopf z > 1,45 m) = 8499 von 62500; Haar reicht bis zu den
  Brauen (Stirn bedeckt), Schaedel darunter fehlt (kein Netz). Plan: nach dem QEM-Schritt Haar-Punkte radial auf ein Schaedel-Ellipsoid
  ziehen (geschlossene Kappe), nach innen zeigende Flaechen weg, Kappe als rasierte Kopfhaut bemalen; Irokesen-Kamm (5-7 Zacken,
  nach hinten geneigt) neu als Netz an den Rumpf haengen, Farben prozedural; Augen-Texel abdunkeln. Nur CHAR scav (HP + LP).

## Engine 612ec2d / Paket 262 (24.11. 17:46)
- Kraftwerk: Fass-Reserve bis 500 (GEN_BARREL_CAP), Tanker liefern auch auf Vorrat, hungrig < 10 min; Balken der Reserve am Kraftwerk (display3d)
- Tanker: 4 s Pause nach eigenem Befehl; Gratis-Tanker (je Oelturm/Raffinerie) getrennt gezaehlt (s_freeTankers, Spielstand Tag 14), Fabrik-Tanker frei
- Munitionskisten nur per Schuetzenpanzer (modcrates::capacity = 6 fuer modapc::isApc, kein Autopilot mit Mannschaft an Bord)
- Pickup (ScavLkw) wieder baubar, nur Wrack-Bergung (scavprune.py)

## ===== STAND BEI DER PAUSE (24.11. 18:00, Nutzer: "1-2 Tage Pause, Limit gleich verbraucht - erinnere dich an alles exakt") =====
INSTALLIERT (Spiel C:\WZ-Mod work\Warzone modernized\Spiel, Benutzerdaten\mods\autoload\ScavMod.wz): Engine c33bf43, Viertel 5927666,
  Paket 261 (install/installed_commit.txt + installed_manifest.txt). Karte 2c-LeereWueste.wz in Benutzerdaten\maps und Benutzerdaten-Viertel\maps.
NOCH NICHT INSTALLIERT - als Naechstes (bei geschlossenem Spiel: neue WZlogs pruefen, Spiel\bin\MOD-Ablauf-warzone2100.txt endet mit
  "Ende ohne Fehler"; ZUERST die Viertel-exe via fetch_viertel.sh, dann normal via scratchpad/prep_stream.sh + SendUserFile + device_commit):
  - Engine master 7832d40 (7832d4020f5148a6c09e05a8d0526c6237715a60), Viertel ecf787f (ecf787f2ebc37494f2ce9b60ecc17b236c7b7eca).
    Windows-CI lief ab 17:55 (waitwin-Task bmrwm6gu0); falls der Build fehlschlaegt: gh run view <id> --log-failed, Fehler beheben
    (CI = -Werror mit -Wextra/-Wshadow/-Wcomma usw., vorher mit chkc.sh + denselben Flags pruefen), neu pushen.
  - Paket 262 = /mnt/user-data/outputs/scale_test262.wz.zip (out_u ist schon der Stand 262) -> nach Benutzerdaten\mods\autoload\ScavMod.wz.
    WICHTIG: Paket 262 braucht die neue Engine (eingegrabene Graeben, structcombine.json) - nur ZUSAMMEN installieren.
  - danach install/installed_commit.txt + installed_manifest.txt aktualisieren, Nutzer kurz melden (Deutsch).
INHALT dieses Builds (seit c33bf43): Ausbilden im Gefecht (designableTemplate offline), Strom x3, Kommandoturm/alle Systemtuerme im Designer,
  Doppelklick-Bearbeiten, Custom-Reiter; Panzersperren+Sensorturm nebeneinander (kein Ersetzen), Arty-Feuerbasis neu (Standard-Sensorturm,
  8 Moerser-Gruben paarweise nach aussen, Kanonen-Ecktuerme, 4 Tore, Flammentuerme+Scav-Bunker an den Oeffnungen, Beton-Panzersperren 2 vor den
  Igeln; Flammentuerme links UND rechts jeder Oeffnung - Nutzer kann "nur einer" sagen); Graeben eingegraben (Rinnen-Absenkung, auch flache
  und Erdgraeben), Linienbau ab und zu 1-3 Felder ueberdacht; Bunker in Stellungen SELBST hineinbauen (gewoehnlicher Betonbunker auf
  Sechseck-Stellung, Scav-Bunker auf quadratische; oder Stellung mit Lkw anklicken); Mauern: Ziehen in einem Feld dreht, weiter = Linie;
  Hull Forge Knopf "Form" (Laenge/Breite/Hoehe, Teil oder ganzer Rumpf); Fabrik zentriert (factorycenter.py); Kran-Ring = 9 Felder;
  Oel nur noch per Oeltanker (Roh+Raffinat, nie gemischt), je Oelturm/Raffinerie ein Gratis-Tanker (Zaehler, Fabrik-Tanker frei), Kraftwerk
  Reserve bis 500 Faesser + Balken (rot < 2), hungrig < 10 min, 4 s Pause nach Spielerbefehl, Tanker-Ladung im Spielstand; Umspannwerk
  wieder Pflicht je Netz, Empfang an jedem Mast; Munitionskisten nur per Schuetzenpanzer (ohne Mannschaft); Pickup nur Wrack-Bergung.
OFFEN / ZURUECKGESTELLT:
  - Rodin-Scav-Frisur + nicht leuchtende Augen (Plan oben im Abschnitt ZURUECKGESTELLT; Vorlage NUR die 2D-Sprites tex/page-7-scavspr.png).
  - Fragen an den Nutzer ohne Antwort: Rohoel notfalls direkt ins Kraftwerk (z. B. halbe Energie)? Fabrik nach dem Zentrieren noch "minimal
    zu gross" (z 130 statt 128)? Flammentuerme 1 oder 2 je Oeffnung? Vanilla-Rumpfe/-Antriebe im Konstrukteur im Spiel? Scavs mit Vanilla-
    Tuermen? eigene Mod-Teile ausserhalb Custom?
  - aeltere: Rodin-Schulterplatten (vorher fragen), Auto-Repair entfernen, KTX2 parallel, Reflexionen, versenkte Raeder bei Scav-Autos.
- 24.11. 19:05 INSTALLIERT (limitsparend, nur normale Fassung): Engine 7832d40 + Paket 262 (ScavMod.wz normal). OFFEN: Viertel-exe ecf787f
  (Build lief noch) + Paket 262 in Benutzerdaten-Viertel\mods\autoload nachziehen.

## ===== NEUE LISTE 26.11. 15:57 (erst ALLES abarbeiten, dann EIN Push) =====
Screenshots: /mnt/user-data/attachments/1c8660c5-3dac-580f-a12d-a5b3caf5a113/{82a53f06 (CAM_1A duenne gruene Kreise), dcbb62c3 (Basis auf
LeereWueste, +1332 Bank aber alles ohne Strom), b22744bb (Graeben+Sandsack zur Raketen-Grube), 4f028eef (Referenz anderes Spiel: Graeben),
12ace7e0 (Graben nachts, gezackt), 69e88212 (Scav-MG-Turm an Scav-Mauer), 1b70513b (Schulbus Kanone + "Orders"-Fenster), f1aa7a4f (Orders-Fenster)}
 1 Arty-Feuerbasis: teilweise zurueck, Moerser-Gruben WIE VORHER; Bunker "weit zur Seite der Oeffnung versetzt" (Rueckfrage gestellt)
 2 3 Groessenvarianten der Basen (ordentlicher)
 3 Reichweiten-Kreise wieder duenn/nicht leuchtend (Regression!) - alte Optik zurueck
 4 Pathfinding aller Baueinheiten komplett ueberarbeiten
 5 Muendungsfeuer: Trike u. a. Scav-Einheiten ohne sichtbares Muendungsfeuer - alle pruefen
 6 Maus am linken/rechten Bildrand: Kamera nur DREHEN, nicht schieben
 7 Scheinwerferturm, der sich wie Sensor dreht
 8 Solange +Strom auf der Bank: Fabrik produziert, Gebaeude am Netz haben Strom (nachts mit viel Solar schaltet alles ab - darf nicht)
 9 Sandsack-Verbindung zur Raketen-Grube
10 Bagger zuerst an die Arbeit statt erst Bewegungsbefehl
11 Bagger-Gruppe: jeder sucht eigenes Projekt (Aufteilung nach Naehe), ausser von Hand dazubeordert
12 Bagger stoppen oft, warten lange - sofort weitersuchen
13 Rueckwaertsgang Bagger: sofort Hoechstgeschwindigkeit
14 Scav-Texturen MEGA dunkel - pruefen ob je abgedunkelt; Wellblechdach Scav-Bunker + Solarpaneele spiegeln nicht mehr -> zurueck
15 Stacheldraht zum Ziehen
16 Steilfeuermodus NUR Panzer mit grosser Kanone + alle Raketenartillerie
17 (=5)
18 Landfill-Modelle alle loeschen, neu und viel groesser; Automodelle deutlich weniger Wiederholungen
19 Scav-Busse/Feuerwehr: Waffen-Darstellung (kleine Kanone) kurz - lang wie bei Projekt-Fraktion
20 Raketen vom Raketenjeep groesser gemacht? pruefen/antworten
21 Infanterie in Kratern: Mitte statt Rand, sinkt durch Boden
22 Ausbildung blauer Van pruefen
23 Laufanimation Infanterie nur noch geduckt
24 Scav-MG-Metalltuerme + Wehrgang (Treppengestell/Plattform vom Scav-Kraftwerk) hinter Scav-Mauern, alle Verbindungsstuecke, Turm ab und zu
25 Zusatz-Befehlsfenster "Orders" ueberfluessig -> integrieren, keine Duplikate
26 RMB-Bewegungsbefehl: gedrueckt halten + ziehen = Blickrichtung nach Ankunft
27 Steilfeuer-Animation (Rohr hoch) beim Fatboy fast instant - pruefen (frueher langsamer, Artillerie-Walker ist gut)
 - 16:08 Nutzer: Defilade-Screenshot (Graeben anderes Spiel) IGNORIEREN - Aufgaben dazu "viel spaeter". Bunker-Frage nicht beantwortet ->
   eigene Lesart: Bunker direkt an die Oeffnung (nicht weit seitlich versetzt).
 ERLEDIGT (Engine, lokal, nicht committet): #1 Ringe Stromnetz-Modus leuchtend (modgrid::supplyRings + range_rings), #2 Bank speist
   Netze mit Umspannwerk (modgrid bank), #3 Rand links/rechts dreht (display.cpp edgeTurn, 90 Grad/s), #4 Rechtsklick-Ziehen
   (modfacing::processRightDrag, awaitMove)
 ERLEDIGT: #10-13 Bagger: modbuild::organize (Arbeit vor Fahrt, Aufteilen nach Naehe, Linien teilen, fertige Auftraege ueberspringen),
   autoHelp sofort/24 Felder/leere Baustellen zuerst/takeFreeJob; modinertia ohne Baufahrzeuge; move.cpp Bagger rueckwaerts 100 %, sofort;
   #4 Pathfinding Bauer: action.cpp modBuildApproach (freies Randfeld statt Mitte, verteilt), Reichweite Fahrzeuge 2 Felder, kein
   unnoetiges Losfahren wenn schon in Reichweite
 ERLEDIGT: #16/#27 Steilfeuer: arty.py nur grosse Kanonen (Gewicht >= 10000) + Raketenartillerie (36 Fassungen, out_u aktualisiert:
   alte _ARTY entfernt, arty.py + loadfix.py), Engine modarty nur Fahrzeuge, action.cpp Rohr hebt mit Ziel 20 Grad/s und feuert erst oben
   (Fatboy war 90 Grad/s + Sprung beim Schuss); Mechs unveraendert
 ERLEDIGT + lokal committet (master, NICHT gepusht): #25 Orders-Fenster -> Knopfzeile im WZ-Befehlsfenster (modrosette::addOrderButtons,
   Feuer-/Orders-Sechseck verborgen, Arty-Knopf doppelt entfernt), #21 Krater: modcover Kratermitte (modterrain::craterCenter),
   sinkStandF folgt Netz (Unterteilung > 1), #23 geduckt laufen (modrecoil::duck bei Bewegung)
 ERLEDIGT: #5/#17 Muendungsfeuer eingebauter Waffen (component.cpp, scavflash.py: Anschluesse extrike/exbuggy/exjeep), #19 Bus/Feuerwehr-Kanone
   gnlcan_scav (Vanilla-Groesse), Scav-Hubschrauber-MG gnlmg1_scav; #20 Raketenjeep: unveraendert (Antwort); #22 Van: im Log nichts -> Rueckfrage;
   LOG-FLUT gefunden: modsetup.js wuesteInit lief auf "LeereWueste" (indexOf Wueste) -> Belagerungs-Artillerie ausserhalb der Karte,
   2 GB Log (WZlog-1124_190914), behoben (wueste.py + out_u modsetup.js). #14 Glanz: Engine Modus 2 "_glint" (tex.cpp pie_TexPageIsGlint,
   piedraw, 4 Shader), glint.py (page-7-barbarians-* + Solar) in bu2.sh nach factorycenter.py; out_u angewandt (80 Modelle)
 ERLEDIGT: #1/#2 Feuerbasis neu (Moerser wie bis 24.11., Bunker +-1 an der Oeffnung, Flammen +-2, Oeffnungen bei mittel/gross 1 Feld versetzt),
   Strg+Mausrad Groesse, Klick setzt; NEU Schlachtplan "Base" (basePlan, mittel/gross) nach Nutzer 16:45 ("1-2 Vorlagen kompletter Basen
   wie Screenshot, gleichmaessig"); #7 Scheinwerferturm (searchlight.py + modheadlights), #15 Stacheldraht (barbedwire.py), #24 Wehrgang +
   MG-Plattformturm (wallwalk.py, Mauer-Upgrade), #18 Landfill neu (landfill.py: 16/30/49, Lackfarben, Beutel, Ebenen; display3d zeichnet
   alle Ebenen bei Landfill*)
 NEU 16:45: Gelaende-Uebergaenge (Transitions) fuer ALLES, pixelig/kraeftig statt blurry (Classic, Remastered, HQ); Pixel-Skalierung
   kuenftig mit https://www.sprite-ai.art/tools/upscale-pixel-art (im Gedaechtnis). Blauer Van = Scav Van (aus WreckedVertCampVan) -
   Nutzer evtl. nur zu wenig Energie. Sandsack/Raketen-Grube: Nutzer fragt, welchen Screenshot ich meine -> erklaeren (b22744bb 18:41).
 ERLEDIGT 26.11. ~17:10: Gelaende-Uebergaenge (Engine 6b3e78e): Klassik - jede Kachel streut an Kanten zu anderen Kacheln 16er-Bloecke der
   Nachbarkachel ein (gespiegelt + deren Drehung; andere Bodenart Saum 0,45, gleiche 0,22; Klippe/Wasser/Beton scharf; Daten in grounds
   = Nachbar-Kacheln, groundWeights = Lage); Normal/Remastered - ein Boden je Block (Ecken-Gewicht + Zufall) statt weicher Mischung,
   Decals laufen an Feldern ohne Decal blockweise aus (Bits 24-27 der Decal-Nummer). GL-Shader per WebGL2 geprueft (scratchpad/glslchk).
 GEPUSHT 26.11. ~17:25: master 7342688, viertel 6499818 (waitwin bowbsffr4; 6b3e78e/6711ecb abgebrochen - Strassen schmaler Saum,
   durchsichtige Stellen nicht einstreuen; Simulation scratchpad/glslchk/sim.py). Paket 263 = /mnt/user-data/outputs/scale_test263.wz.zip
   (out_u + pieorder/validate/piecheck/xref/ktx2pack). Paket 263 braucht die neue Engine (Glint-Modus, eingebautes Muendungsfeuer,
   Scheinwerfer-Kegel, Landfill-Ebenen) - nur ZUSAMMEN installieren, Viertel zuerst (exe + Paket nach Benutzerdaten-Viertel).
- 26.11. 18:30 INSTALLIERT: Engine 7342688 (normal) + Viertel-exe 6499818 + Paket 263 in Benutzerdaten UND Benutzerdaten-Viertel (autoload).
## 26.11. 17:31 NEUE PUNKTE (in Arbeit): Oliv-Kaserne (olivebarracks.py, fertig in out_u), grosse Basis Diagonalen (Munition/Aussenposten/
   Reparatur/Oellager + Sensorturm, modpaint.cpp), Scav-Sensortuerme ab Start (scavsensors.py), Uebergaenge: 8 Nachbarn, Feinauslauf
   (Schwelle aus 8/4/2/1-Texel-Bloecken), Klippen/Wasser/Ufer/Krater/Drehungen, Betonrand gepixelt, Decal-Deckkraft gepixelt, Feinraster;
   Test-Rig scratchpad/ttest (echter Shader per WebGL2, alle Paare je Kachelsatz + gemischt).
- 26.11. ~18:45 GEPUSHT master a3c290c / viertel 74691bc (waitwin bmvg4j43k): Uebergaenge vollstaendig + grosse Basis neu. Paket 264 =
  /mnt/user-data/outputs/scale_test264.wz.zip (Oliv-Kaserne, Scav-Sensortuerme). Pruefstand-Ergebnis (echter Klassik-Shader, alle Paare,
  zufaellige Drehungen): Arizona 242 Kacheln 462720 Kanten, Urban 85 / 56784, Rockies 84 / 55444, Wueste+Stadt+Winter gemischt 239 / 451248,
  Urban Feinraster 56448 - an jeder Kante mischen beide Seiten je ~50 %, harte Schnitte 0,01-0,07 % (Ufer mit durchsichtigem Wasser +
  Zufall bei 8 px/Kachel). Bewusst ohne Uebergang: Orbit-Leere (Inselrand), Kartenrand. Normal/HQ: Wasserlinie (Wasser-Shader) unveraendert.
## 26.11. 19:32 NEUE PUNKTE (erledigt, Engine fea0572 / viertel f4f1e77 gepusht, waitwin b5h0cuqun; Paket 265 = voller bu2-Lauf):
 - Bagger: per Shift gesetzte Wegpunkte vor einem Bauauftrag werden wieder abgefahren (modbuild s_waypointDroids, synchron gepflegt in
   onPlayerBuildOrder); "Arbeit vor Fahrt" nur bei gewoehnlichem Fahrbefehl
 - Schlachtplan schiebt Rosette/Map-Knoepfe nicht mehr hoch: stackTop = Bildschirmunterkante; Schlachtplan sucht freien Platz
   (ueber der Rosette, sonst links daneben unten buendig, nie auf Oel-Fenster/Ebenen-Knoepfen; modoilui/modlayer::screenRect)
 - Ducken: Engine kippt die Figur nicht mehr (modrecoil::duck aus); crouchrun.py neigt in den Rodin-Laufanimationen nur Rumpf/Kopf/Arme/
   Waffe um +16 Grad (Drehpunkt Hueftmitte), Beine unveraendert
 - Scav-Frisur (rodinscav.py "punk"): Flammenhaar auf Schaedelkappe gezogen, Kopfhaut rasiert (Stoppeln), Irokese aus 9 Keilen
   (magenta-rot, orange Straehnen, hellrosa Spitzen, nach hinten), Augen dunkel; Vorschau /tmp/claude-0/rs_punk_overview.png
 - Oliv-Kaserne, Scav-Sensortuerme, grosse Basis (Munition/Aussenposten/Reparatur/Oellager/Sensorturm) - siehe oben
 - Spiel lief um 19:19-?? -> Installation erst bei geschlossenem Spiel (Viertel zuerst)
 - 26.11. 20:13 Paket 265 = /mnt/user-data/outputs/scale_test265.wz.zip (bu2 0 Fehler, xref 0; Punk/geduckt/Oliv/Scav-Sensor im Log
   bestaetigt). Gehoert ZUSAMMEN mit Engine fea0572 / Viertel f4f1e77 (Ducken aus + Oberkoerper-Animation).
## 26.11. 20:16 NEUE PUNKTE (erledigt, Engine e26ba77 / viertel 3b9a4ee gepusht, waitwin bzmckq3bf; Paket 266 = voller bu2-Lauf):
 - Feuerbasis: Ecktuerme = A0BaBaGunTower (BLBRBTW1, Eckversion mit zwei Mauerstummeln; Drehung wie Kampagne: oben links 90, oben rechts 0,
   unten rechts 270, unten links 180 Grad; modpaint cornerTowerDir/endTowerDir), Tor + Oeffnungen immer in der Mitte (Achsen-Gruben ein Feld
   zur Seite, R2/R3 gedreht), Bunker +-1 neben der Oeffnung, klein ohne Flammentuerme, gross Ripple (Emplacement-Rocket06-IDF) wenn erforscht
 - 3 Scav-Lager (campPlan, nach cam1a/cam1b/sub1-2): 0 Rechteck 7x5 (2 Ecktuerme vorn, Endtuerme an der Oeffnung, Fabrik, Kraftwerk,
   Flammenturm, 2 Raketenstellungen davor), 1 mit Kerbe vorn rechts (Turm in der Innenecke, Raketenstellung in der Kerbe), 2 mit Bastion
   nach Norden (2 Tuerme, Raketenstellung darin) + Mauer-Abzweigung nach Osten mit Endturm. Vorderseite immer Sueden.
 - Alle Vorlagen unter EINEM Knopf "Templates" (ehem. "Base"; "Firebase" aus der Liste): Auswahlliste links neben dem Schlachtplan, solange
   der Modus aktiv ist; Strg + Mausrad blaettert; Name am Mauszeiger. Feuerbasis per gezogenem Kreis waehlt weiter die Groesse.
 - Rosette "zweimal klicken": Ursache = Mitte (alles ausblenden) liess s_planOpen an; naechster Klick hob Ausblenden auf UND schaltete zu.
   Jetzt oeffnet der Klick nach dem Ausblenden immer. Trefferflaeche Sechseck statt Ellipse (Ecken oben/unten trafen nur den Grund).
 - Munitionsdepot Variante 2: A0BaBaAmmoDepotCon "Ammo Depot (concrete)" = Original-BLMRTPIT (Projekt-Beton-Sechseck) + Kisten ohne Paletten,
   1 Einheit in den Grubenboden gesenkt, teils gestapelt (depot2.py LAYOUT_CON); Vorschau scratchpad/pv/depz.png (Z-Puffer-Renderer
   scratchpad/tpl/zrender.py - pieview.py zeichnet die Tiefe falsch herum!)
## 26.11. 20:54 (erledigt, Engine 9951309 / viertel 2088b0f gepusht, waitwin b9hxj82gy; e26ba77/3b9a4ee und f4f1e77 abgebrochen - ueberholt):
 - Gefechts-Menue: Farb-/Fraktionsspalte samt Auswahl (openColourChooser) aus den Spielerzeilen entfernt; Spielerfarbe ueberall aus dem
   Hauptmenue (war_GetSPcolor statt war_getMPcolour: netplay Host, Beitritt, resetPlayerConfiguration); Option "Mehrspieler: Unit Color"
   entfernt; modfactech::prepareStart faerbt Menschen nicht mehr um (KI: zufaellige Fraktion + Fraktionsfarbe wie bisher).
 - Noch doppelt: Optionen > Standard > Kampagne "Unit Color" (gleiche Einstellung wie die Farbfelder im Hauptmenue) - Rueckfrage gestellt.
 - Nutzer (26.11. 20:54): der Mod ist jetzt offiziell eine eigene Version - alter, nicht mehr gebrauchter Code darf weg. Bald kommt die
   neueste offizielle WZ-Version zum Vergleich (UI, Einstellungen, Gameplay): alles durchgehen, das Beste uebernehmen, im Zweifel unsere
   Variante, IMMER nachfragen; ist dort etwas besser geloest, zuerst beide Varianten zeigen.
## 26.11. 22:19-23:30 (Engine 1ed5bdb / viertel 63a70f6 gepusht; Aufraeum-Commit 8173a80 noch lokal; Paket 267 im Bau)
 - INSTALLIERT 22:30: Engine 9951309 + Viertel 2088b0f + Paket 266 (beide Benutzerordner).
 - "Unit Color" (Kampagne) entfernt (Antwort "ja"), PlayerColorOptionsSelector geloescht.
 - Abrissbirne: wreckball.py hatte nach der Freischaltung enableComponent (= nur erforschbar) eingetragen -> Teil weg; Skriptteil geloescht
   (Freischaltung steht in vanillabuild.py). Ebenso gdiart.py (ersetzter GDI-Artillerie-Cyborg: Vorlage/Forschung/Freischaltung weg,
   juggernaut.py loescht Waffe + Modell nach Gebrauch als Werte-Vorlage).
 - modsetupend.py (neu, ersetzt nichts): doppelte Freischaltungen loeschen, Bau bricht ab bei enableComponent in modSetupPlayer,
   Freischaltungen auch beim LADEN (rules.js eventGameLoaded / gameloaded.js alle Spieler).
 - Spielerfarbe: factioncolour.py GELOESCHT (ueberschrieb die Hauptmenue-Farbe beim Start); colour.py setzt nur noch einen Anker
   "// MOD-ANKER" (mfparts.py/modsetup.py angepasst).
 - MF-Drill-Truck (mfdrill.py, bestaetigt 22.11. 17:43) stand NICHT in bu2.sh -> wieder aufgenommen (+ Rumpf B2MFDrill ab Start).
 - Schacht: Objekt-Pruefung statt Kachel (Untergrund-Ansicht), Zeiger "hineinfahren", Befehl gemerkt (Gedraenge vor dem Schacht).
 - Bagger raeumen 1x1-Steine/Truemmer/Baeume vom Bauplatz (ObstacleScope in validLocation, clearObstacles beim Baubeginn); Plaene/
   Vorschau mit Bagger bauen nicht drumherum. Riesen-/Kolossal-Felsen und Lavafelder bleiben (Rueckfrage, ob die auch weg sollen).
 - Fehlerflut 26.11. 20:05 (367 MB Log): Vorlagen-Vorschau am Kartenrand -> clipToMap fuer alle Plaene.
 - Spielstaende mit geloeschten Teilen/Bauwerken laden (unbekannte Eintraege uebersprungen).
 - AUFRAEUMEN (Wunsch 22:35/22:46 "alles sauber"): Engine 16 ungenutzte Funktionen, modrailbeam, Duck-/Autogang-/Wegschiebe-Pfade,
   Strompflicht-Merker. Bau-Skripte geloescht: mfanim, mfanim2, mfcombot, mfjetanim, frigate, wzmech, hpcombots, cnc3inf, anim_backup,
   pieparse, qa_tiles, scshield_preview, shieldpreview, sweep, wreckprev, unify, w2prop, criminisi, fillcircle, prevskel, shadeview,
   scavify, spritescav (+Cache), gen/make_sprites|make_tex32_face1|make_tex32_punk|pie_preview, tools/multiview, b.sh, bc.sh, bu.sh;
   Ordner out, out_ca, out_t, uni2, fmvtest, snd_prev, tools_sr, engine_patches, tmp, prev; 60 lose Vorschaubilder; alte C++-Kopien.
   Paket 267 gebaut (0 Skriptfehler, 0 Querverweis-Fehler). Danach: AUS-Zeilen aus bu2.sh geloescht; notitan.py + nocnc3.py geloescht
   (fanden 0 Eintraege). cache_prebody bleibt (rodinscav.py braucht die alte Laufanimation). NOCH DA (verflochten, 2. Stufe):
   sc_pre.py-Klone + scavdups.py (256 Scav-Kopien angelegt und wieder geloescht), balldrone.py + nodrones.py (Datenquelle fuer mfflier.py).
   Engine gepusht: master 3aa8379 / viertel f2d2558 (waitwin bnx8obvxn). Installieren: Engine ZUERST bzw. zusammen mit Paket 267
   (Paket 267 hat CyborgGDIArtillery entfernt - alte Engine lehnt Spielstaende damit ab, neue ueberspringt). ACHTUNG: scavbody.py fehlt als Quelle - nur scavbody.pyc (infbody.py/infskin.py importieren es) - NICHT loeschen.
## 26.11. 23:17 Antworten des Nutzers
 - Wegschieben stehender Einheiten: Code BLEIBT (wiederhergestellt, weiter aus). Idee fuer spaeter: schwerere Fahrzeuge schieben leichtere,
   nicht umgekehrt; Infanterie in engen Graeben / leichte Fahrzeuge bei versagender Wegfindung; Scav-Einheiten dabei NICHT anfassen.
 - Grosse Felsen (2x2/3x3) raeumt der Bagger NICHT - die muss man mit Waffen sprengen. Lavafelder bleiben.
 - Scav-Kopien der Vorlagen + Balldrohnen restlos loeschen (erledigt: sc_pre.py kopiert keine Vorlagen mehr - Ergebnis sonst identisch
   geprueft; scavdups.py, balldrone.py, nodrones.py geloescht; mfflier.py ohne Drohnen-Vorlage; crew.py ohne Drohnen-Zweig; Engine:
   modvoice-Sonderregel fuer Drohnen weg, Kommentare). Paket 268 im Bau. Engine master 6bac17f / viertel 44cfff2 gepusht.
 - Immer melden, wenn eine Loeschung etwas anderes kaputtmachen wuerde.
 - Paket 268 gebaut (0 Fehler): Vorlagen/Rumpfe/Antriebe/modsetup.js IDENTISCH zu 267 geprueft; 107 Fern-Sprites (imp_*) weniger - die
   gehoerten zu den geloeschten Scav-Kopien (impostors.py lief vor scavdups.py). Drohnen hatten keine eigenen Klaenge (Laser = Vanilla);
   alle 2068 Klangdateien im Paket werden benutzt. clean.py: "Drone"-Namensregel raus.
 - 27.11. 00:xx: Viertel-Build f2d2558 FEHLGESCHLAGEN - modconcrete::isEdgeTile war "ungenutzt" nur in master, die Viertel-Fassung (terrain.cpp,
   nur WZ_MOD_FINE_GRID) braucht es -> wiederhergestellt (master b0ee2b4 / viertel 3c3b4e5, waitwin bwqfghuqp). MERKEN: tote Funktionen
   immer auch im Viertel-Baum suchen (git grep in /home/claude/wz-viertel). Master 3aa8379 lief erfolgreich durch.

## 27.11. 01:55 Funde im laufenden Spiel-Log (WZlog-1127_013155, Engine 9951309 + Paket 266 installiert)
 - b0ee2b4 / 3c3b4e5 Windows-Builds erfolgreich - NICHT installiert, Spiel lief.
 - Spielstand "Alpha 1 4" liess sich beim zweiten Laden nicht laden: "setup.players colour out of range". Ursache: der Mod hat 17 Farben
   (16 = Wuestentarn), gamestate_savegame.cpp und wzapi changePlayerColour liessen nur 0-15 zu -> MOD_NUM_PLAYER_COLOURS
   (master d89c659 / viertel 0097460 gepusht, waitwin birnvldbx). Der namensbasierte Lader (game.cpp) war nicht betroffen.
 - "Could not find: modsearchlamp.pie": searchlight.py legte den Scheinwerfer nach components/sensors/ - die Engine sucht Modelle nur in
   structs/ misc/ effects/ components/prop|weapons|bodies/ features/ (imdload.cpp modelGet) -> jetzt components/weapons/. xref.py prueft
   ab jetzt den ORDNER jedes Modells (vorher nur den Dateinamen, darum unbemerkt). Paket 269 im Bau.
 - Sk-Stadt: Scav-Geschuetzturm von Spieler 1 stand auf der Kommandozentrale (installierte Karte vom 17.11., HQ-Mitte noch fuer 3x3).
   Korrektur nur in struct.json: beide HQ +1/2 Kachel aufs 2x2-Raster (wie citymap.py seit 18.11.), sonst nichts geaendert; geprueft:
   0 Ueberlappungen, 0 Merkmale darunter. NICHT neu erzeugt: das aktuelle citymap.py setzt inzwischen auch die Artillerie-Stellungen
   anders (stadt_arty_spots.json wiederhergestellt). Datei: /tmp/claude-0/stadtchk/2c-Stadt.wz -> Benutzerdaten\maps (Viertel hat die
   Karte nicht). Wueste/LeereWueste/Wuestenland: 0 Ueberlappungen.

## 27.11. 02:09 Wuensche (erledigt: Engine master 5b68f07 / viertel 2aaa75c gepusht, waitwin bhx7ei7li; d89c659/0097460 abgebrochen - ueberholt;
## Paket 270 im Bau)
 - Produktion: Shift+Klick 5 mehr je Klick, Strg+Klick Endlos-Schleife an/aus, bis 100 je Vorlage (structure.cpp MAX_IN_RUN 100, eigener
   MAX_LOOP_SETTING 9 fuer den Schleifenzaehler). Rechtsklick auf leere Vorlage = nichts (vorher Hoechstzahl). Tooltip-Hinweis.
 - Rueckzug: Ursache = Vorruecken als Standard (14.11. Punkt 12: Rechtsklick = Erkunden, Alt = reine Fahrt) + "Verfolgen" vom Schlachtplan.
   Jetzt: ist eine gewaehlte Einheit im Gefecht (greift an / schoss / wurde getroffen in den letzten 5 s), wird der Klick fuer die ganze
   Gruppe eine reine Fahrt; wer auf Verfolgen steht, steht danach auf Bewachen. Ohne Gefecht ruecken sie weiter vor (Wunsch 14.11. bleibt).
 - Befehlsfenster: neue Knoepfe im WZ-Stil (wzhd.py ORD_ICONS "wz_o_*": Pixelkunst auf image_ord_guardup, Farben der WZ-Symbole, Panzer
   Pixel fuer Pixel aus "Verfolgen"), 36x24 wie die WZ-Knoepfe, drei je Zeile. Auch die Leiste an der Rosette (Formationen/Ebenen).
   "Verdeckt": nichts liegt uebereinander - "Zur Verschrottung" zeigt WZ nur mit Fabrik oder Werkstatt (im neuen Kampagnenspiel gab es bis
   01:50 noch keine). Nebenfund: Fabrik-Befehlsfenster zeigte "Kreisen" statt Verfolgen/Bewachen/Halten (feste Nummern) - behoben.
 - Schnuller = IMAGE_MEDAL_DUMMY (WZ zeigt ihn in der Spielerliste bei weniger als 5 Partien) - Anzeige entfernt (Eintrag in frend.h bleibt
   als Platzhalter, sonst verschieben sich alle Bildnummern).
 - Rosette rechts im WZ-Farbstil (rosette.py): flache kraeftige Flaechen (grau/Zahnrad, dunkelblau/goldener Stern, WZ-blau/drei Panzer als
   Strichzeichnung, gruen/Ringe wie das Atom, dunkelrot mit Raster/gelbe Ebenen), Kantenlicht wie Hammer/Stern, gedrueckt mit hellem Rand.
 - Scav-Fahrzeuge mit sichtbarem MG: seit scavflash.py (26.11.) haben extrike/exbuggy/exjeep einen Anschluss - die Scav-Fassungen der
   Spieler-Rumpfe (Body1REC/2SUP/3MBT/4ABT-Scav) tragen echte MGs mit Modell, die dort gezeichnet wurden. body.json "hiddenWeapons"
   (scavflash.py) + Engine: kein Waffen-/Halterungsmodell, nur Muendungsfeuer.

## 27.11. 02:38 Wuensche (erledigt: Engine master f5eca58 / viertel 1a7df25 gepusht, waitwin brez2zvnh; 2aaa75c abgebrochen; Paket 271 im Bau)
 - Daemmerungs-Leuchten: Ursache = Nachtlichter (modnightlights, bis 36 Punktlichter an Gebaeuden) gehen ab visualNight 0,05 an, die Sonne
   ist noch fast voll -> Boden gleichmaessig von oben beleuchtet (Bilder: Basis 1,5x so hell, ferne Huegel 1,15x). Morgens nach wenigen
   Sekunden aus -> wieder mattes Tageslicht (Umgebung 0,5, sonst nur Sonnenrichtung). modweather DAY_AMB {2.6,2.5,2.3} / DAY_DIF
   {1.25,1.2,1.12} tagsueber (nur Oberflaeche), zur Nacht wie bisher. NACHFRAGEN, ob es so passt (zu hell/zu flach?).
 - Roter Pickup (scavcars.py B2ScavPickup, Kartenauto mipickup) 1,65-fach: ca. 78 x 31 x 40 (vorher 47 x 19 x 24, Schuetze 28).
   Die anderen Kartenautos (Chevy, blauer PKW, Suzuki) sind gleich klein - nicht geaendert (fragen?).
 - Kartenknoepfe "Map"/"Symbols": bei schmaler Minikarte (cam1a) ragte die Zeile rechts aus dem Bild -> modbigmap rx geklemmt.
 - Wracks: liegen frei ohne Kachel-Zuordnung -> mouseTarget/Mauszeiger fanden sie nie (Rechtsklick = Fahrbefehl; auch Abschleppen ging
   nur ueber den Bergungs-Einsatz). modwreck::wreckAtTile. Angriff mit allen Waffen (ModWreck* schon damageable seit 17.11.); dazu die
   Kartenwracks Wreck0-5, Wrecked*, hoverwreck, BlueCar/Chevy/Pickup damageable (wrecks.py).
 - Bagger raeumen Wracks: Rechtsklick (DORDER_RECOVER), am Wrack (2 Felder) weg, Kachel frei, Schrott = Baukosten/10 x3 als Energie
   (INC_SALVAGE), Meldung; Bagger helfen beim Bergungs-Einsatz (modpaint) als "Berger".

## 27.11. 03:06 Wunsch WASD/Verfolgerkamera (erledigt: Engine master 11c714c / viertel 9a76e7d gepusht, waitwin; f5eca58/1a7df25 abgebrochen)
 - Gefahrene Einheit hielt an: DORDER_NONE + Bewachen -> automatischer Wachbefehl an der Stelle (Rueckkehr zum Wachpunkt), actionDroid(NONE)
   -> moveStopDroid (Ziel weg), Angriffs-/Mod-Logik lenkte um; Korrektur nur alle 120 ms; Bildruckler > 150 ms = "Taste los".
   Jetzt modfacing::isDriving/blocksMove: move.cpp (moveDroidTo/Turn/Stop/ReallyStop) verwirft fremde Bewegungen, orderUpdateDroid ruht,
   kein Anlassen (modinertia), 350 ms Fenster. Schiessen bleibt.
 - Kamera: einzelne Bodeneinheit direkt (interpolateObjectSpacetime, keine Feder); VTOL/Gruppen wie bisher.
 - Umschauen: LMB halten + ziehen in der Verfolgerkamera (Bildschirmbreite = 180 Grad), Loslassen = geradeaus. FRAGEN, ob der Blick
   beim Loslassen stehen bleiben soll.
 - Paket 271 fertig (0 Fehler; 14 Kartenwracks beschiessbar; Pickup 39 x 31 x 78).
 - 04:35 Engine 11c714c / viertel 9a76e7d Windows OK. Installation vorbereitet (fetch_viertel.sh, prep_stream.sh: 43 Dateien, gross nur
   bin/warzone2100.exe), Paket 271 und Stadtkarte (outputs/2c-Stadt.wz -> Benutzerdaten\maps) liegen bereit. Rechner NICHT erreichbar
   (Bruecke getrennt) - installieren, sobald er wieder da ist und das Spiel zu ist (Viertel zuerst).
 - 27.11. 16:05 INSTALLIERT: Engine 11c714c (normal) + 9a76e7d (Viertel), Paket 271 in beiden Benutzerordnern, Stadtkarte HQ-Korrektur.
 - Absturz 27.11. 03:19 (alte Engine 9951309): 17x "null effect imd" (addEffect legt den Effekt trotzdem an) -> Lesen aus leerem Modell
   (0x178). Keine Symbole (Windows-CI laedt keine debugsymbols hoch). Vermutete Quelle: fehlendes modsearchlamp.pie (seit Paket 269 da).
   Engine: effects.cpp verwirft Effekte ohne Modell (erste Fundstelle je Gruppe/Typ ins Log), renderEffect prueft - eigener Build.

## 27.11. 16:16-18:52 Wuensche (Engine master 3ed3241 / viertel 2a259d8 gepusht, waitwin bzwk1zq77; Paket 272 im Bau)
 - 17:52 INSTALLIERT: master 0b17476 / viertel b29ecec (Paket 271 unveraendert): Absturz Munitionsdepot (modcrates: Truemmer EMITTING_DR
   OHNE Modell -> echte Truemmer getRandomDebrisImd; = auch der Absturz 03:19), Tageslicht nur auf dem Boden (pie_SetTerrainLightingScale,
   terrain.cpp Gelaende+Wasser), gewaltigerer Explosionsklang (modshockwave::bigBoomSound: Knall + Nexus-Donner + Einsturz, dann
   Nachexplosionen; Munition knattert/Querschlaeger, Oel Feuerbaelle).
 - "Absturz bei jedem ersten Start": Avast (DeepScreen) laesst jede neue Fassung zuerst im Testbereich laufen; dort stuerzt sie ab (schwarzes
   Fenster, Prozess 6892 ohne Spuren auf der Platte - Testbereich verwirft Schreibzugriffe), danach echter Start (9316) normal. Nutzer:
   Avast-Ausnahme fuer Spiel-Ordner selbst eintragen (erklaert). Fuer andere: Signieren (SignPath kostenlos fuer OSS / Microsoft Artifact
   Signing) - Entscheidung des Nutzers. Engine: Absturz < 30 s nach Start still (Mini-Dump, Marke STARTABSTURZ im Ablauf-Protokoll),
   Hinweis beim naechsten Start im Hauptmenue (Annahme "ja", Frage unbeantwortet).
 - "Forschungszentren ohne Strom": war das MF-Besatzungskonto (2 Kasernen = 80, gebraucht 160). Nutzer: "Streich JEGLICHES
   Besatzungsscript aus MF" -> Besatzungskonto (modgrid, crewCost/Provide/Start) UND Piloten-System (modcrew, Aussteigen-Knopf,
   neutrale Combots, MFCrew) komplett entfernt; Paket: crew.py -> cryofarm.py (nur Gebaeude), mfcrew.py geloescht, crew-Schluessel aus
   energy/hydro/nuclear/rocketsilo/satellite/substation/fatboy/kanon/mfflier/barracks, Eject-Bilder aus rosette.py/wzhd.py,
   standcrewless aus mfanim3.py. Sicherung der alten Skripte im Scratchpad crew_backup.
 - Befehlsstreifen: bleiben stehen (Stroke.id/planned, PlanTask.stroke; weg, wenn keine Einheit den Auftrag mehr hat), Planauftraege
   ohne 15-Minuten-Grenze, Clear Plan loescht Streifen + Auftraege; Leuchten additiv (ModGlowAdditivePSO, kHalo) wie Sensorringe,
   Kern farbig (wenig Weiss); Verteidigungslinie hw 11 (statt 5,5), Querstriche alle 7,5 hw (statt 1,9), Laenge 1,9 hw. NACHFRAGEN, ob es gefaellt.
 - Hull Forge: Waffenplaetze Nase/Rollen (Mount.pitch/roll, gespeichert [x,y,z,yaw,pitch,roll]); Spiel: tiltMatrix am Anschluss +
   tiltedAim (Rohr zielt im Rumpf-Rahmen weiter genau), Muendung (droid.cpp) gleich.
 - Frage beantwortet: weisses Projektil im Community-Bild = Vanilla-Kanonengranate (fxcammo/fxshcana, Sprite auf page-21-fx), keine Rakete.

## 27.11. 19:07-21:xx Wuensche (Engine master 1fe2231 / viertel 47e022c gepusht; danach 19cb1ab lokal - Antriebsplaetze)
 - CI: Windows-Builds 9ef0c49/71afb9e scheiterten 2x an 504 von github.com/WebKit/WebKit/raw (ANGLE-Overlay-Port; vcpkg-ABI nach Runner-
   Update neu -> ANGLE wird neu gebaut). Fix: Overlay-Port laedt zuerst raw.githubusercontent.com, dann github.com, dann jsDelivr (1fe2231).
 - Hull Forge "Textur von einem anderen Body" (9ef0c49): PARTS-Knopf oeffnet Fenster (Part/Whole hull, From hull..., Own) - Umfaerben ueber
   Helligkeitsverteilung (modtex_*.png im Benutzerordner).
 - Unit Designer (Fleet): Waffenplaetze leuchten im Vorschaufenster (leere: gelber Platzhalter-Turm; Ring + Nummer), Nummern-Knoepfe golden
   = angezeigt; Klick waehlt + zeigt, nochmal Klick blendet aus, Rechtsklick nur Anzeige; Auge-Knopf alle an/aus; Standard an. Vorschau
   zeigt die Neigung der Plaetze.
 - SupCom: 149 Einheiten (UEF/Aeon/Cybran/Kampagne UX*/Patch D*) aus supcom/units lokal umgewandelt (scunits_prep.py ->
   supcom_local/scunits: PIE 4 + Albedo/Teamfarbe/Normalen/Glanz), scunits.py ins Paket (bu2.sh nach supcomtrans.py), Rumpfe SC_<CODE>,
   Engine sortiert "UEF - Land" usw. unter SupCom. Groessen wie in SupCom (Striker ~ WZ-Mittelpanzer, CZAR 11 Felder!). Gebaeude (UEB/UAB/
   URB/UXB) und OP*-Requisiten NICHT - Nutzer fragen, ob gewuenscht. Ohne Blaupause (UX*, UES0403) Massstab 0,3 geschaetzt, Namen = Code.
 - Antriebsplaetze (19cb1ab): Hull Forge bis 8 Laufwerke (Def.drives: pos/yaw/scale/body), Speichern zentriert den Grundriss; Spiel zeichnet
   je Platz das Laufwerk seines Antriebs (modslots driveProp, Platz 1 = Hauptantrieb, bestimmt die Bewegung), weitere Laufwerke: Antriebs-
   Anteil an Gewicht/Kosten/Bauzeit/LP, je +35 % Zugkraft. Unit Designer: Antriebs-Knoepfe im Reiter Antrieb. Annahme "Mehr Zugkraft"
   (Frage unbeantwortet). Spaeter: VTOL mit Ketten (Laufwerke je nach Zustand), Hover faehrt Raeder aus; Lauf-Beine als Hauptantrieb
   ignorieren die Antriebsplaetze; Fahrspuren nur vom Hauptlaufwerk.

## 27.11. 20:38-22:xx Wuensche (Engine master 1bd24fa -> 2ff15a2 / viertel 467bad3 -> cc1e472 gepusht, CI laeuft)
 - SupCom-Groessen: scunits.py staucht alles ueber 200 Einheiten: neu = 200*Wurzel(alt/200) (CZAR x0,37, Fatboy x0,65 ...), Nutzer informiert.
 - SupCom-Gebaeude: 204 Gebaeude/zivile Bauten (UAB/UEB/URB/UAC/UEC/URC/UXB) gestaged, umgewandelt, Quellen geloescht (Blaupausen in
   supcom_local/units). Ohne Modell: UAB5204, UEB5204, UEB5208, URB3103, URB5204, URB5206; URC0002 (Requisite) ausgelassen. Ohne Blaupause:
   URB0401 (ortsfeste Scathis, 0,1), URB3302 (0,125), URB4301 (0,2), UXB*: Rohgroesse < 10 -> 0,6, sonst 0,1. strip_low(): Unterwasser-
   Grundplatten der Werften (UEB0x03, URB0x03) und versteckte Teile unter Luecken entfernt. Engine: id[5] B/C -> "<Fraktion> - Buildings/
   Civilian" (groupRank 20+), Hull Forge SupCom-Unterreiter "Units | Buildings" in der HULLS-Kopfzeile, Gebaeude NICHT im Fleet-Designer.
 - Hull Forge: Knopf "Centre" oben rechts in der Ansicht (centerDef), darunter "Animate".
 - Animation A+B (2ff15a2): Part.parent/pivot (Teil-Raum)/motion (Leg, Spin, Bob, Pump, Sway; Achse, Wann, Staerke, Tempo, Phase)/keys[3];
   Def.poseCount/poseSeconds (Fahren-Schleife nach Weg, Stehen-Schleife, Feuern einmal je Schuss); Mount.part ("mountParts"). Spiel:
   component.cpp modCompAnimCtx je Einheit, Ebenen und Waffenplaetze folgen dem Teil. Hull Forge: ANIMATE-Fenster (Pivot Bottom/Middle/Top/
   Move, Hangs on Pick/None, Bausteine, Posen +/-/Edit pose, Play Move/Stand/Fire), Skelett-Linien in der Ansicht. Spiegeln: Gegentakt.
   C (SupCom-Skelette zerlegen + .sca) spaeter. Vorschau im Hauptmenue-Einheiten-Designer noch ohne Animation.
 - Schneiden (255f3b8): Part.cut (aus/Laenge/Breite/flach, beliebiger Winkel, Lage, Seite), Schnittflaeche geschlossen (Deckel je Schleife),
   gebacken als compcut_*; Shape-Fenster: Cut-Zeilen. Joinen wie Blender (255f3b8): Shift/Strg-Klick Mehrfachwahl, Strg+J verbindet
   (Part.group, Leiter = kleinste Nummer, Animation folgt dem Leiter), P trennt; Verschieben/Drehen/Kopieren/Spiegeln/Loeschen als Gruppe.

## 27.11. 22:05 Wuensche (Engine master 8ef305a / viertel f872c40 gepusht 22:48, CI laeuft; installiert: 2ff15a2/cc1e472 + Paket 275)
 - Wracks schieben (8ef305a): Rad/Kette/Halbkette/Luftkissen (auch Combots/Mechs = Rad in der Wegfindung) duerfen auf Wrack-Kacheln
   (fpathBaseBlockingTile + modwreck::pushableTile, nur Oberflaeche), Infanterie/Cyborgs nicht. modwreck::pushTick: fahrendes Fahrzeug
   (>= 16, hoechstens 70 Grad neben der Fahrtrichtung, Abstand Radius + 44) schiebt das Wrack 1 Kachel zur Seite (Wrack-Seite, andere Seite,
   schraeg vorn, vorn); ohne Platz plattgefahren (clearWreck). Sperr-Zaehler je Kachel. Rutschen 0,55 s (pose). Shuffle bleibt AUS.
 - Boden beschiessen (8ef305a): modgroundfire::drawOverlay - rotes Fadenkreuz flach auf dem Gelaende (Vorschau + befohlene Ziele der
   gewaehlten Einheiten/Tuerme), roter Streukreis nur fuer Fahrzeuge/TEL und Splash-Waffen (radius + Flaechen-/Brandschaden).
 - Reichweite Verteidigung: alle Reichweiten sind global x0,5 (wz_scale --range-factor 0.5), Scav-Bunker 496 = Projekt-HMG-Bunker.
   Neu defrange.py (nach loadfix.py): DEFENSE/FORTRESS mit Direktfeuer x1,5 (= 75 % Vanilla), Kopien <Waffe>-Def fuer geteilte Waffen,
   Sensor-Kopien DefaultSensor1Mk1-Def/BaBaSensor-Def x1,5. Artillerie unveraendert. Nutzer: "x2" waere volle Vanilla-Reichweite.
 - (23:09) "Load"-Knopf neben Save gebaut und auf Wunsch sofort verworfen (Prev/Next genuegen) - nicht eingecheckt.
 - (23:22) Verteidigungslinie (33eb109 lokal): Streifen hw 7 (statt 11), Querstriche in festen Weltabstaenden (TILE_UNITS/2) entlang
   smoothWorld - gleich viele auf jeder Zoomstufe, Laenge hw*4,8, Breite hw*0,42; screenSide() entfernt.
 - (23:19) Wunsch Dragoon-Animation + aufploppende Animations-Liste: VORHER ZEIGEN. Vorschau-Film (scratchpad dragoon/render.py, echte
   Teile + page-14) und 2 Entwuerfe (Knopf "Anim list" unter "Animate", Reiter "On this hull" / "Library") geschickt - WARTET auf OK.
   Dragoon-Satz: Oberarme Pivot (0,11,23.5) heben (16 Grad) + Seitenarme schwingen (10), Unterschenkel haengen am Arm, Knie-Pendel
   (vorn/hinten 30, Seite 20), 4 Posen, Paare vorn/hinten <-> links/rechts, Rumpf federt; Stehen: Rumpf atmet; Feuern: Rueckstoss.
   ANIMATE-Fenster bleibt wie es ist ("Bitte so lassen").
 - (23:38) "SUPER, auf jeden Fall speichern" + zweite Gangart wie der Monkeylord (beide Teile jedes Beins: Knie hoch, Unterschenkel klappt
   ein und greift vor; Rumpf taucht/schaukelt/dreht) - Vorschau geschickt. Dragoon-Datei (userdata/composites) mit der Lauf-Animation
   nach Spielende ueberschrieben. Animations-Liste gebaut (5df025d): modanimlib (Beine suchen: Fuesse = Teile im untersten 15 %-Band,
   Oberschenkel = naechstes Teil am oberen Fussende, Gruppen reihum abwechselnd; Gangarten Dragoon/Monkeylord/Crawler, Einzel-Animationen,
   eigene Saetze userdata/animsets), Hull Forge Knopf "Anim list" (Reiter On this hull / Library, Undo, Move/Stand/Fire).
   Installiert: 8ef305a/f872c40 (28.11. ~00:05). CI fuer 5df025d/3794038 laeuft.
 - (23:58) Texturzuweisung "From hull..." sah falsch aus (Python schwarz/rot): Ursache - alle WZ-Rumpfe auf page-14, die Teamfarben-Flaechen
   sind roh dunkel, der Helligkeits-Angleich nahm also dunkle Toene + rote/gelbe Lichter. Loesung (ec205ed): UV-Uebertragung (transferUV in
   modcompbody.cpp): beide Modelle auf ihren Umriss normiert, je Flaeche die passende Flaeche des anderen Rumpfes (Ort + Richtung), Ecken auf
   derselben Texturinsel; Seite/TCMASK/Normalen/Glanz des anderen Rumpfes. Umfaerben (recoloredPage, modtex_*.png) entfernt. Vorschau-Bild
   (scratchpad dragoon/uvtransfer.py) geschickt. Alte modtex_*.png im Benutzerordner texpages sind jetzt unbenutzt.
   CI: 5df025d/3794038 abgebrochen (ueberholt); ec205ed/56ecd60 am 28.11. ~00:45 installiert (Viertel zuerst). Platte war voll -
   /tmp/out_s, alte Pakete und Vorschau-Bilder geloescht.
 - (01:17) Frage: Animationen als Antrieb im Unit Designer. Vorschlag geschickt (unsichtbarer Antrieb "Own Legs" nur fuer Rumpfe mit
   Lauf-Animation, vorausgewaehlt, Werte wie Mech-Beine, Rumpf mit den Fuessen auf dem Boden, Vorschau-Knoepfe Move/Stand/Fire im
   Designer) - WARTET auf OK, noch nichts gebaut.
 - (02:00) Waffenplatz-Marker (znullturret.pie) unten offen -> nullturret.py (bu2.sh nach forgeicons.py): Boden aus 4 Dreiecken.
   Paket 276 = 275 + diese Datei (zip-Update), 02:05 in beiden Benutzerordnern installiert.
