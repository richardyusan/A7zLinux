// QwIcons.cpp : image lists and icons

#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QMimeDatabase>
#include <QtCore/QSet>
#include <QtCore/QStorageInfo>
#include <QtGui/QBitmap>
#include <QtGui/QImageReader>
#include <QtGui/QPainter>
#include <QtWidgets/QApplication>

#include "QwImpl.h"
#include "QwControls.h"
#include "QwTheme.h"
#include "LinuxMounts.h"
#include "../7zip/UI/FileManager/resource.h"
#include "../7zip/UI/FileManager/AboutDialogRes.h"

struct ITEMIDLIST__ { int Folder; };

// ---------- images ----------

static QIcon LoadPngIcon(const QString &name)
{
  QIcon icon;
  for (int size: { 16, 32, 48 })
  {
    const QPixmap p(QStringLiteral(":/icons/%1-%2.png").arg(name).arg(size));
    if (!p.isNull())
      icon.addPixmap(p);
  }
  return icon;
}

QIcon Qw_LoadIco(const QString &path)
{
  QIcon icon;
  QImageReader reader(path);
  // some .ico files contain 16-color images for old systems before the images of better quality
  QMap<int, QImage> best;
  const int n = qMax(reader.imageCount(), 1);
  for (int i = 0; i < n; i++)
  {
    reader.jumpToImage(i);
    const QImage image = reader.read();
    if (!image.isNull())
      best[image.width()] = image;
  }
  for (const QImage &i: std::as_const(best))
    icon.addPixmap(QPixmap::fromImage(i));
  return icon;
}

static void InitTheme(bool force = false);

QIcon Qw_AppIcon()
{
  static QIcon icon;
  if (icon.isNull())
    for (int size: { 16, 24, 32, 48, 64, 128, 256 })
      icon.addPixmap(QPixmap(QStringLiteral(":/app/%1.png").arg(size)));
  return icon;
}

QPixmap Qw_LogoPixmap() { return QPixmap(QStringLiteral(":/app/64.png")); }

QPixmap Qw_ThemedIcon(const QPixmap &p)
{
  if (!g_QwTheme.Native || !g_QwTheme.Dark || p.isNull())
    return p;
  QImage image = p.toImage().convertToFormat(QImage::Format_ARGB32);
  for (int y = 0; y < image.height(); y++)
  {
    QRgb *line = reinterpret_cast<QRgb *>(image.scanLine(y));
    for (int x = 0; x < image.width(); x++)
    {
      const QColor c = QColor::fromRgba(line[x]);
      // only dark blue and dark green parts must be changed
      if (c.alpha() == 0 || c.hslSaturationF() < 0.4 || qGray(line[x]) > 90 || c.red() > c.green() + c.blue())
        continue;
      line[x] = QColor::fromHslF(c.hslHueF(), c.hslSaturationF() * 0.85f, 0.62f, c.alphaF()).rgba();
    }
  }
  return QPixmap::fromImage(image);
}

// symbolic icon with the color of text
static QPixmap GetSymbolic(const QString &name, const QColor &color)
{
  const qreal dpr = qApp->devicePixelRatio();
  QPixmap p = QIcon::fromTheme(name).pixmap(QSize(16, 16), dpr);
  if (p.isNull())
    return p;
  QPainter q(&p);
  q.setCompositionMode(QPainter::CompositionMode_SourceIn);
  q.fillRect(QRect(0, 0, 64, 64), color);
  return p;
}

QPixmap Qw_UpFolderPixmap()
{
  if (g_QwTheme.Native)
  {
    static QPixmap native;
    static QColor color;
    if (native.isNull() || color != g_QwTheme.Text)
    {
      color = g_QwTheme.Text;
      InitTheme();
      native = GetSymbolic(QStringLiteral("go-up-symbolic"), color);
    }
    if (!native.isNull())
      return native;
  }
  static QPixmap p;
  if (p.isNull())
    p = QPixmap(QStringLiteral(":/icons/folder-up-16.png"));
  return p;
}

