// QwBars.cpp : toolbar, rebar, status bar and combobox with icons

#include <QtCore/QTimer>
#include <QtGui/QHelpEvent>
#include <QtGui/QKeyEvent>
#include <QtGui/QPainter>
#include <QtWidgets/QAbstractItemView>
#include <QtWidgets/QApplication>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QStyledItemDelegate>
#include <QtWidgets/QToolTip>

#include <vector>

#include "QwImpl.h"
#include "QwControls.h"
#include "QwTheme.h"

static const int k_IconRole = Qt::UserRole + 1;
static const int k_IndentRole = Qt::UserRole + 2;

// ---------- combobox with icons ----------

namespace {

class CIconDelegate: public QStyledItemDelegate
{
public:
  HIMAGELIST Images = NULL;
  CIconDelegate(QObject *parent): QStyledItemDelegate(parent) {}
  QSize sizeHint(const QStyleOptionViewItem &o, const QModelIndex &) const override
    { return QSize(100, qMax(QFontMetrics(o.font).height(), 16) + (g_QwTheme.Native ? 10 : 2)); }
  void paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &i) const override
  {
    const bool sel = (o.state & (QStyle::State_Selected | QStyle::State_MouseOver)) != 0;
    if (sel)
      p->fillRect(o.rect, g_QwTheme.Native ? g_QwTheme.Accent : QColor(0x00, 0x78, 0xD7));
    int x = o.rect.x() + 3 + i.data(k_IndentRole).toInt() * 10;
    const int icon = i.data(k_IconRole).toInt();
    if (Images && icon >= 0)
      p->drawPixmap(QRect(x, o.rect.y() + (o.rect.height() - 16) / 2, 16, 16), Qw_ImageListPixmap(Images, icon));
    x += 16 + 5;
    if (g_QwTheme.Native)
      p->setPen(sel ? g_QwTheme.AccentText : g_QwTheme.Text);
    else
      p->setPen(sel ? Qt::white : Qt::black);
    p->setFont(o.font);
    p->drawText(QRect(x, o.rect.y(), o.rect.right() - x, o.rect.height()),
        Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, i.data(Qt::DisplayRole).toString());
  }
};

class CComboEx: public QComboBox
{
public:
  HWND EditHandle = NULL;
  CQwEdit *Edit;
  CIconDelegate *Delegate;
  int EditIcon = -1;
  bool PopupIsOpen = false;
  bool SelectionIsAllowed = false;
  bool NoSelection = true;

  CComboEx(QWidget *parent): QComboBox(parent)
  {
    setInsertPolicy(QComboBox::NoInsert);
    setMaxVisibleItems(30);
    setAttribute(Qt::WA_Hover);
    setCursor(Qt::ArrowCursor);
    Edit = new CQwEdit(this);
    setLineEdit(Edit);
    setCompleter(NULL);
    Edit->setFrame(false);
    Delegate = new CIconDelegate(this);
    setItemDelegate(Delegate);
    setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    Edit->OnKey = [this](QKeyEvent *e)
    {
      const int k = e->key();
      if (k == Qt::Key_Return || k == Qt::Key_Enter)
      {
        NotifyEnd(CBENF_RETURN);
        return true;
      }
      if (k == Qt::Key_Escape)
      {
        NotifyEnd(CBENF_ESCAPE);
        return true;
      }
      return false;
    };
    connect(this, &QComboBox::activated, this, [this](int i)
    {
      /* Qt sends the signal also, if text in edit control is equal to the text of item.
         But we need only selection from the list */
      if (!SelectionIsAllowed || i < 0)
        return;
      SelectionIsAllowed = false;
      NoSelection = false;
      EditIcon = itemData(i, k_IconRole).toInt();
      HWND h = Qw_FromWidget(this);
      QMetaObject::invokeMethod(this, [h]() { Qw_Command(h, CBN_SELENDOK); }, Qt::QueuedConnection);
    });
  }

  void NotifyEnd(int why)
  {
    NMCBEENDEDITW n;
    memset(&n, 0, sizeof(n));
    n.fChanged = TRUE;
    n.iNewSelection = -1;
    n.iWhy = why;
    Qw_CopyStr(currentText(), n.szText, 4096);
    Qw_Notify(Qw_FromWidget(this), n.hdr, CBEN_ENDEDITW);
  }

