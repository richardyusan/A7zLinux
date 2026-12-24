// QwCore.cpp : windows, messages, timers, focus and calls from other threads

#include <atomic>

#include <QtCore/QCoreApplication>
#include <QtCore/QMutex>
#include <QtCore/QTimer>
#include <QtCore/QWaitCondition>
#include <QtGui/QKeyEvent>
#include <QtGui/QScreen>
#include <QtGui/QWindow>
#include <QtWidgets/QApplication>
#include <QtWidgets/QMenuBar>

#include <deque>

#include "QwImpl.h"
#include "QwTheme.h"

#include "../Common/StringConvert.h"
#include "../7zip/UI/FileManager/resource.h"

QObject *g_QwDispatcher;

static QHash<const QObject *, HWND> g_Handles;
static bool g_DefProcWasCalled;
static HWND g_Capture;
static bool g_QuitWasPosted;
static int g_QuitCode;
static bool g_RightCtrl;

struct CWndClass
{
  WNDPROC Proc;
  HCURSOR Cursor;
  HICON Icon;
  int MenuId;
};

static QHash<QString, CWndClass> g_Classes;

// ---------- strings ----------

int Qw_CopyStr(const QString &src, wchar_t *dest, int maxCount)
{
  if (maxCount <= 0)
    return 0;
  const std::wstring w = src.toStdWString();
  int len = (int)w.size();
  if (len > maxCount - 1)
    len = maxCount - 1;
  wmemcpy(dest, w.c_str(), (size_t)len);
  dest[len] = 0;
  return len;
}

UString Qw_UStr(const QString &s) { return UString(s.toStdWString().c_str()); }

// ---------- calls from another threads ----------

namespace {
struct CCall
{
  const std::function<void()> *Func;
  bool Done;
};
}

static QMutex g_CallsMutex;
static QWaitCondition g_CallsAdded;
static QWaitCondition g_CallsDone;
static std::deque<CCall *> g_Calls;
static bool g_GuiIsClosed;

bool Qw_IsGuiThread()
{
  return !g_QwDispatcher || QThread::currentThread() == g_QwDispatcher->thread();
}

static void ProcessCalls()
{
  for (;;)
  {
    CCall *call;
    {
      QMutexLocker lock(&g_CallsMutex);
      if (g_Calls.empty())
        return;
      call = g_Calls.front();
      g_Calls.pop_front();
    }
    (*call->Func)();
    {
      QMutexLocker lock(&g_CallsMutex);
      call->Done = true;
      g_CallsDone.wakeAll();
    }
  }
}

void Qw_RunInGuiThread(const std::function<void()> &f)
{
  if (Qw_IsGuiThread())
  {
    f();
    return;
  }
  CCall call { &f, false };
  QMutexLocker lock(&g_CallsMutex);
  if (g_GuiIsClosed)
    return;
  g_Calls.push_back(&call);
  g_CallsAdded.wakeAll();
  QMetaObject::invokeMethod(g_QwDispatcher, ProcessCalls, Qt::QueuedConnection);
  while (!call.Done)
    g_CallsDone.wait(&g_CallsMutex);
}

void Qw_CallInGuiThread(void (*func)(void *), void *param)
{
  Qw_RunInGuiThread([=]() { func(param); });
}

void Qw_ProcessCallsFromThreads(unsigned waitMilliseconds)
{
  if (!Qw_IsGuiThread())
    return;
  {
    QMutexLocker lock(&g_CallsMutex);
    if (g_Calls.empty())
      g_CallsAdded.wait(&g_CallsMutex, waitMilliseconds);
  }
  ProcessCalls();
}

// ---------- handles ----------

HWND Qw_NewHandle(EQwKind kind, QWidget *w, HWND parent, int id, LONG_PTR style)
{
  HWND h = new HWND__;
  h->Kind = kind;
  h->Alive = true;
  h->Destroying = false;
  h->W = w;
  h->Client = w;
  h->Id = id;
  h->Parent = parent;
  h->Proc = DefWindowProcW;
  h->DlgProc = NULL;
  h->UserData = 0;
  h->MsgResult = 0;
  h->Style = style;
  h->ExStyle = 0;
  h->Menu = NULL;
  g_Handles.insert(w, h);
  if (parent)
    parent->Children.append(h);
  QObject::connect(w, &QObject::destroyed, w, [w, h]()
  {
    g_Handles.remove(w);
    h->Alive = false;
    if (h->Parent)
      h->Parent->Children.removeOne(h);
    for (QTimer *t: std::as_const(h->Timers))
      t->deleteLater();
    h->Timers.clear();
  });
  return h;
}

HWND Qw_FromWidget(const QObject *w) { return g_Handles.value(w, NULL); }

HWND Qw_FromWidgetOrParent(const QObject *w)
{
  for (; w; w = w->parent())
    if (HWND h = Qw_FromWidget(w))
      return h;
  return NULL;
}

HWND Qw_MainOf(const QObject *w)
{
  const QWidget *widget = qobject_cast<const QWidget *>(w);
  if (!widget)
    return NULL;
  HWND h = Qw_FromWidget(widget->window());
  return h && h->Kind == kQw_Main ? h : NULL;
}

// ---------- messages ----------

LRESULT Qw_Send(HWND h, UINT msg, WPARAM w, LPARAM l)
{
  if (!Qw_IsAlive(h) || !h->Proc)
    return 0;
  return h->Proc(h, msg, w, l);
}

LRESULT SendMessageW(HWND h, UINT msg, WPARAM w, LPARAM l)
{
  if (!h || !h->Alive)
    return 0;
  QW_GUI(Qw_Send(h, msg, w, l))
  return Qw_Send(h, msg, w, l);
}

