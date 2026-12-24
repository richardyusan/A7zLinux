#!/bin/sh
# Installs A7zLinux from .tgz package, checks the programs and removes them.
# Run it as root in a clean container of Fedora, Arch Linux, openSUSE, Debian or Ubuntu.
#   test-tgz.sh FOLDER_WITH_TGZ

set -eu
here=$(cd "$(dirname "$0")" && pwd)
. /etc/os-release

pkg()
{
  case $ID in
    fedora) dnf install -y -q "$@" ;;
    arch) pacman -Syu --noconfirm --needed "$@" ;;
    opensuse*) zypper -q --non-interactive install "$@" ;;
    *) apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq "$@" ;;
  esac > /dev/null
}

# tools of this test
case $ID in
  fedora) pkg tar gzip diffutils findutils xorg-x11-server-Xvfb xwininfo ;;
  arch) pkg diffutils xorg-server-xvfb xorg-xauth xorg-xwininfo ;;
  opensuse*) pkg tar gzip diffutils findutils xvfb-run xwininfo ;;
  *) pkg xvfb xauth x11-utils ;;
esac

work=$(mktemp -d)
chmod 755 "$work"
cd "$work"
tar -xzf "$1/a7zlinux-linux-$(uname -m).tgz"
cd a7zlinux-*

# without Qt the installer must show the command that installs it
if ! ./install.sh 2> message.txt; then
  cat message.txt
  packages=$(sed -n 's/^Run: sudo [a-z]* \(install\|-S --needed\) //p' message.txt)
  [ -n "$packages" ]
  # shellcheck disable=SC2086
  pkg $packages
fi

find /usr/local ! -type d ! -path '*/a7zlinux*' | sort > /tmp/before.txt
./install.sh
./install.sh   # an update over the installed version
grep -F 'Exec=/usr/local/lib/a7zlinux/7zFM' /usr/local/share/applications/a7zlinux.desktop
grep -F 'PROGRAM = "/usr/local/lib/a7zlinux/7zFM"' /usr/local/share/nautilus-python/extensions/a7zlinux-menu.py
PATH=/usr/local/bin:$PATH xvfb-run -a sh "$here/../check-programs.sh"

/usr/local/lib/a7zlinux/uninstall.sh
# the caches of the system can stay
find /usr/local ! -type d ! -path '*/share/mime/*' ! -name mimeinfo.cache | sort > /tmp/after.txt
diff /tmp/before.txt /tmp/after.txt
[ ! -e /usr/local/lib/a7zlinux ]
echo "OK: installed and removed for all users"

useradd -m tester
su tester -c './install.sh && xvfb-run -a ~/.local/bin/7zG a ~/test.zip install.sh && ~/.local/lib/a7zlinux/uninstall.sh'
[ -s /home/tester/test.zip ]
[ ! -e /home/tester/.local/lib/a7zlinux ]
echo "OK: installed and removed for one user"