  void showPopup() override
  {
    if (PopupIsOpen)
      return;
    PopupIsOpen = true;
    Qw_Command(Qw_FromWidget(this), CBN_DROPDOWN);
    SelectionIsAllowed = true;
    QComboBox::showPopup();
  }

  void hidePopup() override
  {
    const bool wasOpen = PopupIsOpen;
    PopupIsOpen = false;
    QComboBox::hidePopup();
    if (wasOpen)
    {
      // the signal of selection can be sent after hidePopup()
      QTimer::singleShot(0, this, [this]() { if (!PopupIsOpen) SelectionIsAllowed = false; });
      Qw_Command(Qw_FromWidget(this), CBN_CLOSEUP);
    }
  }

  int PreferredHeight() const { return fontMetrics().height() + (g_QwTheme.Native ? 14 : 8); }

  void PlaceEdit()
  {
    if (g_QwTheme.Native)
    {
      Edit->setGeometry(28, 3, width() - 28 - 28, height() - 6);
      return;
    }
    const int button = 20;
    Edit->setGeometry(25, 2, width() - 25 - button, height() - 4);
  }

protected:
  bool event(QEvent *e) override
  {
    if (e->type() == QEvent::KeyPress)
    {
      const int k = static_cast<QKeyEvent *>(e)->key();
      if (k == Qt::Key_Tab || k == Qt::Key_Backtab)
        return static_cast<QObject *>(Edit)->event(e);
    }
    const bool res = QComboBox::event(e);
    if (e->type() == QEvent::Resize || e->type() == QEvent::Show || e->type() == QEvent::StyleChange
        || e->type() == QEvent::FontChange || e->type() == QEvent::LayoutDirectionChange)
      PlaceEdit();
    return res;
  }
  void keyPressEvent(QKeyEvent *e) override
  {
    const int k = e->key();
    if (k == Qt::Key_F4 || ((k == Qt::Key_Down || k == Qt::Key_Up) && (e->modifiers() & Qt::AltModifier)))
    {
      showPopup();
      return;
    }
    if (k == Qt::Key_Down || k == Qt::Key_Up)
      return;
    static_cast<QObject *>(Edit)->event(e);
  }
  void wheelEvent(QWheelEvent *e) override { e->ignore(); }
  void focusInEvent(QFocusEvent *e) override
  {
    QComboBox::focusInEvent(e);
    NMHDR hdr;
    Qw_Notify(Qw_FromWidget(this), hdr, CBEN_BEGINEDIT);
    // Windows selects all text, when user clicks the combobox at first time
    if (e->reason() != Qt::PopupFocusReason && e->reason() != Qt::ActiveWindowFocusReason)
      QTimer::singleShot(0, this, [this]() { if (hasFocus() && !Edit->hasSelectedText()) Edit->selectAll(); });
  }
  void focusOutEvent(QFocusEvent *e) override
  {
    QComboBox::focusOutEvent(e);
    if (e->reason() != Qt::PopupFocusReason && e->reason() != Qt::ActiveWindowFocusReason)
      NotifyEnd(CBENF_KILLFOCUS);
  }
  void paintEvent(QPaintEvent *) override
  {
    QPainter p(this);
    const bool hot = underMouse();
    const QRect r = rect();
    if (g_QwTheme.Native)
    {
      Qw_NativeField(&p, r, isEnabled(), hasFocus());
      const QRect b(r.right() - 27, 2, 26, r.height() - 4);
      if (b.contains(mapFromGlobal(QCursor::pos())) || PopupIsOpen)
        Qw_NativeBox(&p, b, g_QwTheme.Hot, QColor(), 4);
      Qw_DrawArrow(&p, b, true, g_QwTheme.Text);
      if (Delegate->Images && EditIcon >= 0)
        p.drawPixmap(QRect(8, (height() - 16) / 2, 16, 16), Qw_ImageListPixmap(Delegate->Images, EditIcon));
      return;
    }
    p.fillRect(r, hasFocus() ? QColor(0x00, 0x78, 0xD7) : hot ? QColor(0x17, 0x17, 0x17) : QColor(0x7A, 0x7A, 0x7A));
    p.fillRect(r.adjusted(1, 1, -1, -1), Qt::white);
    const QRect b(r.right() - 18, 1, 18, r.height() - 2);
    if (b.contains(mapFromGlobal(QCursor::pos())) || PopupIsOpen)
    {
      p.fillRect(b, QColor(0x00, 0x78, 0xD7));
      p.fillRect(b.adjusted(1, 0, 0, 0), QColor(0xE5, 0xF1, 0xFB));
    }
    Qw_DrawArrow(&p, b, true, QColor(0x40, 0x40, 0x40));
    if (Delegate->Images && EditIcon >= 0)
      p.drawPixmap(QRect(5, (height() - 16) / 2, 16, 16), Qw_ImageListPixmap(Delegate->Images, EditIcon));
  }
};

}

