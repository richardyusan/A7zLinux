// QwDialog.cpp : dialogs, property sheets and message boxes

#include <QtCore/QEventLoop>
#include <QtGui/QClipboard>
#include <QtGui/QKeyEvent>
#include <QtGui/QPainter>
#include <QtGui/QScreen>
#include <QtWidgets/QApplication>
#include <QtWidgets/QPlainTextEdit>
#include <QtWidgets/QTabBar>

#include "QwImpl.h"
#include "QwControls.h"
#include "QwTheme.h"
#include "Resources.h"
#include "../7zip/UI/FileManager/LangUtils.h"

namespace {

struct CDialogState
{
  INT_PTR Result = 0;
  bool Ended = false;
  QEventLoop *Loop = NULL;
  bool CloseIsDisabled = false;
};

struct CSheet
{
  const PROPSHEETHEADERW *Header;
  QTabBar *Tabs;
  QWidget *Pane;
  QList<HWND> Pages; // NULL, if the page was not created
  QList<bool> Changed;
  int Cur;
  HWND ApplyButton;
};

const int k_ApplyButtonId = 0x3021;

}

static QHash<HWND, CDialogState *> g_Dialogs;
static QHash<HWND, CSheet *> g_Sheets;


// ---------- window of dialog ----------

static QString MnemonicOf(HWND h)
{
  if (h->Kind == kQw_Static)
  {
    if (h->Style & SS_NOPREFIX)
      return QString();
  }
  else if (h->Kind != kQw_Button)
    return QString();
  const QString s = Qw_GetText(h);
  for (int i = 0; i + 1 < s.size(); i++)
    if (s[i] == QLatin1Char('&'))
    {
      if (s[i + 1] != QLatin1Char('&'))
        return s.mid(i + 1, 1).toUpper();
      i++;
    }
  return QString();
}

static bool CanGetFocus(HWND h)
{
  if (!Qw_IsAlive(h) || !h->W->isEnabled() || !h->W->isVisibleTo(h->W->parentWidget()))
    return false;
  return (h->W->focusPolicy() & Qt::TabFocus) != 0;
}

static void FocusControl(HWND h)
{
  if (!Qw_IsAlive(h))
    return;
  // edit controls select all text for Qt::TabFocusReason
  h->W->setFocus(Qt::TabFocusReason);
  if (QLineEdit *e = qobject_cast<QLineEdit *>(h->W.data()))
    e->selectAll();
  else if (QComboBox *c = qobject_cast<QComboBox *>(h->W.data()))
    if (c->lineEdit())
      c->lineEdit()->selectAll();
}

static bool ProcessMnemonic(HWND dlg, const QString &c)
{
  for (int i = 0; i < dlg->Children.size(); i++)
  {
    HWND h = dlg->Children[i];
    if (!Qw_IsAlive(h) || !h->W->isVisible())
      continue;
    if (h->Kind == kQw_Dialog)
    {
      if (ProcessMnemonic(h, c))
        return true;
      continue;
    }
    if (!h->W->isEnabled() || MnemonicOf(h) != c)
      continue;
    if (h->Kind == kQw_Button)
    {
      CQwButton *b = static_cast<CQwButton *>(h->W.data());
      if (b->Type != BS_GROUPBOX)
      {
        b->setFocus(Qt::ShortcutFocusReason);
        b->click();
        return true;
      }
    }
    for (int k = i + 1; k < dlg->Children.size(); k++)
      if (CanGetFocus(dlg->Children[k]))
      {
        FocusControl(dlg->Children[k]);
        return true;
      }
  }
  return false;
}

static HWND FindDefaultButton(HWND dlg)
{
  for (HWND h: std::as_const(dlg->Children))
    if (Qw_IsAlive(h) && h->Kind == kQw_Button)
    {
      const CQwButton *b = static_cast<const CQwButton *>(h->W.data());
      if (b->Type == BS_PUSHBUTTON && b->IsDefault)
        return h;
    }
  return NULL;
}

namespace {

class CDialogWidget: public QWidget
{
public:
  QString CopyText; // text for Ctrl+C in message box

