// QwImpl.h : internal declarations of the Qt implementation of QtWin32.h

#ifndef A7Z_QW_IMPL_H
#define A7Z_QW_IMPL_H

#include <QtCore/QHash>
#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QThread>
#include <QtGui/QFont>
#include <QtGui/QIcon>
#include <QtGui/QPixmap>
#include <QtWidgets/QWidget>

#include <atomic>
#include <functional>

class QKeyEvent;
class QMenu;
class QMenuBar;
class QTimer;

// Qt and 7-Zip headers use some common names. So 7-Zip headers must be included after Qt headers
#include "QtWin32.h"

inline QString Qw_Str(const wchar_t *s) { return s ? QString::fromWCharArray(s) : QString(); }
// returns the number of written characters
int Qw_CopyStr(const QString &src, wchar_t *dest, int maxCount);
UString Qw_UStr(const QString &s);
// file names in Linux can contain any bytes. We use the same conversion as 7-Zip code
QString Qw_PathToQt(const wchar_t *path);
UString Qw_PathFromQt(const QString &path);
AString Qw_PathToLocal(const wchar_t *path);

// WM_UPDATEUISTATE
#define Z7_QW_WM_UPDATEUISTATE 0x0128

// it can process the command line before creating of QApplication
typedef bool (*Qw_EarlyMain)(int argc, char **argv, int &res);
extern Qw_EarlyMain g_QwEarlyMain;
int Qw_Main(int argc, char **argv, int (*func)());

enum EQwKind
{
  kQw_Generic,
  kQw_Main,
  kQw_Dialog,
  kQw_Sheet,
  kQw_Button,
  kQw_Static,
  kQw_Icon,
  kQw_Edit,
  kQw_Combo,
  kQw_ComboEx,
  kQw_List,
  kQw_Header,
  kQw_Progress,
  kQw_UpDown,
  kQw_Toolbar,
  kQw_Rebar,
  kQw_Status
};

/* The object is not deleted after the window was destroyed.
   So 7-Zip code can call functions for old HWND */
struct HWND__
{
  EQwKind Kind;
  std::atomic<bool> Alive;
  bool Destroying;
  QPointer<QWidget> W;      // the window
  QPointer<QWidget> Client; // parent of child windows. It's (W) for all windows except of main window
  int Id;
  HWND Parent;
  WNDPROC Proc;
  DLGPROC DlgProc;
  LONG_PTR UserData;
  LONG_PTR MsgResult;
  LONG_PTR Style;
  LONG_PTR ExStyle;
  HMENU Menu;
  QHash<UINT_PTR, QTimer *> Timers;
  QList<HWND> Children;
  QSize LastSize;           // size that was sent with last WM_SIZE
};

HWND Qw_NewHandle(EQwKind kind, QWidget *w, HWND parent, int id, LONG_PTR style);
HWND Qw_FromWidget(const QObject *w);         // NULL, if (w) is not window of 7-Zip
HWND Qw_FromWidgetOrParent(const QObject *w); // it finds the nearest parent with handle
inline bool Qw_IsAlive(HWND h) { return h && h->Alive && h->W; }

// It sends the message to the window from GUI thread
LRESULT Qw_Send(HWND h, UINT msg, WPARAM w, LPARAM l);
// notifications to parent window
void Qw_Command(HWND ctl, unsigned code);
LRESULT Qw_Notify(HWND ctl, NMHDR &hdr, UINT code);
/* It sends key message to window procedure of the window.
   It returns true, if the message was processed by subclass procedure or by default procedure */
bool Qw_SendKey(HWND h, QKeyEvent *e);
bool Qw_SendChar(HWND h, QKeyEvent *e);
int Qw_KeyToVk(const QKeyEvent *e);

// It sends WM_SIZE, if the size of the window was changed
void Qw_SyncSize(HWND h);
HWND Qw_MainOf(const QObject *w); // main window that contains (w), or NULL
QRect Qw_ScreenRect(HWND h);      // work area of the monitor
void Qw_WindowWasClosed(HWND h);  // user has pressed the close button

