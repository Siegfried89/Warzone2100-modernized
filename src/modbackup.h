#pragma once
// MOD (Wunsch 04.12. 14:19 "Sicherheitsabfrage zum Loeschen ... automatische Backup-Sicherungsfunktion fuer Flotten und Designs"):
// automatische Sicherungen der eigenen Dateien (Flotten, gespeicherte Entwuerfe, Hull-Forge-Rumpfe). Vor JEDEM Ueberschreiben wird die
// bisherige Fassung nach userdata/backups/<Bereich>/<Name>@JJJJ-MM-TT_hh-mm-ss.json kopiert; je Datei bleiben die 40 neuesten.
// Wiederherstellen sichert zuerst den aktuellen Stand (auch das ist rueckgaengig zu machen).
#include <string>
#include <vector>

namespace modbackup
{
struct Entry
{
	std::string file;     // PhysFS-Pfad der Sicherung
	std::string label;    // "04.12.2026 14:31:05"
	std::string stem;     // Name der gesicherten Datei ohne Endung (z.B. "fleets" oder der Rumpf)
};

/// bisherige Fassung von 'path' sichern (nichts, wenn es die Datei noch nicht gibt oder sie gleich der letzten Sicherung ist)
void snapshot(const std::string &path, const char *area);
/// Sicherungen einer Datei, die neueste zuerst
std::vector<Entry> list(const std::string &path, const char *area);
/// alle Sicherungen eines Bereichs (z.B. "hulls"), die neueste zuerst
std::vector<Entry> listAll(const char *area);
/// jetzt als "04.12.2026 14:31"
std::string nowLabel();
/// Sicherung zurueckspielen (der aktuelle Stand wird vorher selbst gesichert)
bool restore(const Entry &e, const std::string &path, const char *area);
}
