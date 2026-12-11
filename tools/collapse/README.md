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
- `planets_aaa_gen.py` + `planetgen.c` – Planeten im Weltraum (`modtex/space-*`): Gasriesen als Stroemungs-Simulation (Jets, Wirbel wie der
  Grosse Rote Fleck, Wirbelrauschen; Rueckwaerts-Karte statt Farbverschiebung -> scharfe Filamente), Saturn mit Polsechseck, Mars/Mond
  mit Hoehenfeld im Alpha (Krater nach Potenzgesetz, Vulkane, Grabenbruch, Maria, Strahlenkrater), Sonne mit Granulation, Ringe mit
  feinem Radialprofil, einseitiger Atmosphaeren-Schein; Licht dazu in `shaders/mod_planet.glsl`; ~3 Minuten (gcc mit OpenMP)
- `cable_sounds.py` – synthetisierte Sci-Fi-Klaenge: Anheben, Anklappen mit Funken, Abspringen (`audio/mod/modcable_*.ogg`)

Benoetigt: Python 3, numpy, scipy, Pillow, ffmpeg (libvorbis).