// default procedures of the controls
bool Qw_ControlProc(HWND h, UINT msg, WPARAM w, LPARAM l, LRESULT &result);
bool Qw_ComboExProc(HWND h, UINT msg, WPARAM w, LPARAM l, LRESULT &result);
bool Qw_ToolbarProc(HWND h, UINT msg, WPARAM w, LPARAM l, LRESULT &result);
bool Qw_RebarProc(HWND h, UINT msg, WPARAM w, LPARAM l, LRESULT &result);
bool Qw_StatusProc(HWND h, UINT msg, WPARAM w, LPARAM l, LRESULT &result);
bool Qw_DialogDefProc(HWND h, UINT msg, WPARAM w, LPARAM l, LRESULT &result);
LRESULT Qw_DialogProc(HWND h, UINT msg, WPARAM w, LPARAM l);

// creation of the controls. className is Windows name of the class
HWND Qw_CreateControl(const QString &className, const QString &text, LONG_PTR style, LONG_PTR exStyle,
    const QRect &rect, HWND parent, int id);
HWND Qw_CreateList(QWidget *parentWidget, HWND parent, int id, LONG_PTR style);
HWND Qw_CreateComboEx(QWidget *parentWidget, HWND parent, int id);
HWND Qw_CreateToolbar(QWidget *parentWidget, HWND parent, int id, LONG_PTR style);
HWND Qw_CreateRebar(QWidget *parentWidget, HWND parent, int id);
HWND Qw_CreateStatus(QWidget *parentWidget, HWND parent, int id);
void Qw_ListSetStyle(HWND h, LONG_PTR style);
void Qw_ListSetRedraw(HWND h, bool redraw);
void Qw_RebarParentResized(HWND parent);
bool Qw_ToolbarGetButtonText(QString &s);

QString Qw_GetText(HWND h);
void Qw_SetText(HWND h, const QString &s);

// style
enum EQwColor
{
  kQwColor_Highlight = 0x0078D7,
  kQwColor_Face = 0xF0F0F0
};
QFont Qw_FontUi();     // Segoe UI 9
QFont Qw_FontDialog(); // Tahoma 8 (MS Shell Dlg)
QFont Qw_FontFixed();
void Qw_InitStyle();
extern bool g_QwShowMnemonics;
extern bool g_QwShowFocus;
void Qw_DrawFocusRect(QPainter *p, const QRect &r);
void Qw_DrawIconTinted(QPainter *p, const QRect &r, const QPixmap &pix, bool selected);

// icons
struct HICON__ { QIcon Icon; int Size; bool Shared; };
struct HBITMAP__ { QImage Image; };
struct HIMAGELIST__
{
  int Cx, Cy;
  bool IsSystem;
  bool IsSmall;
  QList<QPixmap> Items;
};
QPixmap Qw_ImageListPixmap(HIMAGELIST list, int index);
QPixmap Qw_UpFolderPixmap();
QIcon Qw_AppIcon();
QIcon Qw_LoadIco(const QString &resPath);
int Qw_GetIconIndex(const wchar_t *path, DWORD attrib);
int Qw_SysIconIndex(const char *name);
QPixmap Qw_MessageIcon(UINT type);

// menu
void Qw_FillMenuBar(QMenuBar *bar, HMENU menu, HWND owner);

// top level windows
QMenuBar *Qw_GetMenuBar(HWND h);
QWidget *Qw_OwnerWidget(HWND h);  // top level widget that can be parent of a dialog
void Qw_PlaceDialog(QWidget *w, QWidget *owner);
HWND Qw_CreateDialogWindow(int templateId, HWND parent, DLGPROC proc, LPARAM param,
    const wchar_t *title, QWidget *pageParent);

// GUI thread
extern QObject *g_QwDispatcher;
bool Qw_IsGuiThread();
// it waits for the end of (f)
void Qw_RunInGuiThread(const std::function<void()> &f);

template <class F> auto Qw_OnGui(F f) -> decltype(f())
{
  if (Qw_IsGuiThread())
    return f();
  if constexpr (std::is_void<decltype(f())>::value)
    Qw_RunInGuiThread([&]() { f(); });
  else
  {
    decltype(f()) res {};
    Qw_RunInGuiThread([&]() { res = f(); });
    return res;
  }
}

#define QW_GUI(expr)  { if (!Qw_IsGuiThread()) return Qw_OnGui([&]() { return expr; }); }

#endif