  CDialogWidget(QWidget *parent, Qt::WindowFlags flags): QWidget(parent, flags)
    { setFont(Qw_FontDialog()); }
protected:
  void resizeEvent(QResizeEvent *) override
  {
    if (HWND h = Qw_FromWidget(this))
      if (isVisible())
        Qw_SyncSize(h);
  }
  void showEvent(QShowEvent *) override
  {
    if (HWND h = Qw_FromWidget(this))
      Qw_SyncSize(h);
    Qw_UpdateDefaultButtons(this);
  }
  void closeEvent(QCloseEvent *e) override
  {
    e->ignore();
    Qw_WindowWasClosed(Qw_FromWidget(this));
  }
  void mousePressEvent(QMouseEvent *e) override { e->accept(); }
  void contextMenuEvent(QContextMenuEvent *e) override { e->accept(); }
  void keyPressEvent(QKeyEvent *e) override;
};

}

void CDialogWidget::keyPressEvent(QKeyEvent *e)
{
  if (!isWindow())
  {
    e->ignore(); // it's property page
    return;
  }
  HWND h = Qw_FromWidget(this);
  if (!h)
    return;
  e->accept();
  const int key = e->key();
  const Qt::KeyboardModifiers m = e->modifiers() & (Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier);
  const QWidget *focus = focusWidget();

  if (key == Qt::Key_F1)
  {
    Qw_Send(h, WM_HELP, 0, 0);
    return;
  }
  if (key == Qt::Key_Escape)
  {
    HWND c = GetDlgItem(h, IDCANCEL);
    if (!Qw_IsAlive(c) || c->W->isEnabled())
      Qw_Send(h, WM_COMMAND, IDCANCEL, (LPARAM)c);
    return;
  }
  if (key == Qt::Key_Return || key == Qt::Key_Enter)
  {
    if (e->isAutoRepeat())
      return;
    HWND b = Qw_FromWidget(focus);
    if (!b || b->Kind != kQw_Button || static_cast<CQwButton *>(b->W.data())->Type != BS_PUSHBUTTON)
      b = FindDefaultButton(h);
    if (b)
    {
      if (b->W->isEnabled())
        static_cast<CQwButton *>(b->W.data())->click();
    }
    else
      Qw_Send(h, WM_COMMAND, IDOK, 0);
    return;
  }
  if (key == Qt::Key_Tab && m == Qt::ControlModifier && g_Sheets.contains(h))
  {
    QTabBar *t = g_Sheets.value(h)->Tabs;
    t->setCurrentIndex((t->currentIndex() + 1) % t->count());
    return;
  }
  if (m == Qt::ControlModifier && (key == Qt::Key_C || key == Qt::Key_Insert) && !CopyText.isEmpty())
  {
    QApplication::clipboard()->setText(CopyText);
    return;
  }
  const bool alt = (m == Qt::AltModifier);
  const bool inText = qobject_cast<const QLineEdit *>(focus) || qobject_cast<const QPlainTextEdit *>(focus)
      || (qobject_cast<const QComboBox *>(focus));
  if (alt || (m == Qt::NoModifier && !inText))
  {
    QString c;
    if (key > 0x20 && key < 0x1000000)
      c = QString(QChar(key)).toUpper();
    if (!c.isEmpty() && ProcessMnemonic(h, c))
      return;
    const QString t = e->text().toUpper();
    if (!t.isEmpty() && t != c)
      ProcessMnemonic(h, t);
  }
}

// ---------- procedures ----------

LRESULT Qw_DialogProc(HWND h, UINT msg, WPARAM w, LPARAM l)
{
  if (h->DlgProc)
  {
    h->MsgResult = 0;
    const INT_PTR res = h->DlgProc(h, msg, w, l);
    if (msg == WM_INITDIALOG)
      return res;
    if (res)
      return h->MsgResult;
    if (!h->Alive)
      return 0;
  }
  return DefWindowProcW(h, msg, w, l);
}

static LRESULT SheetNotify(HWND sheet, HWND page, UINT code)
{
  PSHNOTIFY n;
  memset(&n, 0, sizeof(n));
  n.hdr.hwndFrom = sheet;
  n.hdr.code = code;
  return Qw_Send(page, WM_NOTIFY, 0, (LPARAM)&n);
}

