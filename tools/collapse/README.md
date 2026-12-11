# Collapse Protocol: eigene Asset-Generatoren

Eigene Inhalte (frei nutzbar, keine Fremdassets). Aufruf ohne Argument schreibt ins Repository.

- `cable3d_gen.py` – Wellrohr-Segment des Ladekabels (`data/base/features/modcableseg.pie`) und seine Textur (`modtex/page-2921-*`)
- `cablering_gen.py` – AAA-Anschlussring (Knickschutz, Quetschhuelse, Raendel, Inbusschrauben, vergoldete Kontakte) mit
  Farb-, Normalen- und Glanzkarte 1024x1024 (`modtex/page-2922-*`) und Leuchtring
- `extparts_gen.py` – Anbauteile und Kosmetik fuer die Turm-Plaetze (Truppenabteil, Reaktivpanzerung, Ersatzteiltraeger, Kriegsstandarte,
  Banner, Nexus-Statue, Fluegel, Stacheln, Antennen): Geometrie mit Fasen/weichen Normalen, eigene UV-Inseln, eingebackene AO
  (Strahlen gegen Modell + Fahrzeugdach), Farb-/Normalen-/Glanz-/TC-/Leuchtkarte 2048x2048 (`modtex/page-2924-*`), ~8 Minuten
- `concrete_gen.py` – Betonboden unter Gebaeuden: 47 Kacheln (voller Beton + 46 Randformen) 256x256 mit Plattenfugen, Zuschlag,
  Haarrissen, Oelflecken, weichem Rand, Normalen- und Glanzkarte (`modtex/concrete/`), ersetzt die alten 128er aus dem Paket
- `voxrock_gen.py` – Felstextur des Blockvolumens (`modtex/page-2993-voxrock*`, gegrabene Tunnel; das Bild liegt 2 x 2-mal in der Seite, der
  Modell-Shader traegt es aus drei Richtungen nach der Weltlage auf)
- `planets_aaa_gen.py` + `planetgen.c` – Planeten im Weltraum (`modtex/space-*`): Gasriesen als Stroemungs-Simulation (Jets, Wirbel wie der
  Grosse Rote Fleck, Wirbelrauschen; Rueckwaerts-Karte statt Farbverschiebung -> scharfe Filamente), Saturn mit Polsechseck, Mars/Mond
  mit Hoehenfeld im Alpha (Krater nach Potenzgesetz, Vulkane, Grabenbruch, Maria, Strahlenkrater), Sonne mit Granulation, Ringe mit
  feinem Radialprofil, einseitiger Atmosphaeren-Schein, Erde (Kontinente mit Klimazonen, Meer-Maske + Stadtlichter im Alpha) mit eigener
  Wolkenhuelle (Tiefdruck-Spiralen, Tropen-Band, Sturmbahnen); Licht dazu in `shaders/mod_planet.glsl`; ~3 Minuten (gcc mit OpenMP)
- `spider_gen.py` – Spinnen-Laufwerke: sechsbeinig (Monkeylord-Art, Dreifuss-Gang) und achtbeinig amphibisch (Cybran-Schiff an Land,
  Viererschritt, eigene Schwimm-Haltung); jedes Beinglied eine Ebene mit ANIMOBJECT (inverse Kinematik, Gehen + Rennen je 32 Bilder),
  Cybran-Panzermetall, Teamfarbe, rote Lampen, eingebackene Verdeckung (`components/prop/modspider*`, `modtex/page-2988*`, `page-2989*`)
- `squarejet_gen.py` – quadratische Duesen-Gondeln (UEF-Art) als VTOL-Antrieb; die Engine setzt sie je Rumpf an dessen Seiten
  (`components/prop/modsqjet_m.pie`, `modtex/page-2990*`)
- `burrow_gen.py` – Bohrkopf des Grabepanzers (gerillter Chrom-Bohrkegel, Hartmetall-Schneiden, Lagerkragen, Hydraulik)
  (`components/prop/modburrowdrill.pie`, `modtex/page-2991*`)
- `anim_preview.py` – Schnellansicht fuer Modelle mit mehreren Ebenen und ANIMOBJECT (Bild waehlbar)
- `cable_sounds.py` – synthetisierte Sci-Fi-Klaenge: Anheben, Anklappen mit Funken, Abspringen (`audio/mod/modcable_*.ogg`)

Benoetigt: Python 3, numpy, scipy, Pillow, ffmpeg (libvorbis).