QPixmap Qw_MessageIcon(UINT type)
{
  const char *name;
  switch (type)
  {
    case MB_ICONERROR: name = "msg-error"; break;
    case MB_ICONQUESTION: name = "msg-question"; break;
    case MB_ICONWARNING: name = "msg-warning"; break;
    case MB_ICONINFORMATION: name = "msg-info"; break;
    default: return QPixmap();
  }
  if (g_QwTheme.Native)
  {
    InitTheme();
    const QIcon icon = QIcon::fromTheme(
        type == MB_ICONERROR ? QStringLiteral("dialog-error") :
        type == MB_ICONQUESTION ? QStringLiteral("dialog-question") :
        type == MB_ICONWARNING ? QStringLiteral("dialog-warning") : QStringLiteral("dialog-information"));
    const QPixmap p = icon.pixmap(QSize(32, 32), qApp->devicePixelRatio());
    if (!p.isNull())
      return p;
  }
  return QPixmap(QStringLiteral(":/icons/%1-32.png").arg(QLatin1String(name)));
}

void Qw_DrawIconTinted(QPainter *p, const QRect &r, const QPixmap &pix, bool selected)
{
  if (pix.isNull())
    return;
  if (!selected || g_QwTheme.Native)
  {
    p->drawPixmap(r, pix);
    return;
  }
  QImage image = pix.toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied);
  QPainter q(&image);
  q.setCompositionMode(QPainter::CompositionMode_SourceAtop);
  QColor tint = g_QwTheme.Native ? g_QwTheme.Accent : QColor(0x00, 0x78, 0xD7);
  tint.setAlpha(110);
  q.fillRect(image.rect(), tint);
  q.end();
  p->drawImage(r, image);
}

// ---------- system image list ----------

static QList<QIcon> g_SysIcons;
static QHash<QString, int> g_SysIconMap;
static HIMAGELIST g_SysLists[2]; // [0] : large icons, [1] : small icons

static int AddSysIcon(const QString &key, const QIcon &icon)
{
  const int i = (int)g_SysIcons.size();
  g_SysIcons.append(icon);
  g_SysIconMap.insert(key, i);
  return i;
}

static QIcon LoadNamedIcon(const QString &key);

int Qw_SysIconIndex(const char *name)
{
  if (g_SysIcons.isEmpty())
    AddSysIcon(QStringLiteral("file"), LoadNamedIcon(QStringLiteral("file"))); // index 0 is default icon
  const QString key = QLatin1String(name);
  const int i = g_SysIconMap.value(key, -1);
  return i >= 0 ? i : AddSysIcon(key, LoadNamedIcon(key));
}

static void InitTheme(bool force)
{
  static bool wasInit = false;
  if (wasInit && !force)
    return;
  wasInit = true;
  QStringList names;
  names << g_QwTheme.IconTheme << QIcon::themeName();
  names << QStringLiteral("Yaru") << QStringLiteral("Humanity") << QStringLiteral("breeze") << QStringLiteral("Adwaita");
  for (const QString &n: std::as_const(names))
  {
    if (n.isEmpty())
      continue;
    QIcon::setThemeName(n);
    if (QIcon::hasThemeIcon(QStringLiteral("text-x-generic")))
      return;
  }
}

static const struct { const char *Name; const char *Theme[3]; } k_NamedIcons[] =
{
  { "file",      { "text-x-generic-template", "unknown", "text-x-generic" } },
  { "text",      { "text-x-generic", NULL, NULL } },
  { "exe",       { "application-x-executable", NULL, NULL } },
  { "folder",    { "folder", "inode-directory", NULL } },
  { "drive",     { "drive-harddisk", NULL, NULL } },
  { "usb",       { "drive-removable-media", "drive-harddisk-usb", NULL } },
  { "cdrom",     { "media-optical", "drive-optical", NULL } },
  { "network",   { "network-workgroup", "folder-remote", NULL } },
  { "computer",  { "computer", NULL, NULL } },
  { "documents", { "folder-documents", "folder", NULL } }
};