static bool SheetSelect(HWND h, int index)
{
  CSheet *s = g_Sheets.value(h);
  if (!s || index == s->Cur)
    return true;
  if (s->Cur >= 0)
  {
    HWND cur = s->Pages[s->Cur];
    if (SheetNotify(h, cur, PSN_KILLACTIVE))
      return false;
    cur->W->hide();
  }
  HWND page = s->Pages[index];
  if (!page)
  {
    const PROPSHEETPAGEW &p = s->Header->ppsp[index];
    page = Qw_CreateDialogWindow((int)(ULONG_PTR)p.pszTemplate, h, p.pfnDlgProc, (LPARAM)&p, NULL, s->Pane);
    s->Pages[index] = page;
  }
  s->Cur = index;
  if (!page)
    return true;
  SheetNotify(h, page, PSN_SETACTIVE);
  page->W->show();
  return true;
}

static bool SheetApply(HWND h)
{
  CSheet *s = g_Sheets.value(h);
  HWND cur = s->Pages.value(s->Cur);
  if (cur && SheetNotify(h, cur, PSN_KILLACTIVE))
    return false;
  for (int i = 0; i < s->Pages.size(); i++)
  {
    HWND page = s->Pages[i];
    if (!page)
      continue;
    const LRESULT res = SheetNotify(h, page, PSN_APPLY);
    if (res == PSNRET_INVALID || res == PSNRET_INVALID_NOCHANGEPAGE)
    {
      if (res == PSNRET_INVALID)
        s->Tabs->setCurrentIndex(i);
      return false;
    }
    s->Changed[i] = false;
  }
  EnableWindow(s->ApplyButton, FALSE);
  return true;
}

static void SheetCommand(HWND h, int id)
{
  CSheet *s = g_Sheets.value(h);
  switch (id)
  {
    case IDOK:
      if (SheetApply(h))
        EndDialog(h, 1);
      break;
    case IDCANCEL:
      for (HWND page: std::as_const(s->Pages))
        if (page)
          SheetNotify(h, page, PSN_RESET);
      EndDialog(h, 0);
      break;
    case k_ApplyButtonId:
      if (SheetApply(h))
        if (HWND cur = s->Pages.value(s->Cur))
          SheetNotify(h, cur, PSN_SETACTIVE);
      break;
    case IDHELP:
      if (HWND cur = s->Pages.value(s->Cur))
        SheetNotify(h, cur, PSN_HELP);
      break;
  }
}

bool Qw_DialogDefProc(HWND h, UINT msg, WPARAM w, LPARAM l, LRESULT &)
{
  switch (msg)
  {
    case WM_CLOSE:
    {
      const CDialogState *state = g_Dialogs.value(h);
      if (state && state->CloseIsDisabled)
        return true;
      HWND c = GetDlgItem(h, IDCANCEL);
      if (!Qw_IsAlive(c) || c->W->isEnabled())
        Qw_Send(h, WM_COMMAND, IDCANCEL, (LPARAM)c);
      return true;
    }
    case WM_COMMAND:
      if (h->Kind == kQw_Sheet)
        SheetCommand(h, LOWORD(w));
      return true;
    case WM_HELP:
      if (h->Kind == kQw_Sheet)
        SheetCommand(h, IDHELP);
      return true;
    case DM_SETDEFID:
    {
      for (HWND c: std::as_const(h->Children))
        if (Qw_IsAlive(c) && c->Kind == kQw_Button)
        {
          CQwButton *b = static_cast<CQwButton *>(c->W.data());
          b->IsDefault = (c->Id == (int)w);
          Qw_UpdateDefaultButtons(b);
        }
      return true;
    }
    case WM_NEXTDLGCTL:
    {
      if (LOWORD(l))
        FocusControl((HWND)w);
      else
        FocusControl(GetNextDlgTabItem(h, GetFocus(), w != 0));
      return true;
    }
  }
  return false;
}

