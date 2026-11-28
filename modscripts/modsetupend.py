"""modsetupend.py OUT - letzter Schritt fuer script/modsetup.js (nach allen Skripten, die dort Freischaltungen einhaengen; vor clean.py):
 1. Doppelte Freischaltungen loeschen: jede unbedingte makeComponentAvailable/enableStructure/enableResearch-Anweisung steht in
    modSetupPlayer nur noch einmal (vorher z. B. tracked01-Scav dreimal, BabaHeavyMG viermal).
 2. Sperre gegen die Fehlerart "Abrissbirne" (26.11. 22:19): enableComponent stuft ein Teil auf "nur erforschbar" zurueck - steht es
    in modSetupPlayer, bricht der Bau ab (Freischaltungen nur mit makeComponentAvailable).
 3. (Wunsch 26.11. 22:19 "keine Abrissbirne ... auch keinen Bohrer") die Freischaltungen laufen auch beim LADEN eines Spielstands
    (vorher nur beim Spielstart - alte Spielstaende blieben ohne neue Teile):
      Kampagne: script/rules.js eventGameLoaded,  Gefecht: multiplay/script/rules/events/gameloaded.js eventGameLoaded (alle Spieler).
modsetupend.py OUT"""
import sys, os, re, shutil

OUT = sys.argv[1]
M = os.path.join(OUT, "script", "modsetup.js")
R = os.path.join(OUT, "script", "rules.js")
G = os.path.join(OUT, "multiplay", "script", "rules", "events", "gameloaded.js")
GSRC = "/tmp/claude-0/cmp/mp/multiplay/script/rules/events/gameloaded.js"

js = open(M, encoding="utf-8").read()
a = js.index("function modSetupPlayer(P)\n{\n") + len("function modSetupPlayer(P)\n{\n")
b = js.index("\n}\n", a)
lines = js[a:b].split("\n")

bad = [l.strip() for l in lines if re.search(r"\benableComponent\(", l)]
if bad:
    print("modsetupend: FEHLER - enableComponent in modSetupPlayer (stuft Teile auf 'nur erforschbar' zurueck):")
    for l in bad: print("   ", l[:160])
    sys.exit(1)

LINE = re.compile(r'^\ttry \{ ((?:(?:makeComponentAvailable|enableStructure|enableResearch)\("[^"]+", P\); )+)\} catch \(e\) \{\}(.*)$')
CALL = re.compile(r'(makeComponentAvailable|enableStructure|enableResearch)\("([^"]+)", P\);')
seen, out, dropped = set(), [], 0
for l in lines:
    m = LINE.match(l)
    if not m:
        out.append(l)
        continue
    keep = []
    for fn, name in CALL.findall(m.group(1)):
        if (fn, name) in seen:
            dropped += 1
            continue
        seen.add((fn, name))
        keep.append('%s("%s", P);' % (fn, name))
    if keep:
        out.append("\ttry { " + " ".join(keep) + " } catch (e) {}" + m.group(2))
js = js[:a] + "\n".join(out) + js[b:]
open(M, "w", encoding="utf-8").write(js)
print("modsetupend: %d doppelte Freischaltungen geloescht, %d Zeilen in modSetupPlayer" % (dropped, len(out)))

hook = "function eventGameLoaded()\n{\n"
r = open(R, encoding="utf-8").read()
if "modSetupPlayer(selectedPlayer);   // MOD (26.11.)" not in r:
    assert hook in r, "eventGameLoaded in rules.js nicht gefunden"
    r = r.replace(hook, hook + "\tmodSetupPlayer(selectedPlayer);   // MOD (26.11.): Mod-Freischaltungen auch beim Laden eines Spielstands\n", 1)
    open(R, "w", encoding="utf-8").write(r)
if not os.path.exists(G):
    os.makedirs(os.path.dirname(G), exist_ok=True)
    shutil.copyfile(GSRC, G)
g = open(G, encoding="utf-8").read()
if "modSetupPlayer(p)" not in g:
    assert hook in g, "eventGameLoaded in gameloaded.js nicht gefunden"
    g = g.replace(hook, hook + "\tfor (let p = 0; p < maxPlayers; ++p) { modSetupPlayer(p); }   // MOD (26.11.): Mod-Freischaltungen auch beim Laden\n", 1)
    open(G, "w", encoding="utf-8").write(g)
print("modsetupend: Freischaltungen laufen auch beim Laden (Kampagne + Gefecht)")