HWND Qw_CreateComboEx(QWidget *parentWidget, HWND parent, int id)
{
  CComboEx *c = new CComboEx(parentWidget);
  c->setFont(Qw_FontUi());
  c->resize(100, c->PreferredHeight());
  HWND h = Qw_NewHandle(kQw_ComboEx, c, parent, id, 0);
  c->EditHandle = Qw_NewHandle(kQw_Edit, c->Edit, h, 1001, 0);
  return h;
}

void Qw_ComboExTextWasSet(HWND h)
{
  CComboEx *c = static_cast<CComboEx *>(h->W.data());
  c->Edit->setCursorPosition(0);
  c->NoSelection = true;
}

bool Qw_ComboExProc(HWND h, UINT msg, WPARAM w, LPARAM l, LRESULT &result)
{
  CComboEx *c = static_cast<CComboEx *>(h->W.data());
  switch (msg)
  {
    case CBEM_GETEDITCONTROL: result = (LRESULT)c->EditHandle; return true;
    case CBEM_SETIMAGELIST:
      result = (LRESULT)c->Delegate->Images;
      c->Delegate->Images = (HIMAGELIST)l;
      return true;
    case CBEM_INSERTITEM:
    {
      const COMBOBOXEXITEMW *item = (const COMBOBOXEXITEMW *)l;
      const QString text = c->Edit->text();
      const int pos = item->iItem < 0 ? c->count() : (int)item->iItem;
      {
        QSignalBlocker block(c);
        c->insertItem(pos, Qw_Str(item->pszText));
        c->setItemData(pos, (item->mask & CBEIF_IMAGE) ? item->iImage : -1, k_IconRole);
        c->setItemData(pos, (item->mask & CBEIF_INDENT) ? item->iIndent : 0, k_IndentRole);
        c->setCurrentIndex(-1);
      }
      c->Edit->setText(text);
      c->Edit->setCursorPosition(0);
      result = pos;
      return true;
    }
    case CBEM_SETITEM:
    {
      const COMBOBOXEXITEMW *item = (const COMBOBOXEXITEMW *)l;
      if (item->iItem == -1)
      {
        if (item->mask & CBEIF_TEXT)
        {
          c->Edit->setText(Qw_Str(item->pszText));
          c->Edit->setCursorPosition(0);
        }
        if (item->mask & CBEIF_IMAGE)
          c->EditIcon = item->iImage;
        c->update();
      }
      result = TRUE;
      return true;
    }
    case CB_RESETCONTENT:
    {
      const QString text = c->Edit->text();
      {
        QSignalBlocker block(c);
        c->clear();
      }
      c->Edit->setText(text);
      c->Edit->setCursorPosition(0);
      c->NoSelection = true;
      return true;
    }
    case CB_GETCURSEL: result = c->NoSelection ? CB_ERR : c->currentIndex(); return true;
    case CB_SETCURSEL:
      c->NoSelection = ((int)(INT_PTR)w < 0);
      {
        QSignalBlocker block(c);
        c->setCurrentIndex((int)(INT_PTR)w);
      }
      result = (LRESULT)(int)(INT_PTR)w;
      return true;
    case CB_GETCOUNT: result = c->count(); return true;
    case CB_SHOWDROPDOWN:
      if (w)
        c->showPopup();
      else
        c->hidePopup();
      return true;
  }
  return false;
}

// ---------- toolbar ----------

namespace {

struct CToolButton
{
  int Image;
  int Command;
  bool Enabled;
  QString Text;
  QRect Rect;
};

class CToolbar: public QWidget
{
public:
  std::vector<CToolButton> Buttons;
  HIMAGELIST Images = NULL;
  unsigned Style;
  bool IsStandard = false; // buttons use the icons of system
  int Hot = -1;
  int Pressed = -1;