HWND Qw_CreateDialogWindow(int templateId, HWND parent, DLGPROC proc, LPARAM param,
    const wchar_t *title, QWidget *pageParent)
{
  const CQwDlgTemplate *t = g_QwDialogs;
  for (; t->Items; t++)
    if (t->Id == templateId)
      break;
  if (!t->Items)
    return NULL;

  Qt::WindowFlags flags;
  QWidget *owner = pageParent;
  if (!pageParent)
  {
    owner = Qw_OwnerWidget(parent);
    parent = owner ? Qw_FromWidget(owner) : NULL;
    flags = Qt::Dialog | Qt::CustomizeWindowHint | Qt::WindowTitleHint | Qt::WindowSystemMenuHint | Qt::WindowCloseButtonHint;
    if (t->Style & WS_MINIMIZEBOX)
      flags |= Qt::WindowMinimizeButtonHint;
    if (t->Style & WS_MAXIMIZEBOX)
      flags |= Qt::WindowMaximizeButtonHint;
  }
  CDialogWidget *w = new CDialogWidget(owner, flags);
  HWND h = Qw_NewHandle(kQw_Dialog, w, parent, -0x7000, (LONG_PTR)t->Style);
  h->Proc = Qw_DialogProc;
  h->DlgProc = proc;
  w->setWindowTitle(title ? Qw_Str(title) : Qw_Str(t->Caption));
  if (!pageParent)
    w->setWindowIcon(Qw_AppIcon());
  w->resize(Qw_UnitsX(t->W), Qw_UnitsY(t->H));

  for (const CQwDlgItem *i = t->Items; i->Class; i++)
  {
    const int x = Qw_UnitsX(i->X);
    const int y = Qw_UnitsY(i->Y);
    HWND c = Qw_CreateControl(Qw_Str(i->Class), Qw_Str(i->Text), (LONG_PTR)(i->Style | WS_CHILD | WS_VISIBLE), 0,
        QRect(x, y, Qw_UnitsX(i->W), Qw_UnitsY(i->H)), h, i->Id);
    if (c)
      c->W->show();
  }
  if (!pageParent)
  {
    Qw_PlaceDialog(w, owner);
    g_QwShowMnemonics = false;
  }
  const HWND first = GetNextDlgTabItem(h, NULL, FALSE);
  if (Qw_Send(h, WM_INITDIALOG, (WPARAM)first, param))
    if (Qw_IsAlive(h) && !w->focusWidget())
      FocusControl(first);
  if (!Qw_IsAlive(h))
    return NULL;
  if (pageParent)
    w->move(0, 0);
  return h;
}

static INT_PTR RunDialog(HWND h, CDialogState &state)
{
  QWidget *w = h->W;
  if (!state.Ended)
  {
    if (!(h->Style & WS_THICKFRAME))
      w->setFixedSize(w->size());
    else
      w->setMinimumSize(qMin(w->width(), 200), qMin(w->height(), 100));
    w->setWindowModality(w->parentWidget() ? Qt::WindowModal : Qt::ApplicationModal);
    Qw_UpdateDefaultButtons(w);
    QEventLoop loop;
    state.Loop = &loop;
    QObject::connect(w, &QObject::destroyed, &loop, &QEventLoop::quit);
    w->show();
    w->activateWindow();
    Qw_SyncSize(h);
    if (!state.Ended)
      loop.exec();
    state.Loop = NULL;
  }
  if (h->Alive)
    DestroyWindow(h);
  g_Dialogs.remove(h);
  return state.Result;
}

HWND CreateDialogParamW(HINSTANCE, LPCWSTR templ, HWND parent, DLGPROC proc, LPARAM param)
{
  QW_GUI(CreateDialogParamW(NULL, templ, parent, proc, param))
  HWND h = Qw_CreateDialogWindow((int)(ULONG_PTR)templ, parent, proc, param, NULL, NULL);
  if (h)
    h->W->show();
  return h;
}

namespace {

/* EndDialog() can be called from WM_INITDIALOG. So the state of the dialog
   must be registered before the call of real dialog procedure */
struct CCreator
{
  CDialogState *State;
  DLGPROC RealProc;
  CCreator *Prev;
};

}

static CCreator *g_Creator;

