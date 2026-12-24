#!/bin/sh
# Installs a7zlinux from APT repository, as README says, and checks the programs.
# Run it as root in a clean container of Ubuntu or Debian.
#   test-install.sh [REPOSITORY_URL]

set -eu
url=${1:-https://github.com/richardyusan/a7zlinux/releases/latest/download/}
export DEBIAN_FRONTEND=noninteractive

apt-get update -qq
apt-get install -y -qq wget ca-certificates xvfb xauth x11-utils > /dev/null

install -d -m 0755 /etc/apt/keyrings
case $url in
  file:*) cp "${url#file:}a7zlinux.asc" /etc/apt/keyrings/a7zlinux.asc ;;
  *) wget -nv -O /etc/apt/keyrings/a7zlinux.asc "${url}a7zlinux.asc" ;;
esac
chmod 644 /etc/apt/keyrings/a7zlinux.asc
cat > /etc/apt/sources.list.d/a7zlinux.sources << EOF
Types: deb
URIs: $url
Suites: ./
Signed-By: /etc/apt/keyrings/a7zlinux.asc
EOF

apt-get update -qq -o APT::Update::Error-Mode=any
apt-get install -y -qq a7zlinux > /dev/null
apt-cache policy a7zlinux
# the package must be from the repository
apt-cache policy a7zlinux | grep -F "${url%/}" > /dev/null

cat > /tmp/a7zlinux-check.sh << 'EOF'
set -eu
cd "$(mktemp -d)"
cp /usr/share/common-licenses/GPL-3 file.txt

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
EOF
xvfb-run -a sh /tmp/a7zlinux-check.sh

apt-get remove -y -qq a7zlinux > /dev/null
[ ! -e /usr/bin/7zFM ]
echo "OK: removed"