  CToolbar(QWidget *parent, unsigned style): QWidget(parent), Style(style)
  {
    setMouseTracking(true);
    setCursor(Qt::ArrowCursor);
    setFont(Qw_FontUi());
  }
  QSize IconSize() const
  {
    if (IsStandard || !Images)
      return QSize(16, 16);
    return QSize(Images->Cx, Images->Cy);
  }
  bool HasText() const
  {
    for (const CToolButton &b: Buttons)
      if (!b.Text.isEmpty())
        return true;
    return false;
  }
  QSize ButtonSize() const
  {
    const QSize icon = IconSize();
    if (!HasText())
      return icon + (g_QwTheme.Native ? QSize(14, 14) : QSize(7, 6));
    int w = icon.width();
    for (const CToolButton &b: Buttons)
      w = qMax(w, fontMetrics().horizontalAdvance(b.Text));
    if (g_QwTheme.Native)
      return QSize(w + 18, icon.height() + fontMetrics().height() + 14);
    return QSize(w + 9, icon.height() + fontMetrics().height() + 7);
  }
  // it returns the height
  int DoLayout(int width)
  {
    const QSize s = ButtonSize();
    const bool native = g_QwTheme.Native && !IsStandard;
    const int start = native ? 4 : 0;
    int x = start, y = native ? 4 : 2;
    for (CToolButton &b: Buttons)
    {
      if (x != start && x + s.width() > width && (Style & TBSTYLE_WRAPABLE))
      {
        x = start;
        y += s.height();
      }
      b.Rect = QRect(QPoint(x, y), s);
      x += s.width() + (native ? 2 : 0);
    }
    return y + s.height() + (native ? 4 : 2);
  }
protected:
  int ButtonAt(const QPoint &p) const
  {
    for (size_t i = 0; i < Buttons.size(); i++)
      if (Buttons[i].Rect.contains(p))
        return (int)i;
    return -1;
  }
  void SetHot(int i) { if (Hot != i) { Hot = i; update(); } }
  void mouseMoveEvent(QMouseEvent *e) override { SetHot(ButtonAt(e->position().toPoint())); }
  void leaveEvent(QEvent *) override { SetHot(-1); }
  void mousePressEvent(QMouseEvent *e) override
  {
    if (e->button() != Qt::LeftButton)
      return;
    const int i = ButtonAt(e->position().toPoint());
    if (i >= 0 && Buttons[(size_t)i].Enabled)
      Pressed = i;
    update();
  }
  void mouseReleaseEvent(QMouseEvent *e) override
  {
    if (e->button() != Qt::LeftButton)
      return;
    const int i = Pressed;
    Pressed = -1;
    update();
    if (i < 0 || (size_t)i >= Buttons.size() || ButtonAt(e->position().toPoint()) != i)
      return;
    HWND h = Qw_FromWidget(this);
    if (h && h->Parent)
      PostMessageW(h->Parent, WM_COMMAND, MAKEWPARAM(Buttons[(size_t)i].Command, 0), (LPARAM)h);
  }
  bool event(QEvent *e) override
  {
    if (e->type() == QEvent::ToolTip && (Style & TBSTYLE_TOOLTIPS))
    {
      QHelpEvent *t = static_cast<QHelpEvent *>(e);
      const int i = ButtonAt(t->pos());
      HWND h = Qw_FromWidget(this);
      if (i >= 0 && h)
      {
        NMTTDISPINFO n;
        memset(&n, 0, sizeof(n));
        n.lpszText = n.szText;
        n.hdr.hwndFrom = h;
        n.hdr.idFrom = (UINT_PTR)Buttons[(size_t)i].Command;
        n.hdr.code = TTN_GETDISPINFO;
        Qw_Send(h->Parent, WM_NOTIFY, n.hdr.idFrom, (LPARAM)&n);
        const QString s = Qw_Str(n.lpszText);
        if (!s.isEmpty())
        {
          QToolTip::showText(t->globalPos(), s, this, Buttons[(size_t)i].Rect);
          return true;
        }
      }
      QToolTip::hideText();
      return true;
    }
    return QWidget::event(e);
  }
  void paintEvent(QPaintEvent *) override
  {
    QPainter p(this);
    const QSize icon = IconSize();
    const bool hasText = HasText();
    for (size_t i = 0; i < Buttons.size(); i++)
    {
      const CToolButton &b = Buttons[i];
      const bool down = (Pressed == (int)i && Hot == (int)i);
      if (b.Enabled && (down || (Hot == (int)i && Pressed < 0)))
      {
        if (g_QwTheme.Native)
          Qw_NativeBox(&p, b.Rect, down ? g_QwTheme.Down : g_QwTheme.Hot, QColor());
        else
        {
          p.fillRect(b.Rect, down ? QColor(0x00, 0x54, 0x99) : QColor(0x00, 0x78, 0xD7));
          p.fillRect(b.Rect.adjusted(1, 1, -1, -1), down ? QColor(0xCC, 0xE4, 0xF7) : QColor(0xE5, 0xF1, 0xFB));
        }
      }
      const QRect r(b.Rect.x() + (b.Rect.width() - icon.width()) / 2,
          b.Rect.y() + (hasText ? (g_QwTheme.Native ? 6 : 3) : (b.Rect.height() - icon.height()) / 2), icon.width(), icon.height());
      const QPixmap pix = IsStandard ? Qw_UpFolderPixmap() : Qw_ThemedIcon(Qw_ImageListPixmap(Images, b.Image));
      if (!pix.isNull())
        p.drawPixmap(r, pix);
      if (hasText)
      {
        if (g_QwTheme.Native)
          p.setPen(b.Enabled ? g_QwTheme.Text : g_QwTheme.Gray);
        else
          p.setPen(b.Enabled ? Qt::black : Qt::gray);
        p.drawText(QRect(b.Rect.x(), r.bottom() + 2, b.Rect.width(), fontMetrics().height() + 2),
            Qt::AlignHCenter | Qt::AlignTop | Qt::TextSingleLine, b.Text);
      }
    }
    if (!(Style & CCS_NODIVIDER) && !g_QwTheme.Native)
    {
      p.fillRect(QRect(0, 0, width(), 1), QColor(0xD7, 0xD7, 0xD7));
      p.fillRect(QRect(0, 1, width(), 1), Qt::white);
    }
  }
};

}