BOOL PostMessageW(HWND h, UINT msg, WPARAM w, LPARAM l)
{
  if (!h || !h->Alive || !g_QwDispatcher)
    return FALSE;
  return QMetaObject::invokeMethod(g_QwDispatcher, [=]() { Qw_Send(h, msg, w, l); }, Qt::QueuedConnection);
}

LRESULT CallWindowProcW(WNDPROC proc, HWND h, UINT msg, WPARAM w, LPARAM l)
{
  return (proc ? proc : DefWindowProcW)(h, msg, w, l);
}

LRESULT SendDlgItemMessageW(HWND h, int id, UINT msg, WPARAM w, LPARAM l)
{
  return SendMessageW(GetDlgItem(h, id), msg, w, l);
}

void Qw_Command(HWND ctl, unsigned code)
{
  if (Qw_IsAlive(ctl))
    Qw_Send(ctl->Parent, WM_COMMAND, MAKEWPARAM(ctl->Id, code), (LPARAM)ctl);
}

LRESULT Qw_Notify(HWND ctl, NMHDR &hdr, UINT code)
{
  if (!Qw_IsAlive(ctl))
    return 0;
  hdr.hwndFrom = ctl;
  hdr.idFrom = (UINT_PTR)(unsigned)ctl->Id;
  hdr.code = code;
  return Qw_Send(ctl->Parent, WM_NOTIFY, hdr.idFrom, (LPARAM)&hdr);
}

LRESULT DefWindowProcW(HWND h, UINT msg, WPARAM w, LPARAM l)
{
  if (!h || !h->Alive)
    return 0;
  g_DefProcWasCalled = true;
  LRESULT res = 0;
  switch (msg)
  {
    case WM_SETTEXT:
      Qw_SetText(h, Qw_Str((const wchar_t *)l));
      return TRUE;
    case WM_CLOSE:
      if (h->Kind == kQw_Dialog || h->Kind == kQw_Sheet)
        break;
      DestroyWindow(h);
      return 0;
    case WM_SETREDRAW:
      if (h->Kind == kQw_List)
        Qw_ListSetRedraw(h, w != 0);
      else
        h->W->setUpdatesEnabled(w != 0);
      return 0;
    case WM_SETICON:
      if (l && h->W->isWindow())
        h->W->setWindowIcon(((HICON)l)->Icon);
      return 0;
    case Z7_QW_WM_UPDATEUISTATE:
      if (HIWORD(w) & 1) g_QwShowFocus = (LOWORD(w) == 2);
      if (HIWORD(w) & 2) g_QwShowMnemonics = (LOWORD(w) == 2);
      h->W->window()->update();
      return 0;
  }
  switch (h->Kind)
  {
    case kQw_ComboEx: if (Qw_ComboExProc(h, msg, w, l, res)) return res; break;
    case kQw_Toolbar: if (Qw_ToolbarProc(h, msg, w, l, res)) return res; break;
    case kQw_Rebar:   if (Qw_RebarProc(h, msg, w, l, res)) return res; break;
    case kQw_Status:  if (Qw_StatusProc(h, msg, w, l, res)) return res; break;
    case kQw_Dialog:
    case kQw_Sheet:   if (Qw_DialogDefProc(h, msg, w, l, res)) return res; break;
    case kQw_Main:
    case kQw_Generic: break;
    default:          if (Qw_ControlProc(h, msg, w, l, res)) return res; break;
  }
  switch (msg)
  {
    case WM_CONTEXTMENU:
      // default procedure sends the message to parent
      if (h->Parent && h->Kind != kQw_Dialog)
        return Qw_Send(h->Parent, msg, w, l);
      break;
  }
  return 0;
}

// ---------- keyboard ----------

