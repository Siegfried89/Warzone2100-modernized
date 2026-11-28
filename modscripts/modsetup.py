#!/usr/bin/env python3
"""modsetup.py OUT  --  EINE gemeinsame Einstiegsdatei fuer ALLE Spielmodi (Kampagne, Gefecht, Mehrspieler).

Regel des Nutzers (14.11.): Der Mod darf NICHT missions-/kartengebunden sein. Daten und Regeln gelten fuer alle
Spielmodi gemeinsam, liegen an EINER Stelle und werden an EINEM Punkt abgerufen - nicht verschachtelt in Karten
oder Missionen.

Bis jetzt haben ~17 Patch-Skripte (availfix, mfparts, mfflier, ...) dieselben Zeilen getrennt in
 - script/rules.js                                   (Kampagne, selectedPlayer)  und
 - multiplay/script/rules/events/gameinit.js         (Gefecht, playnum)
eingehaengt, dazu hing die Stadt-/Wueste-Logik nur im Gefechts-Skript.

Dieses Skript laeuft ganz am Ende der Pipeline (vor clean.py) und
 1. sammelt alle eingehaengten Spieler-Einstellungen aus BEIDEN Dateien,
 2. schreibt sie genau einmal nach  script/modsetup.js  als  modSetupPlayer(P)  (+ Karten-Inhalte in modSetupWorld()),
 3. verlegt den Stadt-/Wueste-Block (bisher nur im Gefechts-Skript) ebenfalls dorthin,
 4. ersetzt in beiden Originaldateien alles durch je einen Aufruf.
Neue Mod-Daten kommen ab jetzt NUR noch in modsetup.js (oder in die dort eingebundenen Bibliotheken)."""
import os, re, sys

OUT = sys.argv[1] if len(sys.argv) > 1 else "out_u"
G = os.path.join(OUT, "multiplay", "script", "rules", "events", "gameinit.js")
R = os.path.join(OUT, "script", "rules.js")
M = os.path.join(OUT, "script", "modsetup.js")

g = open(G, encoding="utf-8").read()
r = open(R, encoding="utf-8").read()
if "modSetupPlayer(" in g or "modSetupPlayer(" in r:
    print("modsetup: schon umgestellt - nichts zu tun")
    sys.exit(0)

PLAYER_CALL = re.compile(r"\b(makeComponentAvailable|enableComponent|enableStructure|var _m[fw]=)")


def split_lines(text):
    return text.split("\n")


def is_try_line(t):
    return t.startswith("try {") and t.endswith("catch (e) {}")


def collect(text, var):
    """liefert (Zeilen ohne die Spieler-Anweisungen, Liste der Anweisungen mit P statt var)."""
    kept, stm = [], []
    for line in split_lines(text):
        t = line.strip()
        if is_try_line(t) and re.search(r"\b%s\b" % var, t) and PLAYER_CALL.search(t):
            stm.append(re.sub(r"\b%s\b" % var, "P", t))
            continue
        if t == "// MFVAVAIL":
            continue
        kept.append(line)
    return kept, stm


# ----------------------------------------------------------------------------------- Gefecht
g_split = g.index("// ---- MOD:")                       # ab hier: Zivilisten + Wueste (nur Mod-Inhalt)
g_head, g_tail = g[:g_split], g[g_split:]
assert "function eventGameInit" in g_head and "function event" not in g_tail, "gameinit.js hat eine unerwartete Form"
g_lines, g_stm = collect(g_head, "playnum")
g_head = "\n".join(g_lines)

# Karten-Inhalte (bisher nur im Gefecht) -> modSetupWorld(); die feste Skript-Farbe entfaellt (26.11.: Farbe aus dem Hauptmenue)
colour_line = "\t// MOD-ANKER (Einhaengepunkt fuer Mod-Freischaltungen, modsetup.py entfernt ihn)\n"   # Anker aus colour.py
assert colour_line in g_head, "Anker im Gefechts-Skript nicht gefunden"
g_head = g_head.replace(colour_line, "", 1)
world_calls = "\ttry { cityLifeInit(); } catch (e) {}\n\ttry { wuesteInit(); } catch (e) {}\n"
assert world_calls in g_head, "cityLifeInit/wuesteInit nicht gefunden"
g_head = g_head.replace(world_calls, "\tmodSetupWorld();\n", 1)

