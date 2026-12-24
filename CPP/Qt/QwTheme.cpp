// QwTheme.cpp : the settings of the desktop: colors, dark mode, fonts and icons

#include <QtCore/QTimer>
#include <QtGui/QFontDatabase>
#include <QtGui/QFontMetricsF>
#include <QtGui/QPalette>
#include <QtGui/QScreen>
#include <QtWidgets/QApplication>
#include <QtWidgets/QStyle>
#include <QtWidgets/QToolTip>

#include <dlfcn.h>

#include "QwImpl.h"
#include "QwTheme.h"

#include "../Windows/Registry.h"

CQwTheme g_QwTheme;

#define kThemeKey    TEXT("Software") TEXT(STRING_PATH_SEPARATOR) TEXT("7-Zip") TEXT(STRING_PATH_SEPARATOR) TEXT("FM")
#define kThemeValue  L"WindowsTheme"

bool Qw_ReadThemeIsWindows()
{
  NWindows::NRegistry::CKey key;
  bool isWindows = false;
  if (key.Open(HKEY_CURRENT_USER, kThemeKey, KEY_READ) == ERROR_SUCCESS)
    key.GetValue_bool_IfOk(kThemeValue, isWindows);
  return isWindows;
}

void Qw_SaveThemeIsWindows(bool isWindows)
{
  NWindows::NRegistry::CKey key;
  key.Create(HKEY_CURRENT_USER, kThemeKey);
  key.SetValue(kThemeValue, isWindows);
}

QColor Qw_Mix(const QColor &a, const QColor &b, double t)
{
  return QColor::fromRgbF(
      (float)(a.redF()   + (b.redF()   - a.redF())   * t),
      (float)(a.greenF() + (b.greenF() - a.greenF()) * t),
      (float)(a.blueF()  + (b.blueF()  - a.blueF())  * t));
}

// ---------- GSettings ----------

namespace {

/* We don't link with GLib: some desktops don't use it.
   But if it's installed, it's the source of the settings for GNOME, Unity, Cinnamon, Xfce, etc. */
class CGSettings
{
  void *Settings = NULL;
  void *Schema = NULL;

  void *(*Get_default)() = NULL;
  void *(*Lookup)(void *, const char *, int) = NULL;
  int   (*Has_key)(void *, const char *) = NULL;
  void *(*New)(const char *) = NULL;
  char *(*Get_string)(void *, const char *) = NULL;
  double (*Get_double)(void *, const char *) = NULL;
  unsigned long (*Connect)(void *, const char *, void (*)(), void *, void *, int) = NULL;
  void  (*Free)(void *) = NULL;

  template <class T> static bool Load(void *lib, T &func, const char *name)
  {
    func = (T)dlsym(lib, name);
    return func != NULL;
  }

public:
  CGSettings()
  {
    void *lib = dlopen("libgio-2.0.so.0", RTLD_LAZY);
    if (!lib)
      return;
    if (!Load(lib, Get_default, "g_settings_schema_source_get_default")
        || !Load(lib, Lookup, "g_settings_schema_source_lookup")
        || !Load(lib, Has_key, "g_settings_schema_has_key")
        || !Load(lib, New, "g_settings_new")
        || !Load(lib, Get_string, "g_settings_get_string")
        || !Load(lib, Get_double, "g_settings_get_double")
        || !Load(lib, Connect, "g_signal_connect_data")
        || !Load(lib, Free, "g_free"))
      return;
    void *source = Get_default();
    if (!source)
      return;
    // g_settings_new() stops the program, if there is no such schema
    static const char * const k_Schema = "org.gnome.desktop.interface";
    Schema = Lookup(source, k_Schema, 1);
    if (Schema)
      Settings = New(k_Schema);
  }
  bool IsOk() const { return Settings != NULL; }
  QString Str(const char *key) const
  {
    if (!Settings || !Has_key(Schema, key))
      return QString();
    char *s = Get_string(Settings, key);
    const QString res = QString::fromUtf8(s);
    Free(s);
    return res;
  }
  double Double(const char *key, double def) const
    { return Settings && Has_key(Schema, key) ? Get_double(Settings, key) : def; }
  void OnChange(void (*func)(void *, const char *, void *))
  {
    if (Settings)
      Connect(Settings, "changed", (void (*)())func, NULL, NULL, 0);
  }
};

}

static CGSettings &GSettings()
{
  static CGSettings s;
  return s;
}

// (s) is the name of font in Pango format: "Ubuntu Sans Medium 11"
static void ParseFont(const QString &s, QString &family, double &size)
{
  QStringList words = s.split(QLatin1Char(' '), Qt::SkipEmptyParts);
  if (words.isEmpty())
    return;
  bool ok;
  const double v = words.last().toDouble(&ok);
  if (ok)
  {
    words.removeLast();
    if (v >= 5 && v <= 40)
      size = v;
  }
  const QStringList all = QFontDatabase::families();
  // the name of the style can follow the name of the family
  for (; !words.isEmpty(); words.removeLast())
  {
    QString name = words.join(QLatin1Char(' '));
    if (name.endsWith(QLatin1Char(',')))
      name.chop(1);
    if (all.contains(name, Qt::CaseInsensitive))
    {
      family = name;
      return;
    }
  }
}

