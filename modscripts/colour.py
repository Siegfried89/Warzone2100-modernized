"""Kopiert die Vanilla-Regeldateien rules.js (Kampagne) und gameinit.js (Gefecht) in den Mod und setzt in eventGameInit einen Anker,
an dem spaetere Skripte ihre Freischaltungen einhaengen (modsetup.py sammelt sie und entfernt den Anker). Frueher stand hier eine feste
Spielerfarbe 1 - geloescht (26.11.): die Farbe kommt aus dem Hauptmenue.   colour.py OUT"""
import os, sys
OUT = sys.argv[1]
def patch(src, dst, anchor, add):
    t = open(src, encoding="utf-8").read(); assert anchor in t, anchor
    t = t.replace(anchor, anchor + add, 1); os.makedirs(os.path.dirname(dst), exist_ok=True); open(dst, "w", encoding="utf-8").write(t)
ADD = "\n\t// MOD-ANKER (Einhaengepunkt fuer Mod-Freischaltungen, modsetup.py entfernt ihn)\n"
patch("/tmp/claude-0/cmp/base/script/rules.js", os.path.join(OUT, "script", "rules.js"), "function eventGameInit()\n{", ADD)
patch("/tmp/claude-0/cmp/mp/multiplay/script/rules/events/gameinit.js", os.path.join(OUT, "multiplay", "script", "rules", "events", "gameinit.js"), "function eventGameInit()\n{", ADD)
print("Regeldateien kopiert, Anker gesetzt")