int Qw_KeyToVk(const QKeyEvent *e)
{
  const int key = e->key();
  const bool pad = (e->modifiers() & Qt::KeypadModifier) != 0;
  const quint32 scan = e->nativeScanCode(); // it's evdev code + 8
  if (key >= Qt::Key_F1 && key <= Qt::Key_F24)
    return VK_F1 + (key - Qt::Key_F1);
  if (pad)
  {
    if (key >= Qt::Key_0 && key <= Qt::Key_9)
      return 0x60 + (key - Qt::Key_0);
    switch (key)
    {
      case Qt::Key_Asterisk: return VK_MULTIPLY;
      case Qt::Key_Plus: return VK_ADD;
      case Qt::Key_Minus: return VK_SUBTRACT;
      case Qt::Key_Slash: return VK_DIVIDE;
      case Qt::Key_Period:
      case Qt::Key_Comma: return VK_DECIMAL;
    }
  }
  switch (key)
  {
    case Qt::Key_Backspace: return VK_BACK;
    case Qt::Key_Tab:
    case Qt::Key_Backtab:   return VK_TAB;
    case Qt::Key_Return:
    case Qt::Key_Enter:     return VK_RETURN;
    case Qt::Key_Shift:     return VK_SHIFT;
    case Qt::Key_Control:   return VK_CONTROL;
    case Qt::Key_Alt:       return VK_MENU;
    case Qt::Key_Escape:    return VK_ESCAPE;
    case Qt::Key_Space:     return VK_SPACE;
    case Qt::Key_PageUp:    return VK_PRIOR;
    case Qt::Key_PageDown:  return VK_NEXT;
    case Qt::Key_End:       return VK_END;
    case Qt::Key_Home:      return VK_HOME;
    case Qt::Key_Left:      return VK_LEFT;
    case Qt::Key_Up:        return VK_UP;
    case Qt::Key_Right:     return VK_RIGHT;
    case Qt::Key_Down:      return VK_DOWN;
    case Qt::Key_Insert:    return VK_INSERT;
    case Qt::Key_Delete:    return VK_DELETE;
    case Qt::Key_Menu:      return VK_APPS;
  }
  if (key >= Qt::Key_A && key <= Qt::Key_Z)
    return key;
  // the row of digits: the character depends from Shift key
  if (scan >= 10 && scan <= 19 && !pad)
    return scan == 19 ? '0' : '1' + (int)(scan - 10);
  if (key >= Qt::Key_0 && key <= Qt::Key_9)
    return key;
  if (key > 0x7F && key < 0x1000000)
  {
    // non-Latin keyboard layout. We use the position of the key in QWERTY
    static const char * const k_Rows[] = { "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM" };
    static const unsigned k_Start[] = { 24, 38, 52 };
    for (unsigned i = 0; i < 3; i++)
      if (scan >= k_Start[i] && scan < k_Start[i] + strlen(k_Rows[i]))
        return k_Rows[i][scan - k_Start[i]];
  }
  switch (key)
  {
    case Qt::Key_Semicolon: case Qt::Key_Colon: return VK_OEM_1;
    case Qt::Key_Plus: case Qt::Key_Equal: return VK_OEM_PLUS;
    case Qt::Key_Minus: case Qt::Key_Underscore: return VK_OEM_MINUS;
    case Qt::Key_Comma: case Qt::Key_Less: return VK_OEM_COMMA;
    case Qt::Key_Period: case Qt::Key_Greater: return VK_OEM_PERIOD;
    case Qt::Key_Slash: case Qt::Key_Question: return VK_OEM_2;
    case Qt::Key_AsciiTilde: case Qt::Key_QuoteLeft: return VK_OEM_3;
    case Qt::Key_Backslash: case Qt::Key_Bar: return VK_OEM_5;
  }
  return 0;
}

static bool SendWithDefCheck(HWND h, UINT msg, WPARAM w, LPARAM l)
{
  const bool prev = g_DefProcWasCalled;
  g_DefProcWasCalled = false;
  Qw_Send(h, msg, w, l);
  const bool res = g_DefProcWasCalled;
  g_DefProcWasCalled = prev;
  return res && Qw_IsAlive(h);
}

bool Qw_SendKey(HWND h, QKeyEvent *e)
{
  const int vk = Qw_KeyToVk(e);
  const bool alt = (e->modifiers() & Qt::AltModifier) != 0 && !(e->modifiers() & Qt::ControlModifier);
  const bool extended = (vk == VK_DIVIDE);
  const LPARAM l = 1 | ((LPARAM)vk << 16) | (extended ? 0x1000000 : 0) | (alt ? ((LPARAM)1 << 29) : 0);
  if (vk != 0)
    if (!SendWithDefCheck(h, alt ? WM_SYSKEYDOWN : WM_KEYDOWN, (WPARAM)vk, l))
      return false;
  return true;
}

bool Qw_SendChar(HWND h, QKeyEvent *e)
{
  const int vk = Qw_KeyToVk(e);
  const bool alt = (e->modifiers() & Qt::AltModifier) != 0 && !(e->modifiers() & Qt::ControlModifier);
  const LPARAM l = 1 | ((LPARAM)vk << 16) | (vk == VK_DIVIDE ? 0x1000000 : 0) | (alt ? ((LPARAM)1 << 29) : 0);
  uint c = 0;
  switch (vk)
  {
    case VK_TAB: c = 9; break;
    case VK_RETURN: c = 13; break;
    case VK_ESCAPE: c = 27; break;
    case VK_BACK: c = 8; break;
    default:
    {
      const auto s = e->text().toUcs4();
      if (!s.isEmpty())
        c = s[0];
    }
  }
  if (c == 0)
    return true;
  return SendWithDefCheck(h, alt ? WM_SYSCHAR : WM_CHAR, c, l);
}

SHORT GetKeyState(int vk)
{
  const Qt::KeyboardModifiers m = QGuiApplication::keyboardModifiers();
  bool down = false;
  switch (vk)
  {
    case VK_SHIFT: down = (m & Qt::ShiftModifier) != 0; break;
    case VK_CONTROL: down = (m & Qt::ControlModifier) != 0; break;
    case VK_MENU: down = (m & Qt::AltModifier) != 0; break;
    case VK_RCONTROL: down = (m & Qt::ControlModifier) != 0 && g_RightCtrl; break;
    case VK_LCONTROL: down = (m & Qt::ControlModifier) != 0 && !g_RightCtrl; break;
  }
  return down ? (SHORT)0x8000 : (SHORT)0;
}

// WM_CHAR message contains virtual key instead of scan code in our implementation
UINT MapVirtualKey(UINT code, UINT) { return code; }

// ---------- application ----------

// time of X server for last action of user
std::atomic<quint64> g_QwLastInputTime(0);