HWND Qw_CreateToolbar(QWidget *parentWidget, HWND parent, int id, LONG_PTR style)
{
  CToolbar *t = new CToolbar(parentWidget, (unsigned)style);
  return Qw_NewHandle(kQw_Toolbar, t, parent, id, style);
}

static void AddButtons(CToolbar *t, const TBBUTTON *buttons, unsigned num)
{
  for (unsigned i = 0; i < num; i++)
  {
    CToolButton b;
    b.Image = buttons[i].iBitmap;
    b.Command = buttons[i].idCommand;
    b.Enabled = (buttons[i].fsState & TBSTATE_ENABLED) != 0;
    if (!IS_INTRESOURCE(buttons[i].iString))
      b.Text = Qw_Str((const wchar_t *)buttons[i].iString);
    t->Buttons.push_back(b);
  }
  t->DoLayout(1 << 20);
  t->update();
}

HWND CreateToolbarEx(HWND parent, DWORD style, UINT id, int, HINSTANCE inst, UINT_PTR,
    LPCTBBUTTON buttons, int numButtons, int, int, int, int, UINT)
{
  HWND h = Qw_CreateToolbar(parent->Client, parent, (int)id, (LONG_PTR)style);
  CToolbar *t = static_cast<CToolbar *>(h->W.data());
  t->IsStandard = (inst == HINST_COMMCTRL);
  AddButtons(t, buttons, (unsigned)numButtons);
  t->resize(t->ButtonSize());
  t->show();
  return h;
}