// native look uses the icons of the desktop
static QIcon LoadNamedIcon(const QString &key)
{
  if (g_QwTheme.Native)
  {
    InitTheme();
    for (const auto &n: k_NamedIcons)
      if (key == QLatin1String(n.Name))
        for (const char *name: n.Theme)
          if (name)
          {
            const QIcon icon = QIcon::fromTheme(QLatin1String(name));
            if (!icon.isNull() && !icon.pixmap(16).isNull())
              return icon;
          }
  }
  return LoadPngIcon(key);
}

void Qw_IconsThemeWasChanged()
{
  InitTheme(true);
  for (const auto &n: k_NamedIcons)
  {
    const QString key = QLatin1String(n.Name);
    const int i = g_SysIconMap.value(key, -1);
    if (i >= 0)
      g_SysIcons[i] = LoadNamedIcon(key);
  }
  for (HIMAGELIST list: g_SysLists)
    if (list)
      list->Items.clear();
}

static HIMAGELIST GetSysList(bool isSmall)
{
  HIMAGELIST &p = g_SysLists[isSmall ? 1 : 0];
  if (!p)
  {
    p = new HIMAGELIST__;
    p->Cx = p->Cy = isSmall ? 16 : 32;
    p->IsSystem = true;
    p->IsSmall = isSmall;
  }
  return p;
}

// Indexes of icons in 7z.so are defined by ArchiveExports.cpp / resource.rc
static const char * const k_ArcIcons[] =
{
  "7z", "zip", "bz2", "rar", "arj", "z", "lzh", "cab", "iso", "split", "rpm", "deb", "cpio", "tar",
  "gz", "wim", "lzma", "dmg", "hfs", "xar", "vhd", "fat", "ntfs", "xz", "squashfs", "apfs", "zst"
};

static const struct { const char *Ext; const char *Icon; } k_ArcExts[] =
{
  { "7z", "7z" }, { "zip", "zip" }, { "zipx", "zip" }, { "jar", "zip" }, { "apk", "zip" }, { "xpi", "zip" },
  { "bz2", "bz2" }, { "bzip2", "bz2" }, { "tbz2", "bz2" }, { "tbz", "bz2" }, { "rar", "rar" }, { "r00", "rar" },
  { "arj", "arj" }, { "z", "z" }, { "taz", "z" }, { "lzh", "lzh" }, { "lha", "lzh" }, { "cab", "cab" },
  { "iso", "iso" }, { "001", "split" }, { "rpm", "rpm" }, { "deb", "deb" }, { "cpio", "cpio" }, { "tar", "tar" },
  { "gz", "gz" }, { "gzip", "gz" }, { "tgz", "gz" }, { "tpz", "gz" }, { "wim", "wim" }, { "swm", "wim" }, { "esd", "wim" },
  { "lzma", "lzma" }, { "lzma86", "lzma" }, { "dmg", "dmg" }, { "hfs", "hfs" }, { "hfsx", "hfs" }, { "xar", "xar" }, { "pkg", "xar" },
  { "vhd", "vhd" }, { "vhdx", "vhd" }, { "fat", "fat" }, { "ntfs", "ntfs" }, { "xz", "xz" }, { "txz", "xz" },
  { "squashfs", "squashfs" }, { "apfs", "apfs" }, { "zst", "zst" }, { "tzst", "zst" }
};