namespace {
class CAppFilter: public QObject
{
public:
  bool eventFilter(QObject *obj, QEvent *event) override
  {
    if (event->isInputEvent())
      if (const quint64 t = static_cast<QInputEvent *>(event)->timestamp())
        g_QwLastInputTime = t;
    if (event->type() == QEvent::KeyPress || event->type() == QEvent::KeyRelease)
    {
      QKeyEvent *e = static_cast<QKeyEvent *>(event);
      if (e->key() == Qt::Key_Control)
      {
        const bool right = (e->nativeScanCode() == 105);
        if (event->type() == QEvent::KeyPress)
          g_RightCtrl = right;
        else if (right)
          g_RightCtrl = false;
      }
      if (event->type() == QEvent::KeyPress && obj->isWidgetType())
      {
        QWidget *w = static_cast<QWidget *>(obj);
        const int key = e->key();
        if (key == Qt::Key_Alt && !g_QwShowMnemonics)
        {
          g_QwShowMnemonics = true;
          w->window()->update();
          for (QWidget *c: w->window()->findChildren<QWidget *>())
            c->update();
        }
        if (!g_QwShowFocus && (key == Qt::Key_Tab || key == Qt::Key_Backtab
            || key == Qt::Key_Up || key == Qt::Key_Down || key == Qt::Key_Left || key == Qt::Key_Right))
        {
          g_QwShowFocus = true;
          for (QWidget *c: w->window()->findChildren<QWidget *>())
            c->update();
        }
        // it's the table of accelerators from resource.rc
        if (HWND main = Qw_MainOf(w))
          if (!QApplication::activePopupWidget())
        {
          const Qt::KeyboardModifiers m = e->modifiers() &
              (Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier);
          int cmd = 0;
          if (key == Qt::Key_F1 && m == Qt::NoModifier)
            cmd = IDM_HELP_CONTENTS;
          else if (key == Qt::Key_F12 && m == Qt::AltModifier)
            cmd = IDM_FOLDERS_HISTORY;
          if (cmd != 0)
          {
            Qw_Send(main, WM_COMMAND, MAKEWPARAM(cmd, 1), 0);
            return true;
          }
        }
      }
    }
    return false;
  }
};

class CDispatcher: public QObject {};
}

static UStringVector g_Args;

void Qw_GetCommandArgs(UStringVector &args) { args = g_Args; }

// it must be called outside of namespaces, because our code is in static library
static void InitResources() { Q_INIT_RESOURCE(a7zlinux); }

Qw_EarlyMain g_QwEarlyMain = NULL;

int Qw_Main(int argc, char **argv, int (*func)())
{
  // file names are UTF-8, and the numbers must be in "C" format
  if (!setlocale(LC_CTYPE, ""))
    setlocale(LC_CTYPE, "C.UTF-8");
  if (g_QwEarlyMain)
  {
    int res = 0;
    if (g_QwEarlyMain(argc, argv, res))
      return res;
  }

  /* 7-Zip restores the positions of windows, and it gets the position of drop target.
     It's impossible in Wayland. So we use X11 (XWayland) by default */
  const QByteArray platform = qgetenv("QT_QPA_PLATFORM");
  const QByteArray theme = qgetenv("QT_QPA_PLATFORMTHEME");
  if (const char *d = getenv("DISPLAY"))
    if (*d)
      qputenv("QT_QPA_PLATFORM", platform.isEmpty() ? QByteArray("xcb") : platform);
  // GTK platform theme changes fonts, colors and dialogs. So we don't use it for the look of Windows
  const bool isWindowsLook = Qw_ReadThemeIsWindows();
  if (isWindowsLook)
    qputenv("QT_QPA_PLATFORMTHEME", "");

  for (int i = 1; i < argc; i++)
    g_Args.Add(fs2us(FString(argv[i])));

  int qtArgc = 1;
  QApplication app(qtArgc, argv);
  // another programs that we start must see original variables
  if (platform.isEmpty()) qunsetenv("QT_QPA_PLATFORM");
  if (isWindowsLook)
  {
    if (theme.isEmpty()) qunsetenv("QT_QPA_PLATFORMTHEME"); else qputenv("QT_QPA_PLATFORMTHEME", theme);
  }
  CDispatcher dispatcher;
  g_QwDispatcher = &dispatcher;
  setlocale(LC_NUMERIC, "C");
  InitResources();
  app.setQuitOnLastWindowClosed(false);
  Qw_InitStyle();
  CAppFilter filter;
  app.installEventFilter(&filter);
  const int res = func();
  {
    QMutexLocker lock(&g_CallsMutex);
    g_GuiIsClosed = true;
    for (CCall *call: g_Calls)
      call->Done = true;
    g_Calls.clear();
    g_CallsDone.wakeAll();
  }
  // deferred deletion of windows
  QCoreApplication::sendPostedEvents(NULL, QEvent::DeferredDelete);
  return res;
}

int Qw_RunMessageLoop()
{
  if (!g_QuitWasPosted)
    QApplication::exec();
  return g_QuitCode;
}

void PostQuitMessage(int code)
{
  g_QuitCode = code;
  g_QuitWasPosted = true;
  QMetaObject::invokeMethod(g_QwDispatcher, []() { QCoreApplication::exit(g_QuitCode); }, Qt::QueuedConnection);
}

// ---------- main window and windows without special class ----------

static LPARAM MousePosParam(const QPointF &p) { return MAKELPARAM((int)p.x(), (int)p.y()); }

namespace {

class CClient: public QWidget
{
public:
  CClient(QWidget *parent): QWidget(parent) {}
protected:
  HWND Main() const { return Qw_FromWidget(parentWidget()); }
  void mousePressEvent(QMouseEvent *e) override
  {
    if (e->button() == Qt::LeftButton)
      Qw_Send(Main(), WM_LBUTTONDOWN, MK_LBUTTON, MousePosParam(e->position()));
  }
  void mouseReleaseEvent(QMouseEvent *e) override
  {
    if (e->button() == Qt::LeftButton)
      Qw_Send(Main(), WM_LBUTTONUP, 0, MousePosParam(e->position()));
  }
  void mouseMoveEvent(QMouseEvent *e) override
  {
    Qw_Send(Main(), WM_MOUSEMOVE, (e->buttons() & Qt::LeftButton) ? MK_LBUTTON : 0, MousePosParam(e->position()));
  }
};

class CMainWidget: public QWidget
{
public:
  QMenuBar *Bar;
  CClient *ClientWidget;
  QRect Normal;