static QColor GetAccent(const QString &gtkTheme, const QString &accent)
{
  static const struct { const char *Name; unsigned Color; } k_Yaru[] =
  {
    { "bark", 0x787859 }, { "blue", 0x0073E5 }, { "magenta", 0xB34CB3 }, { "olive", 0x4B8501 },
    { "prussiangreen", 0x308280 }, { "purple", 0x7764D8 }, { "red", 0xDA3450 },
    { "sage", 0x657B69 }, { "viridian", 0x03875B }
  };
  // "accent-color" of GNOME 47+
  static const struct { const char *Name; unsigned Color; } k_Gnome[] =
  {
    { "teal", 0x2190A4 }, { "green", 0x3A944A }, { "yellow", 0xC88800 }, { "orange", 0xED5B00 },
    { "red", 0xE62D42 }, { "pink", 0xD56199 }, { "purple", 0x9141AC }, { "slate", 0x6F8396 }
  };
  if (gtkTheme.startsWith(QLatin1String("Yaru"), Qt::CaseInsensitive))
  {
    for (const auto &c: k_Yaru)
      if (gtkTheme.contains(QLatin1Char('-') + QLatin1String(c.Name), Qt::CaseInsensitive))
        return QColor(QRgb(c.Color));
    return QColor(0xE9, 0x54, 0x20);
  }
  for (const auto &c: k_Gnome)
    if (accent == QLatin1String(c.Name))
      return QColor(QRgb(c.Color));
  return QColor(0x35, 0x84, 0xE4);
}

static bool UseQtPalette()
{
  const QByteArray d = qgetenv("XDG_CURRENT_DESKTOP").toLower();
  return d.contains("kde") || d.contains("lxqt") || !GSettings().IsOk();
}

static QPalette g_StartPalette;
static QFont g_StartFont;

static void LoadNative(CQwTheme &t)
{
  t.UiFamily = g_StartFont.family();
  t.UiSize = g_StartFont.pointSizeF() > 0 ? g_StartFont.pointSizeF() : 11;
  t.FixedFamily = QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
  t.FixedSize = t.UiSize;
  if (UseQtPalette())
  {
    // Qt knows the colors of KDE and of LXQt
    const QPalette &pal = g_StartPalette;
    t.Window = pal.color(QPalette::Active, QPalette::Window);
    t.Base = pal.color(QPalette::Active, QPalette::Base);
    t.Text = pal.color(QPalette::Active, QPalette::WindowText);
    t.Accent = pal.color(QPalette::Active, QPalette::Highlight);
    t.AccentText = pal.color(QPalette::Active, QPalette::HighlightedText);
    t.Dark = t.Window.lightness() < 128;
    t.Popup = t.Dark ? Qw_Mix(t.Window, Qt::white, 0.05) : t.Base;
  }
  else
  {
    const CGSettings &g = GSettings();
    const QString gtkTheme = g.Str("gtk-theme");
    const QString scheme = g.Str("color-scheme");
    const bool isYaru = gtkTheme.startsWith(QLatin1String("Yaru"), Qt::CaseInsensitive);
    t.Dark = scheme == QLatin1String("prefer-dark")
        || (scheme != QLatin1String("prefer-light") && gtkTheme.contains(QLatin1String("dark"), Qt::CaseInsensitive));
    // the colors of Yaru and of Adwaita
    if (t.Dark)
    {
      t.Window = isYaru ? QColor(0x2C, 0x2C, 0x2C) : QColor(0x24, 0x24, 0x24);
      t.Base = isYaru ? QColor(0x27, 0x27, 0x27) : QColor(0x1E, 0x1E, 0x1E);
      t.Text = isYaru ? QColor(0xF7, 0xF7, 0xF7) : QColor(Qt::white);
      t.Popup = QColor(0x38, 0x38, 0x38);
    }
    else
    {
      t.Window = QColor(0xFA, 0xFA, 0xFA);
      t.Base = t.Popup = Qt::white;
      t.Text = isYaru ? QColor(0x3D, 0x3D, 0x3D) : QColor(0x32, 0x32, 0x32);
    }
    t.Accent = GetAccent(gtkTheme, g.Str("accent-color"));
    t.AccentText = Qt::white;
    ParseFont(g.Str("font-name"), t.UiFamily, t.UiSize);
    ParseFont(g.Str("monospace-font-name"), t.FixedFamily, t.FixedSize);
    const double scale = g.Double("text-scaling-factor", 1);
    if (scale >= 0.5 && scale <= 3)
    {
      t.UiSize *= scale;
      t.FixedSize *= scale;
    }
    t.IconTheme = g.Str("icon-theme");
  }
  t.Gray = Qw_Mix(t.Text, t.Window, 0.5);
  t.Line = Qw_Mix(t.Window, t.Text, t.Dark ? 0.16 : 0.15);
  t.Button = Qw_Mix(t.Window, t.Text, 0.10);
  t.ButtonHot = Qw_Mix(t.Window, t.Text, 0.15);
  t.ButtonDown = Qw_Mix(t.Window, t.Text, 0.28);
  t.Hot = Qw_Mix(t.Window, t.Text, 0.08);
  t.Down = Qw_Mix(t.Window, t.Text, 0.18);
  t.Link = t.Dark ? Qw_Mix(t.Accent, Qt::white, 0.3) : Qw_Mix(t.Accent, Qt::black, 0.15);
}

