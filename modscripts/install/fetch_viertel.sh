#!/bin/bash
# fetch_viertel.sh: holt die Viertel-Testversion (Zweig winbuild-viertel) und legt nur warzone2100.exe als
# /mnt/user-data/outputs/wzinstall_viertel/warzone2100_viertel.exe ab (Rest wie die normale Fassung)
set -e
R=/home/claude/warzone2100-modernized; D=/tmp/claude-0/wzbuild_v; O=/mnt/user-data/outputs/wzinstall_viertel
mkdir -p $D $O; find $D -mindepth 1 -delete; find $O -mindepth 1 -delete
git -C $R fetch -q origin +winbuild-viertel:refs/remotes/origin/winbuild-viertel
git -C $R archive refs/remotes/origin/winbuild-viertel | tar -x -C $D
cd $D; name=$(cat ARCHIVE_NAME); cat archive.zip.part_* > "$name"; sha256sum -c SHA256SUMS >/dev/null
echo "Viertel-Commit: $(cat COMMIT)"
unzip -q -o -j "$name" "*bin/warzone2100.exe" -d $D/x
cp $D/x/warzone2100.exe $O/warzone2100_viertel.exe; ls -la $O
rm -f "$name" archive.zip.part_*