anchor = "\t\tsetupBase(playnum);\n"
assert anchor in g_head
g_head = g_head.replace(anchor, anchor + "\t\tmodSetupPlayer(playnum);\n", 1)
# aufraeumen: leere Doppelzeilen, die durch das Entfernen entstanden sind
g_head = re.sub(r"\n{3,}", "\n\n", g_head)
g_head = g_head.replace("function eventGameInit()\n{\n\n", "function eventGameInit()\n{\n", 1)
g_head = re.sub(r"(setupComponents\(playnum\);)\n\n+(\t\t//From script/setup/setupbase\.js)", r"\1\n\n\2", g_head)
g_new = 'include("script/modsetup.js");   // MOD: gemeinsame Einstiegsdatei fuer alle Spielmodi (eine Stelle fuer alle Mod-Daten)\n\n' + g_head.rstrip("\n") + "\n"

# ----------------------------------------------------------------------------------- Kampagne
r_lines, r_stm = collect(r, "selectedPlayer")
r_new = "\n".join(r_lines)
assert colour_line in r_new, "Anker im Kampagnen-Skript nicht gefunden"
r_new = r_new.replace(colour_line, "", 1)
hook = "function eventGameInit()\n{\n"
assert hook in r_new
r_new = r_new.replace(hook, hook + "\tmodSetupPlayer(selectedPlayer);\n\tmodSetupWorld();\n", 1)
r_new = re.sub(r"\n{3,}", "\n\n", r_new)
inc = 'include("script/weather.js");'
assert inc in r_new
r_new = r_new.replace(inc, inc + '\ninclude("script/modsetup.js");   // MOD: gemeinsame Einstiegsdatei fuer alle Spielmodi', 1)

# ----------------------------------------------------------------------------------- Anweisungen vereinigen
def lst_key(s):
    m = re.match(r"try \{ var (_m[fw])=(\[.*?\]);", s)
    return (m.group(1), m.group(2)) if m else None


GATE_OLD = "var _lim=(getMultiTechLevel()<2);"
GATE_NEW = GATE_OLD   # eine Regel fuer jede Spielart (Technikstufe 1 = nur Basis-Teile, Rest durch Beute)
merged, seen_lists = [], {}
for s in g_stm + r_stm:
    k = lst_key(s)
    if k is not None:
        if k in seen_lists:                      # dieselbe Teileliste schon uebernommen (Gefechts-Fassung mit Stufen-Sperre gewinnt)
            continue
        seen_lists[k] = True
        if GATE_OLD in s:
            s = s.replace(GATE_OLD, GATE_NEW)
        else:
            print("modsetup: Hinweis - Liste %s ohne Stufen-Sperre (%d Zeichen)" % (k[0], len(k[1])))
    elif s in merged:
        continue
    merged.append(s)

only_r = [s for s in r_stm if lst_key(s) is None and s not in g_stm]
only_g = [s for s in g_stm if lst_key(s) is None and s not in r_stm]
print("modsetup: Gefecht %d, Kampagne %d, vereinigt %d Anweisungen" % (len(g_stm), len(r_stm), len(merged)))
if only_r: print("  nur Kampagne:", only_r)
if only_g: print("  nur Gefecht:", only_g)

# ----------------------------------------------------------------------------------- modsetup.js
tail = g_tail.replace('include("script/mfmission.js");\n', "", 1)
body = "\n".join("\t" + s for s in merged)
js = '''// =====================================================================================================
// modsetup.js  --  EINZIGER Einstiegspunkt fuer alle Mod-Daten und -Regeln, gueltig fuer ALLE Spielmodi.
//
// Eingebunden von der Kampagne (script/rules.js) UND vom Gefecht/Mehrspieler
// (multiplay/script/rules/events/gameinit.js).  Nichts davon liegt in Missions- oder Kartenordnern;
// nichts steht doppelt.  Neue Mod-Daten/-Regeln kommen NUR HIER her (oder in die hier eingebundenen Dateien).
//
//   modSetupPlayer(P)  - einmal je Spieler: Bauteile, Strukturen, Vorlagen freischalten
//   modSetupWorld()    - einmal je Spiel:  Karten-Inhalte (Stadtleben, Scav-Karte Wueste); die Spielerfarbe kommt aus dem Hauptmenue
// =====================================================================================================
include("script/mfmission.js");

function modSetupPlayer(P)
{
''' + body + '''
}

function modSetupWorld()
{
	try { cityLifeInit(); } catch (e) {}
	try { wuesteInit(); } catch (e) {}
}


''' + tail
open(M, "w", encoding="utf-8").write(js)
open(G, "w", encoding="utf-8").write(g_new)
open(R, "w", encoding="utf-8").write(r_new)
print("modsetup: geschrieben ->", M, "(%d Zeilen)" % js.count("\n"))
