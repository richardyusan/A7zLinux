// QwTheme.h : the look of the program: native look of Linux desktop or the look of Windows

#ifndef A7Z_QW_THEME_H
#define A7Z_QW_THEME_H

#include <QtGui/QColor>
#include <QtGui/QFont>

class QPainter;
class QPixmap;
class QRect;
class QRectF;
class QStyle;
class QWidget;

struct CQwTheme
{
  bool Native = true;  // false : the look of Windows 10
  bool Dark = false;

  // these colors are used in native look only
  QColor Window, Base, Text, Gray, Accent, AccentText, Line, Popup;
  QColor Button, ButtonHot, ButtonDown;  // filled controls
  QColor Hot, Down;                      // flat controls
  QColor Link;

  QString UiFamily, FixedFamily, IconTheme;
  double UiSize = 11, FixedSize = 11; // points
};

extern CQwTheme g_QwTheme;

// the value in registry: HKCU\Software\7-Zip\FM : WindowsTheme
bool Qw_ReadThemeIsWindows();
void Qw_SaveThemeIsWindows(bool isWindows);

void Qw_LoadTheme();   // it reads the settings of 7-Zip and of the desktop
void Qw_WatchDesktop(); // it changes the colors, when user changes the style of the desktop
// it applies the theme from the registry to the windows that are open already. Returns true, if the theme was changed
bool Qw_ReloadTheme();
void Qw_ApplyStyle();

QStyle *Qw_CreateWindowsStyle();
QStyle *Qw_CreateNativeStyle();

QColor Qw_Mix(const QColor &a, const QColor &b, double t); // (t = 0) : a, (t = 1) : b

// native look
const int kQw_Radius = 6;
void Qw_NativeBox(QPainter *p, const QRectF &r, const QColor &fill, const QColor &border, double radius = kQw_Radius, double borderWidth = 1);
void Qw_NativeFocus(QPainter *p, const QRect &r, double radius = kQw_Radius);
void Qw_NativeField(QPainter *p, const QRect &r, bool enabled, bool focus, bool readOnly = false);
void Qw_NativeCheck(QPainter *p, const QRect &r, bool radio, bool checked, bool enabled, bool hot, bool down);

double Qw_DialogFontSize();
void Qw_IconsThemeWasChanged();
QPixmap Qw_ThemedIcon(const QPixmap &p); // it makes dark icons of toolbar visible in dark mode
void Qw_BarsThemeWasChanged(); // it changes the sizes of toolbars and status bars for new font

/* 7-Zip uses fixed default widths of columns for the font of Windows, and it saves the widths to registry.
   So the lists of main window multiply the widths by that value */
double Qw_ColumnScale();

// size of dialog units in pixels
int Qw_UnitsX(int v);
int Qw_UnitsY(int v);

#endif