bool Qw_ToolbarProc(HWND h, UINT msg, WPARAM w, LPARAM l, LRESULT &result)
{
  CToolbar *t = static_cast<CToolbar *>(h->W.data());
  switch (msg)
  {
    case TB_BUTTONSTRUCTSIZE: return true;
    case TB_SETIMAGELIST:
      result = (LRESULT)t->Images;
      t->Images = (HIMAGELIST)l;
      return true;
    case TB_ADDBUTTONS:
      AddButtons(t, (const TBBUTTON *)l, (unsigned)w);
      result = TRUE;
      return true;
    case TB_AUTOSIZE:
    {
      const int width = t->parentWidget()->width();
      t->setGeometry(0, 0, width, t->DoLayout(width));
      return true;
    }
    case TB_GETBUTTONSIZE:
      result = MAKELONG(t->ButtonSize().width(), t->ButtonSize().height());
      return true;
    case TB_GETMAXSIZE:
    {
      const QSize s = t->ButtonSize();
      ((SIZE *)l)->cx = s.width() * (int)t->Buttons.size();
      ((SIZE *)l)->cy = s.height();
      result = TRUE;
      return true;
    }
    case TB_ENABLEBUTTON:
      for (CToolButton &b: t->Buttons)
        if (b.Command == (int)w)
          b.Enabled = LOWORD(l) != 0;
      t->update();
      result = TRUE;
      return true;
    case WM_COMMAND:
    case WM_NOTIFY:
      // the controls inside of the toolbar
      result = Qw_Send(h->Parent, msg, w, l);
      return true;
  }
  return false;
}

// ---------- rebar ----------

namespace {

class CRebar: public QWidget
{
public:
  struct CBand { HWND Child; int MinWidth, Width; };
  std::vector<CBand> Bands;
  CRebar(QWidget *parent): QWidget(parent) { setCursor(Qt::ArrowCursor); }
  int BarHeight() const
  {
    int h = 0;
    for (const CBand &b: Bands)
      if (Qw_IsAlive(b.Child))
        h = qMax(h, b.Child->W->height());
    return h + (g_QwTheme.Native ? 10 : 4);
  }
  void DoLayout()
  {
    int x = 4;
    for (size_t i = 0; i < Bands.size(); i++)
    {
      const CBand &b = Bands[i];
      if (!Qw_IsAlive(b.Child))
        continue;
      QWidget *w = b.Child->W;
      const bool last = (i + 1 == Bands.size());
      int width = last ? qMax(b.MinWidth, this->width() - x - 4) : b.Width;
      // CToolbar draws the buttons from (y = 2)
      w->setGeometry(x, (BarHeight() - w->height()) / 2, width, w->height());
      x += width + 6;
    }
  }
protected:
  void resizeEvent(QResizeEvent *) override { DoLayout(); }
};

}

HWND Qw_CreateRebar(QWidget *parentWidget, HWND parent, int id)
{
  return Qw_NewHandle(kQw_Rebar, new CRebar(parentWidget), parent, id, 0);
}

bool Qw_RebarProc(HWND h, UINT msg, WPARAM w, LPARAM l, LRESULT &result)
{
  CRebar *r = static_cast<CRebar *>(h->W.data());
  switch (msg)
  {
    case RB_SETBARINFO: result = TRUE; return true;
    case RB_INSERTBAND:
    {
      const REBARBANDINFO *b = (const REBARBANDINFO *)l;
      HWND c = b->hwndChild;
      // Windows changes the parent
      if (c->Parent)
        c->Parent->Children.removeOne(c);
      c->Parent = h;
      h->Children.append(c);
      c->W->setParent(r);
      if (c->Kind == kQw_Toolbar)
        c->W->resize(c->W->width(), (int)b->cyMinChild + 2);
      c->W->show();
      r->Bands.push_back({ c, (int)b->cxMinChild, (int)b->cx });
      r->resize(r->width(), r->BarHeight());
      r->DoLayout();
      result = TRUE;
      return true;
    }
    case RB_GETBARHEIGHT: result = r->BarHeight(); return true;
    case RB_GETBANDCOUNT: result = (LRESULT)r->Bands.size(); return true;
    case RB_SETBANDINFO:
    case RB_MAXIMIZEBAND:
    case RB_SIZETORECT: result = TRUE; return true;
    case RB_DELETEBAND:
      if (w < r->Bands.size())
        r->Bands.erase(r->Bands.begin() + (ptrdiff_t)w);
      result = TRUE;
      return true;
    case WM_COMMAND:
    case WM_NOTIFY:
      result = Qw_Send(h->Parent, msg, w, l);
      return true;
  }
  return false;
}

// ---------- status bar ----------