static int GetFileIconIndex(const QString &name)
{
  const int dot = (int)name.lastIndexOf(QLatin1Char('.'));
  if (dot < 0)
    return Qw_SysIconIndex("file");
  const QString ext = name.mid(dot + 1).toLower();
  const QString key = QLatin1Char('.') + ext;
  Qw_SysIconIndex("file");
  const int known = g_SysIconMap.value(key, -1);
  if (known >= 0)
    return known;
  for (const auto &a: k_ArcExts)
    if (ext == QLatin1String(a.Ext))
      return AddSysIcon(key, Qw_LoadIco(QStringLiteral(":/arc/%1.ico").arg(QLatin1String(a.Icon))));
  static QMimeDatabase db;
  const QMimeType type = db.mimeTypeForFile(QStringLiteral("x.") + ext, QMimeDatabase::MatchExtension);
  int res = 0;
  if (type.isValid() && !type.isDefault())
  {
    const QString mime = type.name();
    const int prev = g_SysIconMap.value(mime, -1);
    if (prev >= 0)
      res = prev;
    else if (mime == QLatin1String("text/plain"))
      res = Qw_SysIconIndex("text");
    else if (mime.contains(QLatin1String("executable")) || mime.contains(QLatin1String("ms-dos"))
        || mime.contains(QLatin1String("portable-exe")) || mime.contains(QLatin1String("sharedlib")))
      res = Qw_SysIconIndex("exe");
    else
    {
      InitTheme();
      QIcon icon = QIcon::fromTheme(type.iconName());
      if (icon.isNull())
        icon = QIcon::fromTheme(type.genericIconName());
      if (!icon.isNull())
        res = AddSysIcon(mime, icon);
      else if (type.inherits(QStringLiteral("text/plain")))
        res = Qw_SysIconIndex("text");
    }
  }
  if (g_SysIconMap.size() < (1 << 16))
    g_SysIconMap.insert(key, res);
  return res;
}

static const char *GetDriveIcon(const wchar_t *path)
{
  FString s = Qw_PathToLocal(path);
  if (s.IsEmpty() || s.Back() != '/')
    s += '/';
  CObjectVector<CMountInfo> mounts;
  GetMounts(mounts);
  FOR_VECTOR (i, mounts)
    if (mounts[i].Path == s)
      switch (mounts[i].DriveType)
      {
        case DRIVE_REMOVABLE: return "usb";
        case DRIVE_CDROM: return "cdrom";
        case DRIVE_REMOTE: return "network";
        default: return "drive";
      }
  return NULL;
}

int Qw_GetIconIndex(const wchar_t *path, DWORD attrib)
{
  const QString s = Qw_Str(path);
  if (attrib & FILE_ATTRIBUTE_DIRECTORY)
  {
    if (s.startsWith(QLatin1Char('/')))
      if (const char *drive = GetDriveIcon(path))
        return Qw_SysIconIndex(drive);
    return Qw_SysIconIndex("folder");
  }
  const QString name = s.mid(s.lastIndexOf(QLatin1Char('/')) + 1);
  const int res = GetFileIconIndex(name);
  if (res == 0 && s.startsWith(QLatin1Char('/')))
  {
    const QFileInfo info(Qw_PathToQt(path));
    if (info.isFile() && info.isExecutable())
      return Qw_SysIconIndex("exe");
  }
  return res;
}

DWORD_PTR SHGetFileInfoW(LPCWSTR path, DWORD attrib, SHFILEINFOW *info, UINT, UINT flags)
{
  QW_GUI(SHGetFileInfoW(path, attrib, info, 0, flags))
  int index;
  if (flags & SHGFI_PIDL)
  {
    const ITEMIDLIST__ *id = (const ITEMIDLIST__ *)(const void *)path;
    index = Qw_SysIconIndex(
        id->Folder == CSIDL_PERSONAL ? "documents" :
        id->Folder == CSIDL_NETWORK ? "network" : "computer");
  }
  else
  {
    if (!(flags & SHGFI_USEFILEATTRIBUTES))
    {
      const QFileInfo fi(Qw_PathToQt(path));
      attrib = fi.isDir() ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_ARCHIVE;
    }
    index = Qw_GetIconIndex(path, attrib);
  }
  if (info)
  {
    info->iIcon = index;
    info->dwAttributes = 0;
    if (flags & SHGFI_ICON)
    {
      HICON icon = new HICON__;
      icon->Icon = g_SysIcons.value(index);
      icon->Size = (flags & SHGFI_SMALLICON) ? 16 : 32;
      icon->Shared = false;
      info->hIcon = icon;
    }
  }
  if (flags & SHGFI_SYSICONINDEX)
    return (DWORD_PTR)GetSysList((flags & SHGFI_SMALLICON) != 0);
  return 1;
}