// The dialogs must fit in small screens. So the font of dialogs can be smaller than the font of the desktop
static double g_DialogSize;

static double GetDialogSize(const CQwTheme &t)
{
  const QScreen *screen = QGuiApplication::primaryScreen();
  // the height of the biggest dialog ("Add to Archive") in dialog units, and the height of window caption
  const int maxHeight = (screen ? screen->availableGeometry().height() : 1000) - 50;
  double size = t.UiSize;
  for (; size > 7; size -= 0.5)
  {
    QFont f(t.UiFamily);
    f.setPointSizeF(size);
    if (QFontMetrics(f).height() * 340 / 8 <= maxHeight)
      break;
  }
  return size;
}

static double g_UnitX = 6, g_UnitY = 13;

static void SetUnits()
{
  g_UnitX = 6;
  g_UnitY = 13;
  if (!g_QwTheme.Native)
    return;
  const QFontMetricsF fm(Qw_FontDialog());
  static const QString k_Letters = QStringLiteral("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz");
  // Windows uses same way to calculate the size of the unit
  g_UnitX = qMax(6.0, fm.horizontalAdvance(k_Letters) / 52);
  g_UnitY = qMax(13.0, fm.height());
}

int Qw_UnitsX(int v) { return (int)((v * g_UnitX + 2) / 4); }
int Qw_UnitsY(int v) { return (int)((v * g_UnitY + 4) / 8); }

double Qw_ColumnScale()
{
  if (!g_QwTheme.Native)
    return 1;
  // the column of date must be wide enough
  return qMax(1.0, (QFontMetricsF(Qw_FontUi()).horizontalAdvance(QStringLiteral("2026-08-08 08:08")) + 14) / 100);
}

double Qw_DialogFontSize() { return g_DialogSize; }

void Qw_LoadTheme()
{
  static bool wasRead = false;
  if (!wasRead)
  {
    wasRead = true;
    g_StartPalette = QApplication::palette();
    g_StartFont = QFontDatabase::systemFont(QFontDatabase::GeneralFont);
  }
  CQwTheme t;
  t.Native = !Qw_ReadThemeIsWindows();
  LoadNative(t);
  if (!t.Native)
    t.Dark = false;
  g_QwTheme = t;
  g_DialogSize = GetDialogSize(t);
  SetUnits();
}

static void UpdateWidgets()
{
  for (QWidget *w: QApplication::allWidgets())
    w->update();
}

static QTimer *g_ChangeTimer;

// it's called from the event loop of GUI thread
static void OnDesktopChange(void *, const char *, void *)
{
  if (g_ChangeTimer)
    g_ChangeTimer->start(100);
}

void Qw_WatchDesktop()
{
  if (g_ChangeTimer)
    return;
  g_ChangeTimer = new QTimer(qApp);
  g_ChangeTimer->setSingleShot(true);
  QObject::connect(g_ChangeTimer, &QTimer::timeout, qApp, []()
  {
    if (!g_QwTheme.Native)
      return;
    /* Only the colors are changed here: new fonts would change the size of the controls
       of open dialogs. New fonts are used after next start of the program */
    const CQwTheme old = g_QwTheme;
    CQwTheme t;
    LoadNative(t);
    t.UiFamily = old.UiFamily;
    t.UiSize = old.UiSize;
    t.FixedFamily = old.FixedFamily;
    t.FixedSize = old.FixedSize;
    g_QwTheme = t;
    Qw_ApplyStyle();
    Qw_IconsThemeWasChanged();
    UpdateWidgets();
  });
  GSettings().OnChange(OnDesktopChange);
}

bool Qw_ReloadTheme()
{
  if (Qw_ReadThemeIsWindows() == !g_QwTheme.Native)
    return false;
  Qw_LoadTheme();
  Qw_ApplyStyle();
  Qw_IconsThemeWasChanged();
  const QFont font = Qw_FontUi();
  for (QWidget *w: QApplication::allWidgets())
    if (Qw_MainOf(w) && (Qw_FromWidget(w) || w->inherits("QMenuBar") || w->inherits("QMenu")))
      w->setFont(font);
  Qw_BarsThemeWasChanged();
  UpdateWidgets();
  return true;
}
