#!/bin/sh
# Creates signed APT repository (flat, no subfolders) from .deb files of the folder.
#   make-repo.sh FOLDER KEY_FINGERPRINT
# The secret key must be in the keyring of gpg.
# All files of the folder are the assets of GitHub release, and APT downloads
# them from https://github.com/richardyusan/a7zlinux/releases/latest/download/

set -eu
cd "$1"
key=$2

rm -f Packages Packages.gz Release Release.gpg InRelease a7zlinux.asc
apt-ftparchive packages . > Packages
gzip -9 -n -k Packages

archs=$(sed -n 's/^Architecture: //p' Packages | sort -u | paste -s -d ' ')
apt-ftparchive \
  -o APT::FTPArchive::Release::Origin=A7zLinux \
  -o APT::FTPArchive::Release::Label=A7zLinux \
  -o APT::FTPArchive::Release::Suite=stable \
  -o APT::FTPArchive::Release::Architectures="$archs" \
  -o APT::FTPArchive::Release::Description="7-Zip File Manager for Linux" \
  release . > /tmp/a7zlinux-Release.$$
mv /tmp/a7zlinux-Release.$$ Release

gpg --batch --yes --local-user "$key" --clearsign --output InRelease Release
gpg --batch --yes --armor --export "$key" > a7zlinux.asc