HRESULT SHGetSpecialFolderLocation(HWND, int csidl, LPITEMIDLIST *pidl)
{
  *pidl = (LPITEMIDLIST)CoTaskMemAlloc(sizeof(ITEMIDLIST__));
  (*pidl)->Folder = csidl;
  return S_OK;
}

// ---------- image lists ----------

QPixmap Qw_ImageListPixmap(HIMAGELIST list, int index)
{
  if (!list || index < 0)
    return QPixmap();
  if (!list->IsSystem)
    return list->Items.value(index);
  if (index >= g_SysIcons.size())
    index = 0;
  while (list->Items.size() <= index)
    list->Items.append(QPixmap());
  QPixmap &p = list->Items[index];
  if (p.isNull())
  {
    const QIcon icon = g_SysIcons.value(index);
    const qreal dpr = qApp->devicePixelRatio();
    const QSize size(list->Cx, list->Cy);
    p = icon.pixmap(size, dpr);
    if (p.isNull())
      p = g_SysIcons.value(0).pixmap(size, dpr);
    const QSize real = p.size();
    const QSize need = size * dpr;
    if (real != need)
    {
      // small images are placed to the center
      QPixmap q(need);
      q.fill(Qt::transparent);
      QPainter painter(&q);
      painter.setRenderHint(QPainter::SmoothPixmapTransform);
      QPixmap src = p;
      src.setDevicePixelRatio(1);
      const QSize s = real.scaled(need, Qt::KeepAspectRatio);
      painter.drawPixmap(QRect((need.width() - s.width()) / 2, (need.height() - s.height()) / 2, s.width(), s.height()), src);
      painter.end();
      p = q;
    }
    p.setDevicePixelRatio(dpr);
  }
  return p;
}

HIMAGELIST ImageList_Create(int cx, int cy, UINT, int, int)
{
  HIMAGELIST h = new HIMAGELIST__;
  h->Cx = cx;
  h->Cy = cy;
  h->IsSystem = h->IsSmall = false;
  return h;
}

BOOL ImageList_Destroy(HIMAGELIST h)
{
  if (h && !h->IsSystem)
    h->Items.clear(); // toolbar can have a pointer to the list
  return TRUE;
}

int ImageList_GetImageCount(HIMAGELIST h) { return h ? (int)h->Items.size() : 0; }

int ImageList_AddMasked(HIMAGELIST h, HBITMAP b, COLORREF mask)
{
  if (!h || !b)
    return -1;
  QImage image = b->Image.convertToFormat(QImage::Format_ARGB32);
  const QRgb m = qRgb((int)(mask & 0xFF), (int)((mask >> 8) & 0xFF), (int)((mask >> 16) & 0xFF));
  for (int y = 0; y < image.height(); y++)
  {
    QRgb *line = (QRgb *)(void *)image.scanLine(y);
    for (int x = 0; x < image.width(); x++)
      if ((line[x] | 0xFF000000) == m)
        line[x] = 0;
  }
  h->Items.append(QPixmap::fromImage(image));
  return (int)h->Items.size() - 1;
}

int ImageList_Add(HIMAGELIST h, HBITMAP b, HBITMAP) { return ImageList_AddMasked(h, b, RGB(255, 0, 255)); }

