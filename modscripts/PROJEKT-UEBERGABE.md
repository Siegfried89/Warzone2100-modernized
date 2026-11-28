# Projekt-Übergabe: Warzone-2100-ScavMod (Metal-Fatigue-/Scavenger-Umbau)

Diese Datei ist für jede **neue** Claude-Sitzung gedacht (neuer Chat oder Claude Code). Sie fasst zusammen, was eine neue
Sitzung wissen muss, um nahtlos weiterzumachen. Stand: 16.11.2026.

## 1. Wer, was, wie
- Nutzer: kein Programmierer. Antworten auf **Deutsch, „für Dummies“**, mit **genauen Pfaden**. Er ändert nie selbst Konfig-Dateien –
  alles wird fertig eingebaut geliefert. Arbeitsweise: **vollautomatisch durcharbeiten**, Rückfragen sammeln und **erst am Ende** stellen
  (Liste: `FRAGEN-am-Ende.md`), zwischendurch kurz zeigen, was offen ist und was kommt.
- Grundregel (14.11.): Spiel und Regeln sind **überall gleich** (Skirmish = Kampagne, keine Unterscheidung nach Modus/Mission/Karte).
  Mod-Daten an **einem** Einstiegspunkt (`script/modsetup.js`, erzeugt von `modsetup.py`).
- „Genau wie in MF“ heißt: Metal-Fatigue-Mechanik 1:1 nachbauen, aber im WZ-Kontext; nichts doppelt, was es in WZ schon gibt.
- Alle Mod-Änderungen gelten auch in der Kampagne. Kampagne wird als Scavengers gespielt (Mission 1 fertig, weitere Missionen später).

## 2. Wo liegt was
| Was | Wo |
|---|---|
| Engine-Quellcode (C++) | GitHub `Siegfried89/Warzone2100-modernized`, Branch `master` (lokal: `/home/claude/warzone2100-modernized`) |
| Engine-Build | GitHub Actions bei jedem Push; Windows-Job „Windows / x64 [LLVM_MINGW]“ liefert das Archiv (ca. 40–70 Min.) |
| Mod-Quellen (Python-Bauskripte, Modelle, Texturen) | **nur** im Arbeitsbereich `/home/claude/w` + tägliches Backup (`backup_taeglich/…/mod-quellen-*.tar.gz`) – NICHT bei GitHub |
| Mod-Paket bauen | `bash /home/claude/w/pack.sh NAME` → `out_u/` → Zip; Auslieferung als **eine** Datei `ScavMod.wz` (die „_stumm“-Variante: MF-Waffensounds aus) |
| Rohdaten | MF-Dateien (TBD) unter `/tmp/claude-0/tbd/TBD`, MF-Exe `/home/claude/exe/mf.exe`, WZ-Basisdaten `/tmp/claude-0/cmp/{base,mp}`, Fremd-Mods `/tmp/claude-0/mods` (alles im Backup enthalten) |
| Pläne/Analysen | `PLAN-offen.md` (Gesamtliste, Abschnitte A–AH), `FRAGEN-am-Ende.md`, `MF-Analyse.md`, `MF-Werte.csv`, `ENTSCHEIDUNGEN-13-11.md`, `WUNSCHLISTE-14-11-1650-roh.txt` |

## 3. Auf dem PC des Nutzers (Windows, Gerät „desktop-dd6c0vd“, über die Desktop-App verbunden)
- Spiel: `C:\WZ-Mod work\Engine Test\` (entpacktes Windows-Archiv unseres Builds), **Portable-Modus** über die leere Datei
  `bin\.portable` → Einstellungen, Mods, Logs, Spielstände liegen in `C:\WZ-Mod work\Engine Test\Warzone 2100 master\`.
- Mod: `…\Engine Test\Warzone 2100 master\mods\autoload\ScavMod.wz`, Karten: `…\Warzone 2100 master\maps\`.
- Backups zum Platzieren: `C:\WZ-Mod work\Mod-Backup\<Datum>\` (fertige .wz).
- `C:\WZ-Mod work\artwork`, `base`, `mp` = alte Arbeitsordner des Nutzers – nur nach seiner Zustimmung anfassen.
- Nie Dateien austauschen, während das Spiel läuft (neuestes Log in `…\logs\` prüfen).
- Große Dateien: `SendUserFile` → `device_commit_files` mit `fileUuid` (67 MB geht); `stagedPath` nur für kleine Dateien.
- Löschen auf dem PC kann Claude ohne Konsole nicht – genaue Liste geben, Nutzer löscht selbst.

## 4. Technik-Merkzettel Engine
- Deterministische Simulation; Mod-Ticks in `loop.cpp` (modoil, modwreck, modammo, modparts, modbuild, modinvade, modlava, modgroundfire,
  modradio, modvoice, modsalvage, modgrid, modlayer). Anzeige-Code nutzt graphicsTime/rand().
- Ebenen: drei getrennte Karten (Untergrund 0 / Oberfläche 1 / Orbit 2), `modlayermap::{Scope, setView, bring, …}`, nur eine liegt in
  `gameWorld.map`; Objekte anderer Ebenen werden per `modlayer::hiddenInView()` ausgeblendet.
- Orbit-Inseln: originale MF-Inselformen und -Kacheln (`mf/islands.txt`, `texpages/modisland-*`, Kachel 256 = Leere/Boden,
  257.. = Inselkacheln). **Offen:** frei schwebende Darstellung wie MF (keine Rampe zum Boden).
- Syntaxprüfung ohne vollen Build: `/home/claude/syn3.sh src/DATEI.cpp` (nutzt die echte glm-Version der CI).
  Achtung: `glm::rotate(winkel, achse)` ohne Matrix braucht `GLM_ENABLE_EXPERIMENTAL` + `<glm/gtx/transform.hpp>`.
- Commit-Nachrichten enden mit den Co-Authored-By-/Claude-Session-Zeilen.

## 5. Offene Hauptpunkte (Details in PLAN-offen.md, Abschnitt AH)
1. Orbit-Inseln frei schwebend wie MF (originale Formen/Texturen, verschwommener Boden tief darunter).
2. „Nichts anklickbar“ prüfen (vermutlich andere Ebene angezeigt; Diagnose + Hinweis einbauen).
3. Artillerie-Modus-Knopf (Wunsch 21; Icons fertig in `data/base/images/intfac/image_ord_arty*.png`, Verdrahtung geplant).
4. Rest der Wunschliste 14.11. 16:50: Ambient-Audio-Schichten, 2. MG-Animation + Splash, Transporter-Fluganimationen, Transport-System
   (SupCom-Laden/Entladen, Beacons, Flugkontrollturm, Dauerschleife), Schlachtfeld-Autonomie, „Frei malen“-UI, Neuropa-Textur (Bild vom
   Nutzer), Combot-Kämpfe prüfen, Wüsten-Klippenring, Specular Maps, „Bergen“, Performance/Ladezeit, Zwischensequenz.
