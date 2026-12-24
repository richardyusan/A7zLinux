# A7zLinux

Another 7-Zip port for Linux: **7-Zip 26.06 with its original Windows GUI**, running natively on Ubuntu.
There is no Wine. The file manager (`7zFM`) and the dialogs (`7zG`) are compiled from the original 7-Zip
source code on top of a small Win32-compatible layer written with Qt 6.

> This is an unofficial port. It is not made or supported by Igor Pavlov, the author of 7-Zip.
> Please report problems of this port [here](https://github.com/richardyusan/a7zlinux/issues), not at 7-zip.org.

![7-Zip File Manager](Linux/screenshots/file-manager.png)

![Add to Archive](Linux/screenshots/add.png)

## What works

- 7-Zip File Manager: one or two panels, browsing archives as folders, nested archives, view modes, Favorites
- Add to Archive with all options, encryption, volumes, self-extracting archives (for Linux, `.run`)
- Extract, Test, Copy, Move, Delete, Rename, Info, Split, Combine, checksums, Benchmark
- Editing files inside archives, drag and drop
- Options, file associations, all 7-Zip languages (Indonesian included), Help
- The 7-Zip submenu in the right-click menu of Files (Nautilus). The same extension is installed for Nemo and Caja,
  but it was not tested there

All formats of 7-Zip are supported, because `7z.so` is built from unmodified format and codec code.

## Install on Ubuntu 24.04 or later

Build the package and install it:

```sh
sudo apt install git build-essential cmake ninja-build qt6-base-dev libgl-dev file dpkg-dev
git clone https://github.com/richardyusan/a7zlinux.git
cd a7zlinux
cmake -B build -G Ninja -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build
(cd build && cpack)
sudo apt install ./build/a7zlinux_*.deb
```

Start **7-Zip File Manager** from the applications menu, or run `7zFM`.
To see the right-click menu, restart Files once: `nautilus -q`.

To try it without installing, run `build/bin/7zFM`.

## Differences from Windows

- Paths are Linux paths. "Computer" shows the mounted disks.
- Settings are in `~/.config/7-Zip/7-Zip.reg` instead of the registry.
- File associations are written to `mimeapps.list`. The "All users" column needs root.
- Self-extracting archives run in a terminal, because 7-Zip has no graphical SFX module for Linux.
- "Compress and email" uses `xdg-email`. Mail programs installed as a snap may not be able to read the attachment.
- NTFS-only features (alternate streams, Zone.Identifier) have no effect.
- The program uses X11, and XWayland in Wayland sessions, so that windows keep their positions as in Windows.
- Segoe UI and Tahoma are used if they are installed. Otherwise the bundled free fonts Selawik and Wine Tahoma are used.

## Source code

| Folder | Contents |
| --- | --- |
| `C`, `CPP`, `Asm`, `DOC` | 7-Zip 26.06 source. The first commit is the unmodified upstream version, so `git diff` shows every change |
| `CPP/Qt` | The Win32-compatible layer for Qt 6, and Linux versions of a few files |
| `CPP/Qt/tools/rc2cpp.py` | Converts the original dialog and menu resources (`.rc`) to `Resources_gen.cpp` |
| `Lang` | Language files of 7-Zip |
| `Linux` | Desktop file, icons, MIME types, file manager extension |

## License

GNU LGPL 2.1 or later, with the unRAR restriction for the RAR code, the same as 7-Zip.
See [DOC/License.txt](DOC/License.txt) and [Linux/copyright](Linux/copyright).
7-Zip is Copyright (C) 1999-2026 Igor Pavlov.
