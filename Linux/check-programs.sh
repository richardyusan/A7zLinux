#!/bin/sh
# Checks the installed programs. It needs X server, for example: xvfb-run -a check-programs.sh

set -eu
cd "$(mktemp -d)"
seq 100000 > file.txt

timeout 60 7zG a test.7z file.txt
timeout 60 7zG x test.7z -oout
cmp file.txt out/file.txt
echo "OK: archive was created and extracted"

7zFM test.7z &
pid=$!
n=0
until xwininfo -root -tree | grep -F test.7z; do
  n=$((n + 1))
  [ $n -lt 30 ] || { echo "ERROR: no window of 7zFM"; xwininfo -root -tree; exit 1; }
  sleep 1
done
kill -0 $pid
kill $pid
echo "OK: 7-Zip File Manager opened the archive"
