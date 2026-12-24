<div align="center">

<img src="Linux/icons/hicolor/scalable/apps/a7zlinux.svg" width="96" alt="">

# A7zLinux

**The real 7-Zip File Manager, running natively on Linux.**

[![Latest version](https://img.shields.io/github/v/release/richardyusan/a7zlinux?label=version)](https://github.com/richardyusan/a7zlinux/releases/latest)
[![Package](https://github.com/richardyusan/a7zlinux/actions/workflows/package.yml/badge.svg)](https://github.com/richardyusan/a7zlinux/actions/workflows/package.yml)
![Ubuntu 22.04+](https://img.shields.io/badge/Ubuntu-22.04%2B-E95420?logo=ubuntu&logoColor=white)
![Debian 12+](https://img.shields.io/badge/Debian-12%2B-A81D33?logo=debian&logoColor=white)

[Install](#install) · [Fedora, Arch, openSUSE](#other-distributions-the-tgz-package) · [Use](#use) · [Differences from Windows](#differences-from-windows) · [Build](#build-from-source) · [Report a problem](https://github.com/richardyusan/a7zlinux/issues)

![7-Zip File Manager with the desktop theme](Linux/screenshots/file-manager-native.png)

</div>

A7zLinux is 7-Zip 26.06 with its original Windows GUI. There is no Wine: the file manager and the dialogs are
compiled from the original 7-Zip source code, on top of a small Win32-compatible layer written with Qt 6.
It follows the colors, dark mode, fonts and icons of your desktop, and it can also look exactly as in Windows.

> [!NOTE]
> This is an unofficial port. It is not made or supported by Igor Pavlov, the author of 7-Zip.
> Please report problems of this port [here](https://github.com/richardyusan/a7zlinux/issues), not at 7-zip.org.

## Install

For Ubuntu 22.04 or later, Debian 12 or later, and systems based on them, such as Linux Mint 21+, Pop!_OS 22.04+ and Zorin OS 17+.
The package is available for `amd64` (Intel and AMD) and `arm64`.

### Add the APT repository (recommended)

You get new versions together with the other updates of your system. The commands are the same for Ubuntu and Debian.

**1. Add the signing key**

```sh
sudo install -d -m 0755 /etc/apt/keyrings
sudo wget -O /etc/apt/keyrings/a7zlinux.asc https://github.com/richardyusan/a7zlinux/releases/latest/download/a7zlinux.asc
```

**2. Add the repository**

```sh
sudo tee /etc/apt/sources.list.d/a7zlinux.sources << 'EOF'
Types: deb
URIs: https://github.com/richardyusan/a7zlinux/releases/latest/download/
Suites: ./
Signed-By: /etc/apt/keyrings/a7zlinux.asc
EOF
```

**3. Install**

```sh
sudo apt update
sudo apt install a7zlinux
```

Then open **7-Zip File Manager** from the applications menu, or run `7zFM`.
To see 7-Zip in the right-click menu of Files, restart Files once with `nautilus -q`.

<details>
<summary>Check the signing key</summary>

```sh
gpg --show-keys --with-fingerprint /etc/apt/keyrings/a7zlinux.asc
```

The fingerprint must be `1540 6721 A92F C47B 3FDB  5877 1981 159F 4080 26AE`.
The same key is in this repository: [Linux/apt/a7zlinux.asc](Linux/apt/a7zlinux.asc).

</details>

### Or install only the .deb file

Download the file for your computer from the [latest release](https://github.com/richardyusan/a7zlinux/releases/latest),
and install it from the folder where you saved it:

```sh
sudo apt install ./a7zlinux_*_amd64.deb
```

This way you do not get updates automatically.

### Other distributions: the .tgz package

For Fedora, Arch Linux, openSUSE and other distributions with Qt 6.2 or later and glibc 2.34 or later.
It has the same programs as the `.deb` package, for `x86_64` and `aarch64`.

**1. Install Qt 6**

| Distribution | Command |
| --- | --- |
| Fedora | `sudo dnf install qt6-qtbase-gui qt6-qtsvg` |
| Arch Linux, Manjaro | `sudo pacman -S --needed qt6-base qt6-svg` |
| openSUSE Tumbleweed | `sudo zypper install libQt6Widgets6 libQt6DBus6 libQt6Svg6` |

**2. Download and install**

```sh
wget https://github.com/richardyusan/a7zlinux/releases/latest/download/a7zlinux-linux-$(uname -m).tgz
tar -xzf a7zlinux-linux-$(uname -m).tgz
cd a7zlinux-*/
sudo ./install.sh
```

`sudo ./install.sh` installs for all users, to `/usr/local`. Without `sudo` it installs only for you, to `~/.local`.
To use another folder, add `--prefix FOLDER`. If something is missing, the script says what to install.

To update, repeat step 2 with the new version. To try 7-Zip without installing it, run `files/bin/7zFM`.
For the right-click menu in Files, also install the package `nautilus-python` (`python-nautilus` in Arch Linux).

### Uninstall

```sh
sudo apt remove a7zlinux
sudo rm /etc/apt/sources.list.d/a7zlinux.sources /etc/apt/keyrings/a7zlinux.asc
```

If you installed the `.tgz` package, run `sudo /usr/local/lib/a7zlinux/uninstall.sh`,
or `~/.local/lib/a7zlinux/uninstall.sh` if you installed it without `sudo`.

Your settings stay in `~/.config/7-Zip`. Delete that folder too if you do not need them.

## Features

- **Open almost everything.** Packing and unpacking: 7z, XZ, BZIP2, GZIP, TAR, ZIP, WIM.
  Unpacking: RAR, ISO, DEB, RPM, CAB, DMG, ZSTD, SquashFS, VHD, NTFS, EXT and many others
- **Archives work as folders.** Browse, copy, rename, delete and edit files inside archives, also in nested archives
- **All options of Add to Archive.** Compression level, dictionary, threads, volumes, AES-256 encryption,
  and self-extracting archives for Linux (`.run`)
- **One or two panels**, drag and drop, Favorites, and the same keyboard shortcuts as in Windows
- **Right-click menu** in Files (Nautilus). The extension is installed for Nemo and Caja too, but it was not tested there
- **Tools:** Test, checksums, Split, Combine, Benchmark
- **All languages of 7-Zip**, Indonesian included
- **Two themes:** the theme of your desktop (default), or the original Windows look

The Windows look, selected in **Tools > Options > Settings > Theme**:

![7-Zip File Manager with the Windows theme](Linux/screenshots/file-manager.png)

![Add to Archive with the Windows theme](Linux/screenshots/add.png)

## Use

| Task | How |
| --- | --- |
| Open an archive | Double-click it in 7-Zip, or run `7zFM archive.7z` |
| Compress from the file manager of your desktop | Right-click the files, then **7-Zip > Add to archive...** |
| Make 7-Zip the default program for archives | Run `7zFM`, then **Tools > Options > System** |
| Change the theme | **Tools > Options > Settings > Theme** |
| Change the language | **Tools > Options > Language** |
| Use two panels | Press <kbd>F9</kbd> |
| Create an archive from a script, with a progress window | `7zG a archive.7z folder` |
| Extract from a script, with a progress window | `7zG x archive.7z -ooutput` |

The package has no terminal-only `7z` command. If you need it, install it from your distribution with
`sudo apt install 7zip`. Both packages can be installed together.

## Differences from Windows

- Paths are Linux paths. "Computer" shows the mounted disks.
- Settings are in `~/.config/7-Zip/7-Zip.reg` instead of the registry.
- File associations are written to `mimeapps.list`. The "All users" column needs root.
- Self-extracting archives run in a terminal, because 7-Zip has no graphical SFX module for Linux.
- "Compress and email" uses `xdg-email`. Mail programs installed as a snap may not be able to read the attachment.
- NTFS-only features (alternate streams, Zone.Identifier) have no effect.
- The program uses X11, and XWayland in Wayland sessions, so that windows keep their positions as in Windows.
- In the Windows theme, Segoe UI and Tahoma are used if they are installed. Otherwise the bundled free fonts Selawik and Wine Tahoma are used.

## Build from source

You need Qt 6.2 or later.

```sh
sudo apt install git build-essential cmake ninja-build qt6-base-dev libgl-dev file dpkg-dev
git clone https://github.com/richardyusan/a7zlinux.git
cd a7zlinux
cmake -B build -G Ninja -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build
```

To try it without installing, run `build/bin/7zFM`. To create and install the package:

```sh
(cd build && cpack)
sudo apt install ./build/a7zlinux_*.deb
```

## Source code

| Folder | Contents |
| --- | --- |
| `C`, `CPP`, `Asm`, `DOC` | 7-Zip 26.06 source. The first commit is the unmodified upstream version, so `git diff` shows every change |
| `CPP/Qt` | The Win32-compatible layer for Qt 6, and Linux versions of a few files |
| `CPP/Qt/tools/rc2cpp.py` | Converts the original dialog and menu resources (`.rc`) to `Resources_gen.cpp` |
| `Lang` | Language files of 7-Zip |
| `Linux` | Desktop file, icons, MIME types, file manager extension, scripts of APT repository and `.tgz` package |

## Publish a new version

Add a new entry to the top of [Linux/changelog](Linux/changelog), for example `a7zlinux (26.06-2)`, and push it to `main`.
[GitHub Actions](.github/workflows/package.yml) builds the packages, tests the installation in Ubuntu, Debian, Fedora, Arch Linux and openSUSE,
and publishes them with the APT repository as a new release. It signs with the secret `APT_SIGNING_KEY`.

## License

GNU LGPL 2.1 or later, with the unRAR restriction for the RAR code, the same as 7-Zip.
See [DOC/License.txt](DOC/License.txt) and [Linux/copyright](Linux/copyright).
7-Zip is Copyright (C) 1999-2026 Igor Pavlov.