static INT_PTR CreatorProc(HWND h, UINT msg, WPARAM w, LPARAM l)
{
  CCreator *c = g_Creator;
  if (msg != WM_INITDIALOG || !c)
    return FALSE;
  g_Creator = c->Prev;
  g_Dialogs.insert(h, c->State);
  h->DlgProc = c->RealProc;
  return h->DlgProc(h, msg, w, l);
}

INT_PTR DialogBoxParamW(HINSTANCE, LPCWSTR templ, HWND parent, DLGPROC proc, LPARAM param)
{
  QW_GUI(DialogBoxParamW(NULL, templ, parent, proc, param))
  CDialogState state;
  CCreator creator;
  creator.State = &state;
  creator.RealProc = proc;
  creator.Prev = g_Creator;
  g_Creator = &creator;
  HWND h = Qw_CreateDialogWindow((int)(ULONG_PTR)templ, parent, CreatorProc, param, NULL, NULL);
  if (!h)
  {
    g_Creator = creator.Prev;
    return -1;
  }
  return RunDialog(h, state);
}

BOOL EndDialog(HWND h, INT_PTR result)
{
  QW_GUI(EndDialog(h, result))
  CDialogState *state = g_Dialogs.value(h);
  if (!state)
    return FALSE;
  if (!state->Ended)
  {
    state->Ended = true;
    state->Result = result;
    if (state->Loop)
      state->Loop->quit();
  }
  return TRUE;
}

// ---------- items ----------

HWND GetDlgItem(HWND h, int id)
{
  QW_GUI(GetDlgItem(h, id))
  if (h)
    for (HWND c: std::as_const(h->Children))
      if (c->Id == id)
        return c;
  return NULL;
}

BOOL SetDlgItemTextW(HWND h, int id, LPCWSTR s) { return SetWindowTextW(GetDlgItem(h, id), s); }
BOOL SetDlgItemTextA(HWND h, int id, LPCSTR s)
{
  return SetWindowTextW(GetDlgItem(h, id), QString::fromUtf8(s).toStdWString().c_str());
}
UINT GetDlgItemTextW(HWND h, int id, LPWSTR s, int maxCount) { return (UINT)GetWindowTextW(GetDlgItem(h, id), s, maxCount); }

BOOL SetDlgItemInt(HWND h, int id, UINT value, BOOL isSigned)
{
  const QString s = isSigned ? QString::number((int)value) : QString::number(value);
  return SetDlgItemTextW(h, id, s.toStdWString().c_str());
}

UINT GetDlgItemInt(HWND h, int id, BOOL *translated, BOOL isSigned)
{
  wchar_t s[64];
  GetDlgItemTextW(h, id, s, 64);
  bool ok = false;
  const QString q = Qw_Str(s).trimmed();
  const UINT v = isSigned ? (UINT)q.toInt(&ok) : q.toUInt(&ok);
  if (translated)
    *translated = ok;
  return ok ? v : 0;
}

HWND GetNextDlgTabItem(HWND h, HWND ctl, BOOL previous)
{
  QW_GUI(GetNextDlgTabItem(h, ctl, previous))
  if (!Qw_IsAlive(h) || h->Children.isEmpty())
    return NULL;
  const int n = (int)h->Children.size();
  int pos = ctl ? (int)h->Children.indexOf(ctl) : (previous ? n : -1);
  for (int i = 0; i < n; i++)
  {
    pos += previous ? -1 : 1;
    pos = (pos + n) % n;
    HWND c = h->Children[pos];
    if ((c->Style & WS_TABSTOP) && CanGetFocus(c))
      return c;
  }
  return NULL;
}

HWND GetNextDlgGroupItem(HWND h, HWND ctl, BOOL previous) { return GetNextDlgTabItem(h, ctl, previous); }

BOOL MapDialogRect(HWND, LPRECT r)
{
  r->left = Qw_UnitsX(r->left);
  r->right = Qw_UnitsX(r->right);
  r->top = Qw_UnitsY(r->top);
  r->bottom = Qw_UnitsY(r->bottom);
  return TRUE;
}

LONG GetDialogBaseUnits() { return MAKELONG(8, 16); }
BOOL IsDialogMessage(HWND, LPMSG) { return FALSE; }