int ImageList_ReplaceIcon(HIMAGELIST h, int i, HICON icon)
{
  if (!h || !icon)
    return -1;
  const QPixmap p = icon->Icon.pixmap(QSize(h->Cx, h->Cy), qApp->devicePixelRatio());
  if (i < 0 || i >= h->Items.size())
  {
    h->Items.append(p);
    return (int)h->Items.size() - 1;
  }
  h->Items[i] = p;
  return i;
}

BOOL ImageList_Remove(HIMAGELIST h, int i)
{
  if (!h || h->IsSystem)
    return FALSE;
  if (i < 0)
    h->Items.clear();
  else if (i < h->Items.size())
    h->Items.removeAt(i);
  return TRUE;
}

BOOL ImageList_GetIconSize(HIMAGELIST h, int *cx, int *cy)
{
  if (!h)
    return FALSE;
  *cx = h->Cx;
  *cy = h->Cy;
  return TRUE;
}

static QSet<HBITMAP> g_Bitmaps;

HBITMAP LoadBitmap(HINSTANCE, LPCWSTR id)
{
  static const struct { int Id; const char *Name; } k[] =
  {
    { IDB_ADD, "Add" }, { IDB_EXTRACT, "Extract" }, { IDB_TEST, "Test" }, { IDB_COPY, "Copy" },
    { IDB_MOVE, "Move" }, { IDB_DELETE, "Delete" }, { IDB_INFO, "Info" },
    { IDB_ADD2, "Add2" }, { IDB_EXTRACT2, "Extract2" }, { IDB_TEST2, "Test2" }, { IDB_COPY2, "Copy2" },
    { IDB_MOVE2, "Move2" }, { IDB_DELETE2, "Delete2" }, { IDB_INFO2, "Info2" }
  };
  for (const auto &i: k)
    if (i.Id == (int)(ULONG_PTR)id)
    {
      HBITMAP b = new HBITMAP__;
      g_Bitmaps.insert(b);
      b->Image = QImage(QStringLiteral(":/bmp/%1.bmp").arg(QLatin1String(i.Name)));
      return b;
    }
  return NULL;
}

HICON LoadIcon(HINSTANCE, LPCWSTR)
{
  HICON icon = new HICON__;
  icon->Icon = Qw_AppIcon();
  icon->Size = 32;
  icon->Shared = true;
  return icon;
}

BOOL DestroyIcon(HICON icon)
{
  if (icon && !icon->Shared)
    delete icon;
  return TRUE;
}

BOOL DeleteObject(HGDIOBJ obj)
{
  if (g_Bitmaps.remove((HBITMAP)obj))
    delete (HBITMAP)obj;
  else
    delete (QFont *)obj;
  return TRUE;
}

UINT ExtractIconExW(LPCWSTR path, int index, HICON *largeIcon, HICON *smallIcon, UINT)
{
  if (largeIcon) *largeIcon = NULL;
  if (smallIcon) *smallIcon = NULL;
  const int n = (int)(sizeof(k_ArcIcons) / sizeof(k_ArcIcons[0]));
  const QString kThemePrefix = "theme-icon:";
  QIcon icon;
  if (Qw_Str(path).startsWith(kThemePrefix))
  {
    // icon of application: name or path
    const QString name = Qw_Str(path).mid(kThemePrefix.size());
    icon = name.startsWith('/') ? QIcon(name) : QIcon::fromTheme(name);
    if (icon.isNull())
      return 0;
  }
  else if (!Qw_Str(path).endsWith(QLatin1String("7z.so")) || index < 0 || index >= n)
    return 0;
  else
    icon = Qw_LoadIco(QStringLiteral(":/arc/%1.ico").arg(QLatin1String(k_ArcIcons[index])));
  UINT res = 0;
  if (largeIcon) { *largeIcon = new HICON__ { icon, 32, false }; res++; }
  if (smallIcon) { *smallIcon = new HICON__ { icon, 16, false }; res++; }
  return res;
}