  CMainWidget(): QWidget(NULL, Qt::Window)
  {
    Bar = new QMenuBar(this);
    Bar->setNativeMenuBar(false);
    ClientWidget = new CClient(this);
    setAttribute(Qt::WA_DeleteOnClose, false);
  }
  void DoLayout()
  {
    const int h = Bar->actions().isEmpty() ? 0 : qMax(Bar->heightForWidth(width()), Bar->sizeHint().height());
    Bar->setGeometry(0, 0, width(), h);
    ClientWidget->setGeometry(0, h, width(), qMax(height() - h, 0));
    if (HWND wnd = Qw_FromWidget(this))
      Qw_SyncSize(wnd);
  }
protected:
  void resizeEvent(QResizeEvent *) override { DoLayout(); }
  bool event(QEvent *e) override
  {
    if (e->type() == QEvent::LayoutRequest)
      DoLayout();
    return QWidget::event(e);
  }
  void closeEvent(QCloseEvent *e) override
  {
    e->ignore();
    Qw_WindowWasClosed(Qw_FromWidget(this));
  }
  void showEvent(QShowEvent *) override { DoLayout(); }
};

// 7-Zip::Panel
class CGenericWidget: public QWidget
{
public:
  CGenericWidget(QWidget *parent): QWidget(parent) { setCursor(Qt::ArrowCursor); }
protected:
  void resizeEvent(QResizeEvent *) override
  {
    if (HWND h = Qw_FromWidget(this))
      Qw_SyncSize(h);
  }
};

}

void Qw_WindowWasClosed(HWND h)
{
  if (!Qw_IsAlive(h) || h->Destroying)
    return;
  // the window is disabled, if there is modal dialog
  for (QWidget *w: QApplication::topLevelWidgets())
    if (w->isVisible() && w->isModal() && w != h->W
        && (w->windowModality() == Qt::ApplicationModal || h->W->isAncestorOf(w)))
      return;
  PostMessageW(h, WM_CLOSE, 0, 0);
}

void Qw_SyncSize(HWND h)
{
  if (!Qw_IsAlive(h) || !h->Client)
    return;
  const QSize size = h->Client->size();
  if (h->LastSize == size)
    return;
  h->LastSize = size;
  Qw_Send(h, WM_SIZE, h->W->isWindow() && h->W->isMaximized() ? SIZE_MAXIMIZED : SIZE_RESTORED,
      MAKELPARAM(size.width(), size.height()));
}

QMenuBar *Qw_GetMenuBar(HWND h)
{
  if (!Qw_IsAlive(h) || h->Kind != kQw_Main)
    return NULL;
  return static_cast<CMainWidget *>(h->W.data())->Bar;
}

QWidget *Qw_OwnerWidget(HWND h)
{
  if (!Qw_IsAlive(h))
    return NULL;
  QWidget *w = h->W->window();
  return w->isVisible() ? w : NULL;
}

QRect Qw_ScreenRect(HWND h)
{
  QScreen *s = NULL;
  if (Qw_IsAlive(h))
    s = QGuiApplication::screenAt(h->W->window()->geometry().center());
  if (!s)
    s = QGuiApplication::primaryScreen();
  return s ? s->availableGeometry() : QRect(0, 0, 1024, 768);
}

void Qw_PlaceDialog(QWidget *w, QWidget *owner)
{
  QScreen *s = NULL;
  if (owner)
    s = QGuiApplication::screenAt(owner->window()->geometry().center());
  if (!s)
    s = QGuiApplication::screenAt(QCursor::pos());
  if (!s)
    s = QGuiApplication::primaryScreen();
  const QRect area = s ? s->availableGeometry() : QRect(0, 0, 1024, 768);
  const QPoint c = owner ? owner->window()->geometry().center() : area.center();
  QRect r(QPoint(0, 0), w->size());
  r.moveCenter(c);
  r.moveRight(qMin(r.right(), area.right()));
  r.moveBottom(qMin(r.bottom(), area.bottom()));
  r.moveLeft(qMax(r.left(), area.left()));
  r.moveTop(qMax(r.top(), area.top() + 24)); // place for title bar
  w->move(r.topLeft());
}

ATOM RegisterClassW(const WNDCLASSW *wc)
{
  CWndClass c;
  c.Proc = wc->lpfnWndProc;
  c.Cursor = wc->hCursor;
  c.Icon = wc->hIcon;
  c.MenuId = IS_INTRESOURCE(wc->lpszMenuName) ? (int)(ULONG_PTR)wc->lpszMenuName : 0;
  g_Classes.insert(Qw_Str(wc->lpszClassName), c);
  return 1;
}

BOOL GetClassInfoW(HINSTANCE, LPCWSTR name, WNDCLASSW *wc)
{
  const auto it = g_Classes.constFind(Qw_Str(name));
  if (it == g_Classes.constEnd())
    return FALSE;
  memset(wc, 0, sizeof(*wc));
  wc->lpfnWndProc = it->Proc;
  return TRUE;
}