// ---------- property sheet ----------

INT_PTR PropertySheetW(const PROPSHEETHEADERW *header)
{
  QW_GUI(PropertySheetW(header))
  QWidget *owner = Qw_OwnerWidget(header->hwndParent);
  CDialogWidget *w = new CDialogWidget(owner, Qt::Dialog | Qt::CustomizeWindowHint
      | Qt::WindowTitleHint | Qt::WindowSystemMenuHint | Qt::WindowCloseButtonHint);
  HWND h = Qw_NewHandle(kQw_Sheet, w, Qw_FromWidget(owner), -0x7000, WS_CAPTION);
  h->Proc = Qw_DialogProc;
  w->setWindowTitle(Qw_Str(header->pszCaption));
  w->setWindowIcon(Qw_AppIcon());

  CSheet sheet;
  sheet.Header = header;
  sheet.Cur = -1;
  int width = 0, height = 0;
  sheet.Tabs = new QTabBar(w);
  sheet.Tabs->setDrawBase(false);
  sheet.Tabs->setExpanding(false);
  sheet.Tabs->setUsesScrollButtons(false);
  sheet.Tabs->setFont(Qw_FontDialog());
  for (UINT i = 0; i < header->nPages; i++)
  {
    const PROPSHEETPAGEW &p = header->ppsp[i];
    const CQwDlgTemplate *t = g_QwDialogs;
    while (t->Items && t->Id != (int)(ULONG_PTR)p.pszTemplate)
      t++;
    if (!t->Items)
      continue;
    width = qMax(width, Qw_UnitsX(t->W));
    height = qMax(height, Qw_UnitsY(t->H));
    sheet.Tabs->addTab((p.dwFlags & PSP_USETITLE) ? Qw_Str(p.pszTitle) : Qw_Str(t->Caption));
    sheet.Pages.append(NULL);
    sheet.Changed.append(false);
  }

  const int m = 7;
  const bool native = g_QwTheme.Native;
  const int tabHeight = native ? QFontMetrics(Qw_FontDialog()).height() + 16 : 21;
  const int buttonWidth = native ? Qw_UnitsX(54) : 77;
  const int buttonHeight = native ? Qw_UnitsY(16) : 25;
  class CPane: public QWidget
  {
  public:
    CPane(QWidget *parent): QWidget(parent) {}
  protected:
    void paintEvent(QPaintEvent *) override
    {
      QPainter p(this);
      if (g_QwTheme.Native)
      {
        p.fillRect(QRect(0, 0, width(), 1), g_QwTheme.Line);
        return;
      }
      p.fillRect(rect(), QColor(0xDC, 0xDC, 0xDC));
      p.fillRect(rect().adjusted(1, 1, -1, -1), Qt::white);
    }
  };
  CPane *frame = new CPane(w);
  frame->setGeometry(m, m + tabHeight - 1, width + 6, height + 6);
  frame->lower();
  sheet.Pane = new QWidget(w);
  sheet.Pane->setGeometry(m + 3, m + tabHeight + 2, width, height);
  if (!native)
  {
    sheet.Pane->setAutoFillBackground(true);
    // pages of property sheet have white background in Windows
    QPalette pal = sheet.Pane->palette();
    pal.setColor(QPalette::Window, Qt::white);
    sheet.Pane->setPalette(pal);
  }
  sheet.Tabs->setGeometry(m, m, width + 6, tabHeight);
  sheet.Tabs->raise();
  const int totalWidth = width + 6 + m * 2;
  const int by = m + tabHeight + height + 6 + m;
  const struct { int Id; const wchar_t *Text; int LangId; } buttons[] =
  {
    { IDOK, L"OK", 401 },
    { IDCANCEL, L"Cancel", 402 },
    { k_ApplyButtonId, L"&Apply", 0 },
    { IDHELP, L"Help", 409 }
  };
  const int n = 4;
  for (int i = 0; i < n; i++)
  {
    UString s;
    if (buttons[i].LangId != 0)
      LangString_OnlyFromLangFile((UInt32)buttons[i].LangId, s);
    if (s.IsEmpty())
      s = buttons[i].Text;
    HWND b = Qw_CreateControl(QStringLiteral("Button"), Qw_Str(s),
        WS_TABSTOP | WS_VISIBLE | (i == 0 ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON), 0,
        QRect(totalWidth - m - (n - i) * (buttonWidth + 5) + 5, by, buttonWidth, buttonHeight), h, buttons[i].Id);
    if (buttons[i].Id == k_ApplyButtonId)
    {
      sheet.ApplyButton = b;
      b->W->setEnabled(false);
    }
  }
  w->resize(totalWidth, by + buttonHeight + m);
  Qw_PlaceDialog(w, owner);

  CDialogState state;
  g_Dialogs.insert(h, &state);
  g_Sheets.insert(h, &sheet);
  g_QwShowMnemonics = false;
  const int start = qMin((int)header->nStartPage, (int)sheet.Pages.size() - 1);
  sheet.Tabs->setCurrentIndex(start);
  SheetSelect(h, start);
  QObject::connect(sheet.Tabs, &QTabBar::currentChanged, w, [h, &sheet](int index)
  {
    if (!SheetSelect(h, index))
    {
      QSignalBlocker block(sheet.Tabs);
      sheet.Tabs->setCurrentIndex(sheet.Cur);
    }
  });
  if (HWND page = sheet.Pages.value(start))
    FocusControl(GetNextDlgTabItem(page, NULL, FALSE));
  const INT_PTR res = RunDialog(h, state);
  g_Sheets.remove(h);
  return res;
}

