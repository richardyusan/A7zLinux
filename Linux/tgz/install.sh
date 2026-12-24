#!/bin/sh
# Installs A7zLinux from .tgz package.
#   ./install.sh                  for the current user (~/.local)
#   sudo ./install.sh             for all users (/usr/local)
#   ./install.sh --prefix FOLDER  to another folder

set -eu
umask 022

prefix=
while [ $# -gt 0 ]; do
  case $1 in
    --prefix) [ $# -ge 2 ] || { echo "--prefix needs a folder" >&2; exit 2; }; prefix=$2; shift 2 ;;
    --prefix=*) prefix=${1#*=}; shift ;;
    -h|--help) sed -n '2,5s/^# \{0,1\}//p' "$0"; exit 0 ;;
    *) echo "Unknown option: $1" >&2; exit 2 ;;
  esac
done

if [ -z "$prefix" ]; then
  if [ "$(id -u)" = 0 ]; then prefix=/usr/local; else prefix=$HOME/.local; fi
fi
prefix=${prefix%/}
case $prefix in
  /usr) echo "/usr is for the packages of the system. Use /usr/local." >&2; exit 1 ;;
  *[!A-Za-z0-9_./+@-]*) echo "This folder name is not supported: $prefix" >&2; exit 1 ;;
  /*) ;;
  *) echo "The folder must be an absolute path: $prefix" >&2; exit 1 ;;
esac

files=$(cd "$(dirname "$0")" && pwd)/files
lib=$prefix/lib/a7zlinux

# ---------- check the system ----------

# the processor type is in the header of ELF file
case $(od -An -tu1 -j18 -N1 "$files/lib/a7zlinux/7zFM" | tr -d ' ') in
  62) arch=x86_64 ;;
  183) arch=aarch64 ;;
  *) arch=unknown ;;
esac
if [ "$(uname -m)" != "$arch" ]; then
  echo "This package is for $arch, but this computer is $(uname -m)." >&2
  exit 1
fi

missing=$(ldd "$files/lib/a7zlinux/7zFM" 2>&1 | grep 'not found' || true)
if [ -n "$missing" ]; then
  system=
  [ ! -r /etc/os-release ] || system=$(. /etc/os-release; echo "$ID ${ID_LIKE:-}")
  echo "A7zLinux needs Qt 6.2 or later and glibc 2.34 or later. Missing:" >&2
  echo "$missing" >&2
  echo >&2
  case " $system " in
    *" fedora "*|*" rhel "*)   echo "Run: sudo dnf install qt6-qtbase-gui qt6-qtsvg" >&2 ;;
    *" arch "*)                echo "Run: sudo pacman -S --needed qt6-base qt6-svg" >&2 ;;
    *suse*)                    echo "Run: sudo zypper install libQt6Widgets6 libQt6DBus6 libQt6Svg6" >&2 ;;
    *" debian "*|*" ubuntu "*) echo "Run: sudo apt install libqt6widgets6 libqt6dbus6 libqt6svg6 qt6-qpa-plugins" >&2 ;;
    *)                         echo "Install Qt 6 (Widgets, DBus and Svg) from your distribution." >&2 ;;
  esac
  echo "Then start install.sh again." >&2
  exit 1
fi

# ---------- install ----------

if [ -e "$lib/uninstall.sh" ]; then
  "$lib/uninstall.sh" --quiet
fi

mkdir -p "$lib"
list=$lib/installed-files.txt
(cd "$files" && find . ! -type d | sed 's|^\./||' | LC_ALL=C sort) > "$list"
while IFS= read -r f; do
  mkdir -p "$prefix/$(dirname "$f")"
  # --remove-destination: never write through an old link
  cp -P --remove-destination "$files/$f" "$prefix/$f"
done < "$list"
echo lib/a7zlinux/installed-files.txt >> "$list"

# these files contain full path of programs
for f in share/applications/a7zlinux.desktop \
    share/nautilus-python/extensions/a7zlinux-menu.py \
    share/nemo-python/extensions/a7zlinux-menu.py \
    share/caja-python/extensions/a7zlinux-menu.py; do
  sed "s|/usr/lib/a7zlinux|$lib|g" "$files/$f" > "$prefix/$f"
done

"$lib/uninstall.sh" --update-caches

echo "A7zLinux is installed to $prefix"
echo "Start 7-Zip File Manager from the applications menu, or run: $prefix/bin/7zFM"
echo "To remove it, run: $lib/uninstall.sh"