HWND CreateWindowExW(DWORD exStyle, LPCWSTR className, LPCWSTR windowName, DWORD style,
    int x, int y, int width, int height, HWND parent, HMENU menu, HINSTANCE, LPVOID param)
{
  const QString name = Qw_Str(className);
  const int id = (int)(ULONG_PTR)menu;
  QWidget *parentWidget = Qw_IsAlive(parent) ? parent->Client.data() : NULL;
  HWND h = NULL;

  const auto it = g_Classes.constFind(name);
  if (it == g_Classes.constEnd())
  {
    if (name == QLatin1String("SysListView32"))
      h = Qw_CreateList(parentWidget, parent, id, (LONG_PTR)style);
    else if (name == QLatin1String("ComboBoxEx32"))
      h = Qw_CreateComboEx(parentWidget, parent, id);
    else if (name == QLatin1String("ToolbarWindow32"))
      h = Qw_CreateToolbar(parentWidget, parent, id, (LONG_PTR)style);
    else if (name == QLatin1String("ReBarWindow32"))
      h = Qw_CreateRebar(parentWidget, parent, id);
    else
      h = Qw_CreateControl(name, Qw_Str(windowName), (LONG_PTR)style, (LONG_PTR)exStyle,
          QRect(x, y, width, height), parent, id);
    if (!h)
      return NULL;
    h->ExStyle = (LONG_PTR)exStyle;
    h->W->move(x, y);
    if (width > 0 && height > 0 && h->Kind == kQw_List)
      h->W->resize(width, height);
    h->W->setVisible((style & WS_VISIBLE) != 0);
    return h;
  }

  if (style & WS_CHILD)
  {
    QWidget *w = new CGenericWidget(parentWidget);
    h = Qw_NewHandle(kQw_Generic, w, parent, id, (LONG_PTR)style);
    w->setGeometry(x, y, width, height);
  }
  else
  {
    CMainWidget *w = new CMainWidget;
    h = Qw_NewHandle(kQw_Main, w, NULL, 0, (LONG_PTR)style);
    h->Client = w->ClientWidget;
    w->setWindowTitle(Qw_Str(windowName));
    w->setWindowIcon(Qw_AppIcon());
    if (it->Cursor == LoadCursor(NULL, IDC_SIZEWE))
      w->ClientWidget->setCursor(Qt::SizeHorCursor);
    if (x == CW_USEDEFAULT || width == CW_USEDEFAULT)
    {
      const QRect area = Qw_ScreenRect(NULL);
      const QSize size(qMin(area.width() * 3 / 4, 1200), qMin(area.height() * 3 / 4, 800));
      w->setGeometry(QRect(area.center() - QPoint(size.width() / 2, size.height() / 2), size));
    }
    else
      w->setGeometry(x, y, width, height);
    if (it->MenuId != 0)
      SetMenu(h, LoadMenuW(NULL, MAKEINTRESOURCEW(it->MenuId)));
    w->DoLayout();
  }
  h->ExStyle = (LONG_PTR)exStyle;
  h->Proc = it->Proc;

  CREATESTRUCT cs;
  cs.lpCreateParams = param;
  cs.hwndParent = parent;
  Qw_Send(h, WM_NCCREATE, 0, (LPARAM)&cs);
  if (Qw_Send(h, WM_CREATE, 0, (LPARAM)&cs) == -1)
  {
    DestroyWindow(h);
    return NULL;
  }
  if (!Qw_IsAlive(h))
    return NULL;
  // WM_SIZE is sent always after WM_CREATE
  h->LastSize = QSize();
  Qw_SyncSize(h);
  if (style & WS_CHILD)
    if (style & WS_VISIBLE)
      h->W->show();
  return h;
}

static void DestroyHandle(HWND h)
{
  if (!h->Alive)
    return;
  h->Destroying = true;
  Qw_Send(h, WM_DESTROY, 0, 0);
  const QList<HWND> children = h->Children;
  for (HWND c: children)
    DestroyHandle(c);
  for (QTimer *t: std::as_const(h->Timers))
    t->deleteLater();
  h->Timers.clear();
  h->Alive = false;
  if (g_Capture == h)
    g_Capture = NULL;
}

BOOL DestroyWindow(HWND h)
{
  if (!h || !h->Alive)
    return FALSE;
  QW_GUI(DestroyWindow(h))
  if (h->Destroying)
    return FALSE;
  QWidget *w = h->W;
  DestroyHandle(h);
  if (h->Parent)
    h->Parent->Children.removeOne(h);
  if (w)
  {
    g_Handles.remove(w);
    w->hide();
    w->deleteLater();
  }
  return TRUE;
}

BOOL IsWindow(HWND h) { return h && h->Alive; }
BOOL IsWindowEnabled(HWND h) { QW_GUI(IsWindowEnabled(h)) return Qw_IsAlive(h) && h->W->isEnabled(); }
BOOL IsWindowVisible(HWND h) { QW_GUI(IsWindowVisible(h)) return Qw_IsAlive(h) && h->W->isVisible(); }

BOOL EnableWindow(HWND h, BOOL enable)
{
  QW_GUI(EnableWindow(h, enable))
  if (!Qw_IsAlive(h))
    return FALSE;
  const BOOL wasDisabled = !h->W->isEnabled();
  h->W->setEnabled(enable != FALSE);
  return wasDisabled;
}

BOOL ShowWindow(HWND h, int cmd)
{
  QW_GUI(ShowWindow(h, cmd))
  if (!Qw_IsAlive(h))
    return FALSE;
  QWidget *w = h->W;
  const BOOL wasVisible = w->isVisible();
  if (cmd == SW_HIDE)
    w->hide();
  else if (w->isWindow() && cmd == SW_SHOWMAXIMIZED)
  {
    if (h->Kind == kQw_Dialog && !w->isVisible())
      w->setWindowState(w->windowState() | Qt::WindowMaximized);
    else
      w->showMaximized();
  }
  else if (w->isWindow() && cmd == SW_SHOWNORMAL)
    w->showNormal();
  else
    w->show();
  return wasVisible;
}