BOOL PropSheet_Changed(HWND h, HWND page)
{
  CSheet *s = g_Sheets.value(h);
  if (!s)
    return FALSE;
  const int i = (int)s->Pages.indexOf(page);
  if (i >= 0)
    s->Changed[i] = true;
  EnableWindow(s->ApplyButton, TRUE);
  return TRUE;
}

BOOL PropSheet_UnChanged(HWND h, HWND page)
{
  CSheet *s = g_Sheets.value(h);
  if (!s)
    return FALSE;
  const int i = (int)s->Pages.indexOf(page);
  if (i >= 0)
    s->Changed[i] = false;
  if (!s->Changed.contains(true))
    EnableWindow(s->ApplyButton, FALSE);
  return TRUE;
}

// ---------- message box ----------

namespace {

class CMessageBody: public QWidget
{
public:
  QString Text;
  QPixmap Icon;
  QRect TextRect;
  CMessageBody(QWidget *parent): QWidget(parent) {}
  static int Flags() { return Qt::TextWrapAnywhere | Qt::TextWordWrap | Qt::TextExpandTabs | Qt::AlignLeft | Qt::AlignTop; }
protected:
  void paintEvent(QPaintEvent *) override
  {
    QPainter p(this);
    if (!g_QwTheme.Native)
      p.fillRect(rect(), Qt::white);
    if (!Icon.isNull())
      p.drawPixmap(QRect(25, (height() - 32) / 2, 32, 32), Icon);
    p.setPen(g_QwTheme.Native ? g_QwTheme.Text : QColor(Qt::black));
    p.drawText(TextRect, Flags(), Text);
  }
};

}

static INT_PTR MessageProc(HWND h, UINT msg, WPARAM w, LPARAM)
{
  if (msg != WM_COMMAND)
    return FALSE;
  const int id = LOWORD(w);
  if (GetDlgItem(h, id))
    EndDialog(h, id);
  else if (id == IDCANCEL && GetDlgItem(h, IDOK) && !GetDlgItem(h, IDYES))
    EndDialog(h, IDOK);
  return TRUE;
}

