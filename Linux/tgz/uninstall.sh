#!/bin/sh
# Removes A7zLinux that was installed from .tgz package.
# It removes only the files from installed-files.txt, and then empty folders.
# The settings in ~/.config/7-Zip are not removed.

set -eu
lib=$(cd "$(dirname "$0")" && pwd)
prefix=${lib%/lib/a7zlinux}
list=$lib/installed-files.txt

update_caches()
{
  if command -v update-desktop-database > /dev/null && [ -d "$prefix/share/applications" ]; then
    update-desktop-database -q "$prefix/share/applications" || true
  fi
  if command -v update-mime-database > /dev/null && [ -d "$prefix/share/mime/packages" ]; then
    update-mime-database "$prefix/share/mime" || true
  fi
  if command -v gtk-update-icon-cache > /dev/null && [ -e "$prefix/share/icons/hicolor/index.theme" ]; then
    gtk-update-icon-cache -q -f "$prefix/share/icons/hicolor" || true
  fi
}

if [ "${1:-}" = --update-caches ]; then
  update_caches
  exit 0
fi

if [ ! -f "$list" ] || [ "$prefix" = "$lib" ] || [ -z "$prefix" ]; then
  echo "A7zLinux is not installed here: $lib" >&2
  exit 1
fi
if [ ! -w "$lib" ]; then
  echo "Run it with sudo: sudo $lib/uninstall.sh" >&2
  exit 1
fi

files=$(cat "$list")
echo "$files" | while IFS= read -r f; do
  rm -f "${prefix:?}/${f:?}"
done
update_caches
echo "$files" | while IFS= read -r f; do
  d=$(dirname "$f")
  while [ "$d" != . ]; do
    rmdir "${prefix:?}/${d:?}" 2> /dev/null || break
    d=$(dirname "$d")
  done
done

[ "${1:-}" = --quiet ] || echo "A7zLinux is removed from $prefix"