BOOL UpdateWindow(HWND h)
{
  QW_GUI(UpdateWindow(h))
  if (Qw_IsAlive(h))
    h->W->repaint();
  return TRUE;
}

BOOL InvalidateRect(HWND h, const RECT *, BOOL)
{
  QW_GUI(InvalidateRect(h, NULL, TRUE))
  if (Qw_IsAlive(h))
    h->W->update();
  return TRUE;
}

BOOL MoveWindow(HWND h, int x, int y, int width, int height, BOOL repaint)
{
  QW_GUI(MoveWindow(h, x, y, width, height, repaint))
  if (!Qw_IsAlive(h))
    return FALSE;
  if (h->Kind == kQw_Rebar || h->Kind == kQw_ComboEx)
    height = h->W->height();
  if (h->Kind == kQw_Combo)
    height = h->W->height(); // it's the height of dropped list in Windows
  h->W->setGeometry(x, y, qMax(width, 0), qMax(height, 0));
  switch (h->Kind)
  {
    case kQw_Generic:
    case kQw_Main:
    case kQw_Dialog:
    case kQw_Sheet:
      Qw_SyncSize(h);
      break;
    default: break;
  }
  return TRUE;
}

BOOL SetWindowPos(HWND h, HWND, int x, int y, int cx, int cy, UINT flags)
{
  QW_GUI(SetWindowPos(h, NULL, x, y, cx, cy, flags))
  if (!Qw_IsAlive(h))
    return FALSE;
  QRect r = h->W->geometry();
  if (!(flags & SWP_NOMOVE))
    r.moveTo(x, y);
  if (!(flags & SWP_NOSIZE))
    r.setSize(QSize(cx, cy));
  return MoveWindow(h, r.x(), r.y(), r.width(), r.height(), TRUE);
}

static void SetRect(LPRECT r, const QRect &q)
{
  r->left = q.left();
  r->top = q.top();
  r->right = q.left() + q.width();
  r->bottom = q.top() + q.height();
}

BOOL GetWindowRect(HWND h, LPRECT r)
{
  memset(r, 0, sizeof(*r));
  QW_GUI(GetWindowRect(h, r))
  if (!Qw_IsAlive(h))
    return FALSE;
  QWidget *w = h->W;
  if (w->isWindow())
    SetRect(r, w->geometry());
  else
    SetRect(r, QRect(w->mapToGlobal(QPoint(0, 0)), w->size()));
  return TRUE;
}

BOOL GetClientRect(HWND h, LPRECT r)
{
  memset(r, 0, sizeof(*r));
  QW_GUI(GetClientRect(h, r))
  if (!Qw_IsAlive(h) || !h->Client)
    return FALSE;
  SetRect(r, QRect(QPoint(0, 0), h->Client->size()));
  return TRUE;
}

BOOL ClientToScreen(HWND h, LPPOINT p)
{
  QW_GUI(ClientToScreen(h, p))
  if (!Qw_IsAlive(h))
    return FALSE;
  const QPoint q = h->Client->mapToGlobal(QPoint(p->x, p->y));
  p->x = q.x();
  p->y = q.y();
  return TRUE;
}

BOOL ScreenToClient(HWND h, LPPOINT p)
{
  QW_GUI(ScreenToClient(h, p))
  if (!Qw_IsAlive(h))
    return FALSE;
  const QPoint q = h->Client->mapFromGlobal(QPoint(p->x, p->y));
  p->x = q.x();
  p->y = q.y();
  return TRUE;
}

BOOL IsZoomed(HWND h) { return Qw_IsAlive(h) && h->W->isMaximized(); }

BOOL SetWindowPlacement(HWND h, const WINDOWPLACEMENT *p)
{
  if (!Qw_IsAlive(h))
    return FALSE;
  const RECT &r = p->rcNormalPosition;
  QRect q(r.left, r.top, r.right - r.left, r.bottom - r.top);
  if (h->W->isWindow())
  {
    // the monitor from the previous session can be disconnected
    bool isOK = false;
    for (const QScreen *s: QGuiApplication::screens())
    {
      const QRect i = s->availableGeometry() & q;
      if (i.width() >= 64 && i.height() >= 32)
        isOK = true;
    }
    const QRect area = Qw_ScreenRect(NULL);
    q.setSize(q.size().expandedTo(QSize(160, 120)));
    if (!isOK)
    {
      q.setSize(q.size().boundedTo(area.size()));
      q.moveCenter(area.center());
    }
  }
  h->W->setGeometry(q);
  return ShowWindow(h, (int)p->showCmd), TRUE;
}

BOOL GetWindowPlacement(HWND h, WINDOWPLACEMENT *p)
{
  if (!Qw_IsAlive(h))
    return FALSE;
  p->flags = 0;
  p->showCmd = h->W->isMaximized() ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL;
  QRect r = h->W->geometry();
  if (h->W->isWindow() && h->W->isMaximized())
  {
    const QRect n = h->W->normalGeometry();
    if (n.isValid())
      r = n;
  }
  SetRect(&p->rcNormalPosition, r);
  return TRUE;
}

BOOL SetForegroundWindow(HWND h)
{
  QW_GUI(SetForegroundWindow(h))
  if (!Qw_IsAlive(h))
    return FALSE;
  h->W->window()->raise();
  h->W->window()->activateWindow();
  return TRUE;
}

HWND GetParent(HWND h) { return h ? h->Parent : NULL; }

