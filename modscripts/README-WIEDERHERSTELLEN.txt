BACKUP Combot-/Scavenger-Mod - Bau-Skripte, Stand 29.11.2026

Dieser Branch enthaelt NUR die eigenen Bau-Skripte (Python/Shell), Plaene (PLAN-offen.md, PROJEKT-UEBERGABE.md) und kleine
eigene Daten (Hilfsdateien der Installation, Artillerie-Plaetze, Haar-Geometrie). Alle eigenen Modelle des Mods (Mayday-Nachbauten,
Mech-Beine, Bunker, Mauern, Zelte, Kraene, Labore usw.) werden von diesen Skripten erzeugt - die Skripte SIND die Quelle der Modelle.

NICHT hier (urheberrechtlich fremd oder zu gross, liegt nur lokal beim Nutzer unter C:\WZ-Mod work\Mod-Backup\):
- Rodin-Modelle (rodin_*, hp_reserve, cache_rodinscav), Supreme-Commander-, Metal-Fatigue- und Mayday-Material,
  entpackte Spieldaten, Zwischenstaende und fertige Mod-Pakete.

Engine-Quelltext und Verlauf: GitHub Siegfried89/Warzone2100-modernized, Branches master und viertel.

Wiederherstellen (Linux):
  Ordner w/ aus dem lokalen Backup (moddata-...tar) auspacken, diese Skripte nach w/ kopieren,
  entpackte Spieldaten nach /tmp/claude-0/cmp legen, dann in w/:  bash bu2.sh  (baut out_u),
  danach Paket zippen (siehe pack_tail.sh im Arbeitsordner).