int MessageBoxW(HWND parent, LPCWSTR text, LPCWSTR caption, UINT type)
{
  QW_GUI(MessageBoxW(parent, text, caption, type))
  QWidget *owner = Qw_OwnerWidget(parent);
  if (!owner)
    owner = QApplication::activeWindow();
  if (owner && !Qw_FromWidget(owner))
    owner = NULL;
  CDialogWidget *w = new CDialogWidget(owner, Qt::Dialog | Qt::CustomizeWindowHint
      | Qt::WindowTitleHint | Qt::WindowSystemMenuHint | Qt::WindowCloseButtonHint);
  HWND h = Qw_NewHandle(kQw_Dialog, w, Qw_FromWidget(owner), -0x7000, WS_CAPTION);
  h->Proc = Qw_DialogProc;
  h->DlgProc = MessageProc;
  w->setFont(Qw_FontUi());
  const QString title = caption ? Qw_Str(caption) : QStringLiteral("Error");
  w->setWindowTitle(title);
  w->setWindowIcon(Qw_AppIcon());

  CMessageBody *body = new CMessageBody(w);
  body->Text = Qw_Str(text);
  body->Text.remove(QLatin1Char('\r'));
  while (body->Text.endsWith(QLatin1Char('\n')))
    body->Text.chop(1);
  body->Icon = Qw_MessageIcon(type & 0xF0);

  static const struct { int Id; const wchar_t *Text; int LangId; } k_Buttons[] =
  {
    { IDYES, L"&Yes", 406 },
    { IDNO, L"&No", 407 },
    { IDOK, L"OK", 401 },
    { IDCANCEL, L"Cancel", 402 }
  };
  const unsigned kind = type & 0xF;
  QList<int> use;
  if (kind == MB_YESNO || kind == MB_YESNOCANCEL)
    use << 0 << 1;
  else
    use << 2;
  if (kind == MB_YESNOCANCEL || kind == MB_OKCANCEL)
    use << 3;

  const QRect area = Qw_ScreenRect(Qw_FromWidget(owner));
  const QFontMetrics fm(w->font());
  const int left = body->Icon.isNull() ? 12 : 66;
  const int maxText = qMax(qMin(area.width() * 5 / 8, 900) - left - 30, 200);
  QRect r = fm.boundingRect(QRect(0, 0, maxText, 1 << 20), CMessageBody::Flags(), body->Text);
  // long text must not hide the buttons
  const int maxHeight = area.height() - 160;
  const int textHeight = qMin(r.height(), maxHeight);
  const int bw = g_QwTheme.Native ? 110 : 88, bh = g_QwTheme.Native ? fm.height() + 16 : 26, gap = 6;
  const int buttonsWidth = (int)use.size() * (bw + gap) - gap + 22;
  const int width = qMax(qMax(left + r.width() + 4 + 30, buttonsWidth + 20),
      QFontMetrics(QApplication::font("QTipLabel")).horizontalAdvance(title) + 90);
  const int bodyHeight = qMax(textHeight, body->Icon.isNull() ? 0 : 32) + 48;
  body->TextRect = QRect(left, (bodyHeight - textHeight) / 2, r.width() + 4, textHeight);
  body->setGeometry(0, 0, width, bodyHeight);
  w->resize(width, bodyHeight + bh + 20);

  HWND first = NULL;
  for (int i = 0; i < use.size(); i++)
  {
    const auto &b = k_Buttons[use[i]];
    UString s;
    LangString_OnlyFromLangFile((UInt32)b.LangId, s);
    if (s.IsEmpty())
      s = b.Text;
    const bool isDefault = (i == ((type & MB_DEFBUTTON2) ? 1 : 0));
    HWND c = Qw_CreateControl(QStringLiteral("Button"), Qw_Str(s),
        WS_TABSTOP | WS_VISIBLE | (isDefault ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON), 0,
        QRect(width - 11 - ((int)use.size() - i) * (bw + gap) + gap, bodyHeight + 10, bw, bh), h, b.Id);
    if (isDefault)
      first = c;
  }
  w->CopyText = QStringLiteral("---------------------------\n") + title
      + QStringLiteral("\n---------------------------\n") + body->Text
      + QStringLiteral("\n---------------------------\n");
  Qw_PlaceDialog(w, owner);

  CDialogState state;
  state.CloseIsDisabled = (kind == MB_YESNO);
  state.Result = IDCANCEL;
  g_Dialogs.insert(h, &state);
  g_QwShowMnemonics = false;
  if (first)
    first->W->setFocus(Qt::OtherFocusReason);
  return (int)RunDialog(h, state);
}