HWND SetFocus(HWND h)
{
  QW_GUI(SetFocus(h))
  HWND prev = GetFocus();
  if (!Qw_IsAlive(h))
    return prev;
  if (h->Kind == kQw_Main)
    Qw_Send(h, WM_SETFOCUS, 0, 0);
  else
    h->W->setFocus(Qt::OtherFocusReason);
  return prev;
}

HWND GetFocus()
{
  QW_GUI(GetFocus())
  return Qw_FromWidgetOrParent(QApplication::focusWidget());
}

HWND GetCapture() { return g_Capture; }
HWND SetCapture(HWND h) { HWND prev = g_Capture; g_Capture = h; return prev; }
BOOL ReleaseCapture() { g_Capture = NULL; return TRUE; }

BOOL SetWindowTextW(HWND h, LPCWSTR s)
{
  return SendMessageW(h, WM_SETTEXT, 0, (LPARAM)s) != 0;
}

int GetWindowTextLengthW(HWND h)
{
  QW_GUI(GetWindowTextLengthW(h))
  const int len = Qw_IsAlive(h) ? (int)Qw_GetText(h).toStdWString().size() : 0;
  errno = 0; // callers check GetLastError() for empty string
  return len;
}

int GetWindowTextW(HWND h, LPWSTR s, int maxCount)
{
  QW_GUI(GetWindowTextW(h, s, maxCount))
  if (maxCount > 0)
    *s = 0;
  const int len = Qw_IsAlive(h) ? Qw_CopyStr(Qw_GetText(h), s, maxCount) : 0;
  errno = 0;
  return len;
}

LONG_PTR SetWindowLongPtr(HWND h, int index, LONG_PTR v)
{
  if (!h)
    return 0;
  LONG_PTR prev = GetWindowLongPtr(h, index);
  switch (index)
  {
    case GWLP_USERDATA: h->UserData = v; break;
    case GWLP_WNDPROC: h->Proc = (WNDPROC)v; break;
    case DWLP_MSGRESULT: h->MsgResult = v; break;
    case GWL_EXSTYLE: h->ExStyle = v; break;
    case GWL_STYLE:
      h->Style = v;
      if (Qw_IsAlive(h) && h->Kind == kQw_List)
        Qw_ListSetStyle(h, v);
      break;
  }
  return prev;
}

LONG_PTR GetWindowLongPtr(HWND h, int index)
{
  if (!h)
    return 0;
  switch (index)
  {
    case GWLP_USERDATA: return h->UserData;
    case GWLP_WNDPROC: return (LONG_PTR)h->Proc;
    case DWLP_MSGRESULT: return h->MsgResult;
    case GWL_EXSTYLE: return h->ExStyle;
    case GWL_STYLE: return h->Style;
  }
  return 0;
}

// ---------- timers ----------

UINT_PTR SetTimer(HWND h, UINT_PTR id, UINT elapse, TIMERPROC proc)
{
  QW_GUI(SetTimer(h, id, elapse, proc))
  if (!Qw_IsAlive(h))
    return 0;
  QTimer *t = h->Timers.value(id, NULL);
  if (!t)
  {
    t = new QTimer(g_QwDispatcher);
    t->setTimerType(Qt::CoarseTimer);
    QObject::connect(t, &QTimer::timeout, t, [=]()
    {
      if (proc)
        proc(h, WM_TIMER, id, 0);
      else
        Qw_Send(h, WM_TIMER, id, 0);
    });
    h->Timers.insert(id, t);
  }
  t->start((int)elapse);
  return id;
}

BOOL KillTimer(HWND h, UINT_PTR id)
{
  if (!h)
    return FALSE;
  QW_GUI(KillTimer(h, id))
  QTimer *t = h->Timers.take(id);
  if (!t)
    return FALSE;
  t->stop();
  t->deleteLater();
  return TRUE;
}

// ---------- cursor ----------

HCURSOR LoadCursor(HINSTANCE, LPCWSTR id) { return (HCURSOR)id; }

HCURSOR SetCursor(HCURSOR c)
{
  QW_GUI(SetCursor(c))
  static bool isWait = false;
  const HCURSOR waitCursor = LoadCursor(NULL, IDC_WAIT);
  const HCURSOR prev = LoadCursor(NULL, isWait ? IDC_WAIT : IDC_ARROW);
  if (c == waitCursor && !isWait)
  {
    QApplication::setOverrideCursor(Qt::WaitCursor);
    isWait = true;
  }
  else if (c != waitCursor && isWait)
  {
    QApplication::restoreOverrideCursor();
    isWait = false;
  }
  return prev;
}

BOOL GetCursorPos(LPPOINT p)
{
  const QPoint q = QCursor::pos();
  p->x = q.x();
  p->y = q.y();
  return TRUE;
}

// ---------- monitors ----------

BOOL SystemParametersInfo(UINT action, UINT, PVOID p, UINT)
{
  if (action != SPI_GETWORKAREA)
    return FALSE;
  SetRect((LPRECT)p, Qw_ScreenRect(NULL));
  return TRUE;
}

HMONITOR MonitorFromWindow(HWND h, DWORD)
{
  QScreen *s = NULL;
  if (Qw_IsAlive(h))
    s = QGuiApplication::screenAt(h->W->window()->geometry().center());
  if (!s)
    s = QGuiApplication::primaryScreen();
  return (HMONITOR)(void *)s;
}

BOOL GetMonitorInfoA(HMONITOR m, LPMONITORINFO mi)
{
  const QScreen *s = (const QScreen *)(const void *)m;
  if (!s)
    return FALSE;
  SetRect(&mi->rcMonitor, s->geometry());
  SetRect(&mi->rcWork, s->availableGeometry());
  mi->dwFlags = 0;
  return TRUE;
}