namespace {

class CStatusBar: public QWidget
{
public:
  std::vector<int> Edges;
  std::vector<QString> Texts;
  CStatusBar(QWidget *parent): QWidget(parent), Edges(1, -1), Texts(1)
  {
    setCursor(Qt::ArrowCursor);
    setFont(Qw_FontUi());
    UpdateHeight();
  }
  void UpdateHeight() { resize(width(), fontMetrics().height() + (g_QwTheme.Native ? 12 : 8)); }
protected:
  void paintEvent(QPaintEvent *) override
  {
    QPainter p(this);
    const bool native = g_QwTheme.Native;
    const QColor line = native ? g_QwTheme.Line : QColor(0xD7, 0xD7, 0xD7);
    const int pad = native ? 8 : 3;
    if (!native) // the list has a frame
      p.fillRect(QRect(0, 0, width(), 1), line);
    p.setPen(native ? g_QwTheme.Text : QColor(Qt::black));
    int x = 0;
    for (size_t i = 0; i < Edges.size(); i++)
    {
      const int right = Edges[i] < 0 ? width() : Edges[i];
      if (i < Texts.size())
      {
        QString s = Texts[i];
        int align = Qt::AlignLeft;
        if (s.startsWith(QLatin1Char('\t')))
        {
          s.remove(0, 1);
          align = Qt::AlignHCenter;
        }
        p.drawText(QRect(x + pad, 1, right - x - pad * 2, height() - 1), align | Qt::AlignVCenter | Qt::TextSingleLine, s);
      }
      if (Edges[i] >= 0)
        p.fillRect(native ? QRect(right, 7, 1, height() - 14) : QRect(right, 3, 1, height() - 5), line);
      x = right + 2;
    }
  }
};

}

HWND Qw_CreateStatus(QWidget *parentWidget, HWND parent, int id)
{
  return Qw_NewHandle(kQw_Status, new CStatusBar(parentWidget), parent, id, 0);
}

HWND CreateStatusWindowW(LONG style, LPCWSTR text, HWND parent, UINT id)
{
  HWND h = Qw_CreateStatus(parent->Client, parent, (int)id);
  static_cast<CStatusBar *>(h->W.data())->Texts[0] = Qw_Str(text);
  h->W->setVisible((style & WS_VISIBLE) != 0);
  return h;
}

bool Qw_StatusProc(HWND h, UINT msg, WPARAM w, LPARAM l, LRESULT &result)
{
  CStatusBar *s = static_cast<CStatusBar *>(h->W.data());
  switch (msg)
  {
    case SB_SETPARTS:
      s->Edges.assign((const int *)l, (const int *)l + w);
      s->Texts.resize(w);
      s->update();
      result = TRUE;
      return true;
    case SB_SETTEXTW:
    {
      const size_t i = w & 0xFF;
      if (i >= s->Texts.size())
        return true;
      const QString text = Qw_Str((const wchar_t *)l);
      if (s->Texts[i] != text)
      {
        s->Texts[i] = text;
        s->update();
      }
      result = TRUE;
      return true;
    }
    case SB_SIMPLE: return true;
  }
  return false;
}

void Qw_BarsThemeWasChanged()
{
  const QWidgetList widgets = QApplication::allWidgets();
  for (QWidget *w: widgets)
  {
    if (CComboEx *c = dynamic_cast<CComboEx *>(w))
    {
      c->resize(c->width(), c->PreferredHeight());
      c->PlaceEdit();
    }
    else if (CStatusBar *s = dynamic_cast<CStatusBar *>(w))
      s->UpdateHeight();
    else if (CToolbar *t = dynamic_cast<CToolbar *>(w))
    {
      const int height = t->DoLayout(t->IsStandard ? 1 << 20 : t->width());
      if (t->IsStandard)
        t->resize(t->ButtonSize().width(), height);
    }
  }
  for (QWidget *w: widgets)
    if (CRebar *r = dynamic_cast<CRebar *>(w))
    {
      if (r->Bands.size() > 1 && r->Bands[0].Child && r->Bands[0].Child->Kind == kQw_Toolbar && Qw_IsAlive(r->Bands[0].Child))
        r->Bands[0].MinWidth = r->Bands[0].Width = static_cast<CToolbar *>(r->Bands[0].Child->W.data())->ButtonSize().width();
      r->resize(r->width(), r->BarHeight());
      r->DoLayout();
    }
}
