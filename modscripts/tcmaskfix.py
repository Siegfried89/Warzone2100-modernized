"""tcmaskfix.py OUT [--dry] -> (18.11., kuerzere Ladezeit/sauberes Log) Modelle mit Teamfarben-Kennung (TYPE-Bit 0x10000), deren
Textur-Seite keine _tcmask-Datei hat, verlieren die Kennung. Vorher suchte das Spiel bei jedem Kartenstart vergeblich nach der Maske
(Fehler + Assert im Log) und zeichnete das Modell ohnehin ohne Teamfarbe."""
import os, re, sys
OUT = sys.argv[1]
DRY = "--dry" in sys.argv
TP = os.path.join(OUT, "texpages")
have = {f.lower() for f in os.listdir(TP)} if os.path.isdir(TP) else set()


def has_mask(page):
    m = re.match(r"(page-(\d+))", page)
    if not m:
        # (28.11.) keine page-Textur und keine TCMASK-Zeile: das Spiel wuerde "<textur>.png.png" suchen (z.B. sc_uec1903)
        return False
    if int(m.group(2)) < 1000:   # nur eigene Mod-Seiten (ab 1000) - die Masken der Original-Seiten liegen in base.wz/mp.wz
        return True
    stem = m.group(1).lower() + "_tcmask"
    return any((stem + ext) in have for ext in (".png", ".ktx2"))


n = 0
names = []
for root, _, files in os.walk(OUT):
    for f in files:
        if not f.lower().endswith(".pie"):
            continue
        p = os.path.join(root, f)
        s = open(p, encoding="latin-1", newline="").read()
        mt = re.search(r"^TYPE\s+([0-9A-Fa-f]+)", s, re.M)
        tx = re.search(r"^TEXTURE\s+\d+\s+(\S+)", s, re.M)
        if not mt or not tx:
            continue
        t = int(mt.group(1), 16)
        if not (t & 0x10000):
            continue
        tm = re.search(r"^TCMASK\s+\d+\s+(\S+)", s, re.M)
        if tm:
            # (28.11.) eigene TCMASK-Zeile: Kennung nur behalten, wenn die Maske wirklich da ist
            stem = os.path.splitext(tm.group(1).lower())[0]
            if (not have) or any((stem + ext) in have for ext in (".png", ".ktx2")):
                continue
        elif has_mask(tx.group(1)):
            continue
        n += 1
        names.append(f)
        if not DRY:
            s = s[:mt.start(1)] + format(t & ~0x10000, "x") + s[mt.end(1):]
            open(p, "w", encoding="latin-1", newline="").write(s)
print("Teamfarben-Kennung ohne Maske %s: %d" % ("gefunden" if DRY else "entfernt", n), " ".join(sorted(names)[:40]))
