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
- `cable_sounds.py` – synthetisierte Sci-Fi-Klaenge: Anheben, Anklappen mit Funken, Abspringen (`audio/mod/modcable_*.ogg`)

Benoetigt: Python 3, numpy, scipy, Pillow, ffmpeg (libvorbis).
