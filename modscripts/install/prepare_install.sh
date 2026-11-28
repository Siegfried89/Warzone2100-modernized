#!/bin/bash
# prepare_install.sh: holt den neuesten Windows-Build aus dem Zweig winbuild, entpackt ihn und legt nur GEAENDERTE Dateien
# (gegenueber installed_manifest.txt) nach /mnt/user-data/outputs/wzinstall; schreibt Commit-Listen (klein: stagedPath, gross: SendUserFile)
set -e
R=/home/claude/warzone2100-modernized; I=/home/claude/w/install; D=/tmp/claude-0/wzbuild
mkdir -p $D; find $D -mindepth 1 -delete
git -C $R fetch -q origin +winbuild:refs/remotes/origin/winbuild
git -C $R archive refs/remotes/origin/winbuild | tar -x -C $D
cd $D; name=$(cat ARCHIVE_NAME); cat archive.zip.part_* > "$name"; sha256sum -c SHA256SUMS
echo "Build-Commit: $(cat COMMIT)"
mkdir -p x; unzip -q -o "$name" -d x
(cd x && find . -type f -exec sha256sum {} \; | sed 's#  \./#  #' | sort -k2) > new_manifest.txt
O=/mnt/user-data/outputs/wzinstall; mkdir -p $O; find $O -mindepth 1 -delete
OLDMAN="$I/installed_manifest.txt"; [ "${FULL:-0}" = "1" ] && OLDMAN=/dev/null
python3 - "$OLDMAN" new_manifest.txt "$D/x" "$O" <<'P'
import sys, os, shutil, json
old = {l.split()[1]: l.split()[0] for l in open(sys.argv[1]) if l.strip()}
new = {l.split(None,1)[1].strip(): l.split()[0] for l in open(sys.argv[2]) if l.strip()}
src, out = sys.argv[3], sys.argv[4]
changed = [f for f, h in new.items() if old.get(f) != h]
gone = [f for f in old if f not in new]
small, big = [], []
for f in changed:
    p = os.path.join(src, f); os.makedirs(os.path.dirname(os.path.join(out, f)), exist_ok=True); shutil.copy(p, os.path.join(out, f))
    (big if os.path.getsize(p) > 24_200_000 else small).append(f)
ROOT = os.environ.get("WZ_ROOT", "C:\\WZ-Mod work\\Warzone modernized\\Spiel\\")   # neue Ordnerstruktur (16.11.)
dev = lambda f: ROOT + f.replace("/", "\\")
for i in range(0, len(small), 50):
    json.dump([{"devicePath": dev(f), "stagedPath": out + "/" + f} for f in small[i:i+50]], open("/tmp/claude-0/wzbuild/batch%d.json" % (i // 50), "w"))
json.dump(big, open("/tmp/claude-0/wzbuild/big.json", "w"))
print("geaendert:", len(changed), "klein:", len(small), "gross:", big, "entfallen:", gone)
P
