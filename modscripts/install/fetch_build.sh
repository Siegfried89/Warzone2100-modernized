#!/bin/bash
# fetch_build.sh: holt den Windows-x64-Build aus dem Git-Zweig winbuild, setzt ihn zusammen, prueft und entpackt ihn nach /tmp/claude-0/wzbuild/x
set -e
R=/home/claude/warzone2100-modernized
D=/tmp/claude-0/wzbuild
rm -rf $D && mkdir -p $D && cd $D
git -C $R fetch -q origin winbuild:refs/remotes/origin/winbuild --force
git -C $R archive refs/remotes/origin/winbuild | tar -x -C $D
name=$(cat ARCHIVE_NAME)
cat archive.zip.part_* > "$name"
sha256sum -c SHA256SUMS
echo "Commit: $(cat COMMIT)"
mkdir -p x && cd x && unzip -q "../$name"
find . -type f | wc -l
du -sh .
