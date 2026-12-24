#!/bin/sh
# Creates a7zlinux-linux-ARCH.tgz from the .deb package, so both have the same programs.
#   make-tgz.sh FILE.deb OUTPUT_FOLDER

set -eu
deb=$1
out=$(cd "$2" && pwd)
here=$(cd "$(dirname "$0")" && pwd)

version=$(dpkg-deb -f "$deb" Version)
case $(dpkg-deb -f "$deb" Architecture) in
  amd64) arch=x86_64 ;;
  arm64) arch=aarch64 ;;
  *) echo "Unknown architecture" >&2; exit 1 ;;
esac

tmp=$(mktemp -d)
dir=$tmp/a7zlinux-$version
mkdir "$dir"
dpkg-deb -x "$deb" "$tmp/deb"
mv "$tmp/deb/usr" "$dir/files"
install -m 755 "$here/install.sh" "$dir/install.sh"
install -m 755 "$here/uninstall.sh" "$dir/files/lib/a7zlinux/uninstall.sh"

tar -C "$tmp" --owner=0 --group=0 --numeric-owner --sort=name \
  -czf "$out/a7zlinux-linux-$arch.tgz" "a7zlinux-$version"
