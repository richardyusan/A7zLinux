// QwListView.cpp : SysListView32

#include <QtCore/QElapsedTimer>
#include <QtCore/QTimer>
#include <QtGui/QHelpEvent>
#include <QtGui/QKeyEvent>
#include <QtGui/QPainter>
#include <QtGui/QStyleHints>
#include <QtWidgets/QAbstractScrollArea>
#include <QtWidgets/QApplication>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QToolTip>

#include <algorithm>
#include <vector>

#include "QwImpl.h"
#include "QwControls.h"
#include "QwTheme.h"

static const int k_IconSize = 16;
// position of the label's rectangle in first column
static int GetLabelStart() { return g_QwTheme.Native ? 25 : 20; }
static const int k_LabelPad = 2;
static const int k_SubPad = 6;
static const int k_DividerZone = 5;
static const int k_MaxText = 1024;

static const QColor k_WinHighlight(0x00, 0x78, 0xD7);
static const QColor k_WinInactiveHighlight(0xD9, 0xD9, 0xD9);

namespace {

struct CItem
{
  LPARAM Param = 0;
  int Image = 0;
  UINT State = 0;
  bool IsCallback = false;
  std::vector<QString> Texts;
};

struct CColumn
{
  QString Text;
  int Width = 0;
  int Fmt = 0;
  int SubItem = 0;
};

class CListWidget;

class CHeader: public QWidget
{
public:
  CListWidget *List;
  int Hot = -1;
  int Pressed = -1;
  int Resizing = -1;
  int Moving = -1;
  int MoveTarget = -1;
  int StartX = 0;
  int StartWidth = 0;
  CHeader(QWidget *parent, CListWidget *list): QWidget(parent), List(list)
  {
    setMouseTracking(true);
    setCursor(Qt::ArrowCursor);
  }
protected:
  int ColumnAt(int x, int *divider) const;
  void Notify(int column, UINT code);
  void mousePressEvent(QMouseEvent *e) override;
  void mouseMoveEvent(QMouseEvent *e) override;
  void mouseReleaseEvent(QMouseEvent *e) override;
  void mouseDoubleClickEvent(QMouseEvent *e) override;
  void leaveEvent(QEvent *) override { Hot = -1; update(); }
  void contextMenuEvent(QContextMenuEvent *e) override { e->accept(); }
  void paintEvent(QPaintEvent *) override;
};

class CListWidget: public QAbstractScrollArea
{
public:
  HWND H = NULL;
  CHeader *Header;
  HWND HeaderHandle = NULL;
  std::vector<CItem> Items;
  QHash<QPair<int, int>, QString> PrevTexts; // (row, subitem)
  bool NameIsMissing = false;
  std::vector<CColumn> Columns;
  std::vector<int> Order; // Order[visual position] = index of column
  unsigned Style;
  unsigned ExStyle = 0;
  HIMAGELIST SmallImages = NULL;
  HIMAGELIST LargeImages = NULL;
  int Focused = -1;
  int Mark = -1; // selection mark: start of range for Shift key
  int NumSelected = 0;
  bool Redraw = true;
  bool LayoutIsDirty = true;

  double ColumnScale = 1; // it's used for the widths in functions of 7-Zip code
  int MaxLabel = -1; // for small icons and list modes

  QLineEdit *Edit = NULL;
  HWND EditHandle = NULL;
  int EditIndex = -1;
  bool EditIsClosing = false;

  int PressIndex = -1;
  QPoint PressPos;
  Qt::MouseButton PressButton = Qt::NoButton;
  bool PressWasSelected = false;
  bool PressCanEdit = false;
  bool WasDragged = false;
  bool Marquee = false;
  QPoint MarqueeStart, MarqueeEnd; // in the coordinates of content
  std::vector<bool> MarqueeBase;
  QTimer EditTimer, ScrollTimer, HoverTimer;
  int EditTimerIndex = -1;
  int Hot = -1;

  QString Search;
  QElapsedTimer SearchTime;

  CListWidget(QWidget *parent, unsigned style);

  // ----- items -----
  unsigned Mode() const { return Style & LVS_TYPEMASK; }
  bool IsReport() const { return Mode() == LVS_REPORT; }
  int Count() const { return (int)Items.size(); }
  bool IsGood(int i) const { return i >= 0 && i < Count(); }
  QString Text(int i, int sub);
  int Image(int i);
  void SetState(int i, UINT state, UINT mask);
  void SetStateOne(int i, UINT state, UINT mask);
  void SelectOnly(int i);
  void SelectRange(int a, int b, bool clearOthers);
  void SetFocusItem(int i) { SetState(i, LVIS_FOCUSED, LVIS_FOCUSED); }
  bool IsSelected(int i) const { return (Items[(size_t)i].State & LVIS_SELECTED) != 0; }
  void Changed() { LayoutIsDirty = true; MaxLabel = -1; if (Redraw) { UpdateLayout(); viewport()->update(); } }

  // ----- geometry -----
  int HeaderHeight() const { return g_QwTheme.Native ? fontMetrics().height() + 12 : 24; }
  int RowHeight() const { return g_QwTheme.Native ? qMax(fontMetrics().height(), k_IconSize) + 9 : qMax(fontMetrics().height() + 2, k_IconSize) + 1; }
  int LineHeight() const { return fontMetrics().height(); }
  int ToPixels(int width) const { return qRound(width * ColumnScale); }
  void SetColumnScale(double v)
  {
    for (CColumn &c: Columns)
      c.Width = qRound(c.Width / ColumnScale * v);
    ColumnScale = v;
  }
  int TotalWidth() const { int w = 0; for (const CColumn &c: Columns) w += c.Width; return w; }
  int ColumnLeft(int col) const;
  int StateWidth() const { return (ExStyle & LVS_EX_CHECKBOXES) ? 16 : 0; }
  int LabelStart() const { return (SmallImages ? GetLabelStart() : 2) + StateWidth(); }
  QSize Cell();
  int PerLine();
  QPoint Offset();
  QRect CellRect(int i); // viewport coordinates
  QRect IconRect(int i);
  QRect LabelRect(int i);
  QRect CheckRect(int i);
  int ItemAt(const QPoint &p, bool exact);
  void VisibleRange(int &first, int &last);
  void UpdateLayout();
  void EnsureVisible(int i, bool partial);
  int PageRows() const { return qMax(1, viewport()->height() / RowHeight()); }
  int AutoWidth(int col, bool useHeader);

  // ----- notifications -----
  LRESULT NotifyItem(UINT code, int i, const QPoint &pos, int sub = 0);
  bool ActivateItem();

  void StartEdit(int i);
  void EndEdit(bool cancel);
  bool OnKey(QKeyEvent *e);
  void MoveTo(int i, Qt::KeyboardModifiers m);
  void TypeSearch(const QString &s);
  void UpdateMarquee();
  void SetHot(int i);
  void DrawItem(QPainter *p, int i, bool custom, bool active);

protected:
  bool event(QEvent *e) override;
  bool viewportEvent(QEvent *e) override;
  bool eventFilter(QObject *o, QEvent *e) override;
  void keyPressEvent(QKeyEvent *e) override;
  void focusInEvent(QFocusEvent *e) override;
  void focusOutEvent(QFocusEvent *e) override;
  void mousePressEvent(QMouseEvent *e) override;
  void mouseMoveEvent(QMouseEvent *e) override;
  void mouseReleaseEvent(QMouseEvent *e) override;
  void mouseDoubleClickEvent(QMouseEvent *e) override;
  void wheelEvent(QWheelEvent *e) override;
  void contextMenuEvent(QContextMenuEvent *e) override;
  void resizeEvent(QResizeEvent *e) override;
  void scrollContentsBy(int dx, int dy) override;
  void paintEvent(QPaintEvent *e) override;
};

}

static UINT KeyFlags()
{
  const Qt::KeyboardModifiers m = QGuiApplication::keyboardModifiers();
  return ((m & Qt::AltModifier) ? LVKF_ALT : 0)
      | ((m & Qt::ControlModifier) ? LVKF_CONTROL : 0)
      | ((m & Qt::ShiftModifier) ? LVKF_SHIFT : 0);
}

CListWidget::CListWidget(QWidget *parent, unsigned style): QAbstractScrollArea(parent), Style(style)
{
  Header = new CHeader(this, this);
  setFrameShape(QFrame::Box);
  setFocusPolicy(Qt::StrongFocus);
  setCursor(Qt::ArrowCursor);
  viewport()->setCursor(Qt::ArrowCursor);
  viewport()->setMouseTracking(true);
  viewport()->setAutoFillBackground(false);
  viewport()->setAttribute(Qt::WA_OpaquePaintEvent);
  setAttribute(Qt::WA_InputMethodEnabled, false);
  EditTimer.setSingleShot(true);
  connect(&EditTimer, &QTimer::timeout, this, [this]()
  {
    if (IsGood(EditTimerIndex) && EditTimerIndex == Focused && hasFocus() && NumSelected == 1)
      StartEdit(EditTimerIndex);
  });
  HoverTimer.setSingleShot(true);
  connect(&HoverTimer, &QTimer::timeout, this, [this]()
  {
    if (!IsGood(Hot) || !(ExStyle & LVS_EX_TRACKSELECT) || !window()->isActiveWindow() || PressButton != Qt::NoButton || Edit)
      return;
    const Qt::KeyboardModifiers m = QGuiApplication::keyboardModifiers();
    if (m & Qt::ControlModifier)
      SetState(Hot, IsSelected(Hot) ? 0 : LVIS_SELECTED, LVIS_SELECTED);
    else if (m & Qt::ShiftModifier)
      SelectRange(Mark < 0 ? Hot : Mark, Hot, true);
    else
    {
      SelectOnly(Hot);
      Mark = Hot;
    }
    SetFocusItem(Hot);
  });
  connect(&ScrollTimer, &QTimer::timeout, this, [this]() { UpdateMarquee(); });
}

// ---------- items ----------

QString CListWidget::Text(int i, int sub)
{
  const CItem &item = Items[(size_t)i];
  if ((size_t)sub < item.Texts.size() && !item.Texts[(size_t)sub].isNull())
    return item.Texts[(size_t)sub];
  if (!item.IsCallback)
    return QString();
  wchar_t buf[k_MaxText];
  buf[0] = 0;
  LV_DISPINFOW d;
  memset(&d, 0, sizeof(d));
  d.item.mask = LVIF_TEXT;
  d.item.iItem = i;
  d.item.iSubItem = sub;
  d.item.pszText = buf;
  d.item.cchTextMax = k_MaxText;
  d.item.lParam = item.Param;
  Qw_Notify(H, d.hdr, LVN_GETDISPINFOW);
  const QString s = Qw_Str(d.item.pszText);
  /* 7-Zip doesn't return names, while it opens another folder in another thread.
     Windows doesn't repaint the list in that case. But Qt can repaint it.
     So we show previous text of the row. */
  const QPair<int, int> key(i, sub);
  if (sub == 0)
    NameIsMissing = s.isEmpty();
  if (NameIsMissing)
    return PrevTexts.value(key);
  PrevTexts.insert(key, s);
  return s;
}

int CListWidget::Image(int i)
{
  const CItem &item = Items[(size_t)i];
  if (item.Image != -1)
    return item.Image;
  LV_DISPINFOW d;
  memset(&d, 0, sizeof(d));
  d.item.mask = LVIF_IMAGE;
  d.item.iItem = i;
  d.item.lParam = item.Param;
  Qw_Notify(H, d.hdr, LVN_GETDISPINFOW);
  return d.item.iImage;
}

void CListWidget::SetStateOne(int i, UINT state, UINT mask)
{
  const UINT prev = Items[(size_t)i].State;
  const UINT next = (prev & ~mask) | (state & mask);
  if (prev == next)
    return;
  Items[(size_t)i].State = next;
  if ((prev ^ next) & LVIS_SELECTED)
    NumSelected += (next & LVIS_SELECTED) ? 1 : -1;
  if (Redraw)
    viewport()->update();
  NMLISTVIEW n;
  memset(&n, 0, sizeof(n));
  n.iItem = i;
  n.uNewState = next;
  n.uOldState = prev;
  n.uChanged = LVIF_STATE;
  n.lParam = Items[(size_t)i].Param;
  Qw_Notify(H, n.hdr, LVN_ITEMCHANGED);
}

void CListWidget::SetState(int i, UINT state, UINT mask)
{
  if (i == -1)
  {
    // Windows doesn't allow to set focus for all items
    if (state & LVIS_FOCUSED)
      mask &= ~(UINT)LVIS_FOCUSED;
    for (int k = 0; k < Count(); k++)
      SetStateOne(k, state, mask);
    if ((mask & LVIS_FOCUSED) && !(state & LVIS_FOCUSED))
      Focused = -1;
    return;
  }
  if (!IsGood(i))
    return;
  if ((Style & LVS_SINGLESEL) && (mask & state & LVIS_SELECTED) && NumSelected > 0)
    for (int k = 0; k < Count(); k++)
      if (k != i && IsSelected(k))
        SetStateOne(k, 0, LVIS_SELECTED);
  if (mask & LVIS_FOCUSED)
  {
    if (state & LVIS_FOCUSED)
    {
      const int prev = Focused;
      Focused = i;
      if (prev != i && IsGood(prev))
        SetStateOne(prev, 0, LVIS_FOCUSED);
    }
    else if (Focused == i)
      Focused = -1;
  }
  if (!IsGood(i))
    return;
  SetStateOne(i, state, mask);
  if (Mark < 0 && (mask & state & LVIS_SELECTED))
    Mark = i;
}

void CListWidget::SelectOnly(int i)
{
  if (NumSelected > 0)
    for (int k = 0; k < Count(); k++)
      if (k != i && IsSelected(k))
        SetStateOne(k, 0, LVIS_SELECTED);
  if (IsGood(i))
    SetStateOne(i, LVIS_SELECTED, LVIS_SELECTED);
}

void CListWidget::SelectRange(int a, int b, bool clearOthers)
{
  if (a > b)
    std::swap(a, b);
  for (int k = 0; k < Count(); k++)
  {
    if (k >= a && k <= b)
      SetStateOne(k, LVIS_SELECTED, LVIS_SELECTED);
    else if (clearOthers && IsSelected(k))
      SetStateOne(k, 0, LVIS_SELECTED);
  }
}

LRESULT CListWidget::NotifyItem(UINT code, int i, const QPoint &pos, int sub)
{
  NMITEMACTIVATE n;
  memset(&n, 0, sizeof(n));
  n.iItem = i;
  n.iSubItem = sub;
  n.ptAction.x = pos.x();
  n.ptAction.y = pos.y();
  if (IsGood(i))
    n.lParam = Items[(size_t)i].Param;
  n.uKeyFlags = KeyFlags();
  return Qw_Notify(H, n.hdr, code);
}

bool CListWidget::ActivateItem()
{
  if (NumSelected == 0)
    return false;
  NotifyItem(LVN_ITEMACTIVATE, Focused, QPoint());
  return true;
}

// ---------- geometry ----------

int CListWidget::ColumnLeft(int col) const
{
  int x = 0;
  for (int c: Order)
  {
    if (c == col)
      break;
    x += Columns[(size_t)c].Width;
  }
  return x;
}

QSize CListWidget::Cell()
{
  if (Mode() == LVS_ICON)
    return QSize(g_QwTheme.Native ? qMax(100, fontMetrics().averageCharWidth() * 13) : 75, 32 + 4 + LineHeight() * 2 + 11);
  if (MaxLabel < 0)
  {
    MaxLabel = 0;
    const QFontMetrics fm = fontMetrics();
    const int n = qMin(Count(), 20000);
    for (int i = 0; i < n; i++)
      MaxLabel = qMax(MaxLabel, fm.horizontalAdvance(Text(i, 0)));
    // very long names must not hide other items
    MaxLabel = qMin(MaxLabel, 500);
  }
  return QSize(qMax(LabelStart() + MaxLabel + k_LabelPad * 2 + 6, 60), RowHeight());
}

int CListWidget::PerLine()
{
  const QSize c = Cell();
  if (Mode() == LVS_LIST)
    return qMax(1, viewport()->height() / c.height());
  return qMax(1, viewport()->width() / c.width());
}

QPoint CListWidget::Offset()
{
  const int h = horizontalScrollBar()->value();
  const int v = verticalScrollBar()->value();
  switch (Mode())
  {
    case LVS_REPORT: return QPoint(h, v * RowHeight());
    case LVS_LIST: return QPoint(h * Cell().width(), 0);
    default: return QPoint(0, v);
  }
}

QRect CListWidget::CellRect(int i)
{
  const QPoint o = Offset();
  if (IsReport())
    return QRect(-o.x(), i * RowHeight() - o.y(), TotalWidth(), RowHeight());
  const QSize c = Cell();
  const int n = PerLine();
  if (Mode() == LVS_LIST)
    return QRect(QPoint(i / n * c.width(), i % n * c.height()) - o, c);
  return QRect(QPoint(i % n * c.width(), i / n * c.height()) - o, c);
}

QRect CListWidget::CheckRect(int i)
{
  if (!(ExStyle & LVS_EX_CHECKBOXES))
    return QRect();
  const QRect r = CellRect(i);
  const int x = r.x() + (IsReport() && !Columns.empty() ? ColumnLeft(0) : 0);
  return QRect(x + 3, r.y() + (r.height() - 13) / 2, 13, 13);
}

QRect CListWidget::IconRect(int i)
{
  const QRect r = CellRect(i);
  if (Mode() == LVS_ICON)
    return QRect(r.x() + (r.width() - 32) / 2, r.y() + 2, 32, 32);
  if (!SmallImages)
    return QRect();
  const int x = r.x() + (IsReport() && !Columns.empty() ? ColumnLeft(0) : 0);
  return QRect(x + (g_QwTheme.Native ? 5 : 3) + StateWidth(), r.y() + (r.height() - k_IconSize) / 2, k_IconSize, k_IconSize);
}

QRect CListWidget::LabelRect(int i)
{
  const QRect r = CellRect(i);
  const QFontMetrics fm = fontMetrics();
  const QString s = Text(i, 0);
  if (Mode() == LVS_ICON)
  {
    const int w = r.width() - 6;
    QRect b = fm.boundingRect(QRect(0, 0, w, 1000), Qt::AlignHCenter | Qt::TextWordWrap | Qt::TextWrapAnywhere, s);
    if (i != Focused || !IsSelected(i))
      b.setHeight(qMin(b.height(), LineHeight() * 2));
    const int bw = qMin(b.width() + 4, r.width() - 2);
    return QRect(r.x() + (r.width() - bw) / 2, r.y() + 32 + 5, bw, b.height() + 1);
  }
  const int start = LabelStart();
  const int w = fm.horizontalAdvance(s) + k_LabelPad * 2;
  if (!IsReport())
    return QRect(r.x() + start, r.y(), qMin(w, r.width() - start), r.height());
  if (Columns.empty())
    return QRect();
  const int cw = Columns[0].Width - start;
  return QRect(r.x() + ColumnLeft(0) + start, r.y(), qBound(0, w, qMax(cw, 0)), r.height());
}

void CListWidget::VisibleRange(int &first, int &last)
{
  const int n = Count();
  first = 0;
  last = n - 1;
  if (n == 0)
    return;
  const QSize v = viewport()->size();
  const QPoint o = Offset();
  if (IsReport())
  {
    first = o.y() / RowHeight();
    last = qMin(n - 1, first + v.height() / RowHeight() + 1);
    return;
  }
  const QSize c = Cell();
  const int per = PerLine();
  if (Mode() == LVS_LIST)
  {
    first = o.x() / c.width() * per;
    last = qMin(n - 1, (o.x() + v.width()) / c.width() * per + per - 1);
  }
  else
  {
    first = qMin(n - 1, o.y() / c.height() * per);
    last = qMin(n - 1, (o.y() + v.height()) / c.height() * per + per - 1);
  }
}

int CListWidget::ItemAt(const QPoint &p, bool exact)
{
  int first, last;
  VisibleRange(first, last);
  if (IsReport())
  {
    if (p.y() < 0 || Columns.empty())
      return -1;
    const int i = (p.y() + Offset().y()) / RowHeight();
    if (!IsGood(i))
      return -1;
    if (!exact)
      return i;
    if (ExStyle & LVS_EX_FULLROWSELECT)
      return CellRect(i).contains(p) ? i : -1;
    return (IconRect(i) | LabelRect(i)).contains(p) || CheckRect(i).contains(p) ? i : -1;
  }
  for (int i = first; i <= last; i++)
  {
    if (!CellRect(i).adjusted(0, 0, 0, Mode() == LVS_ICON ? 200 : 0).contains(p))
      continue;
    if (!exact)
    {
      if (CellRect(i).contains(p))
        return i;
      continue;
    }
    if (IconRect(i).contains(p) || LabelRect(i).contains(p) || CheckRect(i).contains(p))
      return i;
  }
  return -1;
}

void CListWidget::UpdateLayout()
{
  if (!Redraw)
    return;
  LayoutIsDirty = false;
  const bool showHeader = IsReport() && !(Style & LVS_NOCOLUMNHEADER);
  setViewportMargins(0, showHeader ? HeaderHeight() : 0, 0, 0);
  Header->setVisible(showHeader);
  QScrollBar *h = horizontalScrollBar();
  QScrollBar *v = verticalScrollBar();
  // the size of the area without scroll bars
  const QSize full = maximumViewportSize();
  const int sb = v->sizeHint().width();
  int hMax = 0, vMax = 0, hPage = 0, vPage = 0, hStep = 1, vStep = 1;
  const int n = Count();

  if (IsReport())
  {
    const int row = RowHeight();
    const int width = TotalWidth();
    bool needV = n * row > full.height();
    const bool needH = width > full.width() - (needV ? sb : 0);
    const int vh = full.height() - (needH ? sb : 0);
    needV = n * row > vh;
    const int vw = full.width() - (needV ? sb : 0);
    vPage = qMax(1, vh / row);
    vMax = qMax(0, n - vPage);
    hPage = vw;
    hMax = qMax(0, width - vw);
    hStep = 8;
  }
  else if (Mode() == LVS_LIST)
  {
    const QSize c = Cell();
    int per = qMax(1, full.height() / c.height());
    if ((n + per - 1) / per * c.width() > full.width())
    {
      per = qMax(1, (full.height() - sb) / c.height());
      const int cols = (n + per - 1) / per;
      hPage = qMax(1, full.width() / c.width());
      hMax = qMax(0, cols - hPage);
    }
  }
  else
  {
    const QSize c = Cell();
    int per = qMax(1, full.width() / c.width());
    int height = (n + per - 1) / per * c.height();
    if (height > full.height())
    {
      per = qMax(1, (full.width() - sb) / c.width());
      height = (n + per - 1) / per * c.height();
      vPage = full.height();
      vMax = qMax(0, height - vPage);
      vStep = c.height() / (Mode() == LVS_ICON ? 3 : 1);
    }
  }
  h->setRange(0, hMax);
  h->setPageStep(hPage);
  h->setSingleStep(hStep);
  v->setRange(0, vMax);
  v->setPageStep(vPage);
  v->setSingleStep(vStep);
  if (showHeader)
  {
    const QRect g = viewport()->geometry();
    Header->setGeometry(g.x(), g.y() - HeaderHeight(), g.width(), HeaderHeight());
    Header->update();
  }
}

void CListWidget::EnsureVisible(int i, bool partial)
{
  if (!IsGood(i))
    return;
  if (LayoutIsDirty)
  {
    const bool prev = Redraw;
    Redraw = true;
    UpdateLayout();
    Redraw = prev;
  }
  QScrollBar *h = horizontalScrollBar();
  QScrollBar *v = verticalScrollBar();
  if (IsReport())
  {
    const int top = v->value();
    const int rows = PageRows();
    if (i < top)
      v->setValue(i);
    else if (i >= top + rows + (partial ? 1 : 0))
      v->setValue(i - rows + 1);
    return;
  }
  const QRect r = CellRect(i);
  if (Mode() == LVS_LIST)
  {
    const int w = Cell().width();
    if (r.left() < 0)
      h->setValue(h->value() + (r.left() - w + 1) / w);
    else if (r.right() > viewport()->width())
      h->setValue(h->value() + (r.right() - viewport()->width() + w - 1) / w);
    return;
  }
  if (r.top() < 0)
    v->setValue(v->value() + r.top());
  else if (r.bottom() >= viewport()->height())
    v->setValue(v->value() + r.bottom() + 1 - viewport()->height());
}

int CListWidget::AutoWidth(int col, bool useHeader)
{
  if ((size_t)col >= Columns.size())
    return 0;
  const QFontMetrics fm = fontMetrics();
  int w = 0;
  const int n = Count();
  const int sub = Columns[(size_t)col].SubItem;
  for (int i = 0; i < n; i++)
    w = qMax(w, fm.horizontalAdvance(Text(i, sub)));
  w += (col == 0) ? LabelStart() + k_LabelPad * 2 + 2 : k_SubPad * 2;
  if (useHeader || n == 0)
    w = qMax(w, fm.horizontalAdvance(Columns[(size_t)col].Text) + k_SubPad * 2 + 6);
  return w;
}

// ---------- drawing ----------

void CListWidget::DrawItem(QPainter *p, int i, bool custom, bool active)
{
  const QRect cell = CellRect(i);
  const UINT state = Items[(size_t)i].State;
  const bool dropHilited = (state & LVIS_DROPHILITED) != 0;
  const bool selected = ((state & LVIS_SELECTED) && (active || (Style & LVS_SHOWSELALWAYS))) || dropHilited;
  const bool strong = active || dropHilited;
  const bool editing = (Edit && EditIndex == i);
  const bool native = g_QwTheme.Native;
  QColor textColor(isEnabled() ? Qt::black : QColor(0x6D, 0x6D, 0x6D));
  if (native)
    textColor = isEnabled() ? g_QwTheme.Text : g_QwTheme.Gray;
  QColor bk(Qt::white);

  if (custom)
  {
    NMLVCUSTOMDRAW d;
    memset(&d, 0, sizeof(d));
    d.nmcd.dwDrawStage = CDDS_ITEMPREPAINT;
    d.nmcd.dwItemSpec = (DWORD_PTR)(unsigned)i;
    d.nmcd.lItemlParam = Items[(size_t)i].Param;
    d.clrText = RGB(textColor.red(), textColor.green(), textColor.blue());
    d.clrTextBk = RGB(255, 255, 255);
    Qw_Notify(H, d.nmcd.hdr, NM_CUSTOMDRAW);
    const COLORREF t = d.clrText, b = d.clrTextBk;
    textColor = QColor((int)(t & 0xFF), (int)((t >> 8) & 0xFF), (int)((t >> 16) & 0xFF));
    bk = QColor((int)(b & 0xFF), (int)((b >> 8) & 0xFF), (int)((b >> 16) & 0xFF));
  }

  const bool isHot = (i == Hot) && (ExStyle & LVS_EX_ONECLICKACTIVATE);
  const QFont baseFont = p->font();
  QFont labelFont = baseFont;
  if (isHot)
  {
    labelFont.setUnderline(true);
    if (!selected)
      textColor = native ? g_QwTheme.Link : QColor(0x00, 0x66, 0xCC);
  }

  // white is default color
  if (bk != QColor(Qt::white))
    p->fillRect(cell, native && g_QwTheme.Dark ? Qw_Mix(g_QwTheme.Base, bk, 0.3) : bk);

  if (ExStyle & LVS_EX_CHECKBOXES)
  {
    const QRect c = CheckRect(i);
    if (native)
      Qw_NativeCheck(p, c, false, (state >> 12) == 2, isEnabled(), false, false);
    else
    {
      p->fillRect(c, QColor(0x33, 0x33, 0x33));
      p->fillRect(c.adjusted(1, 1, -1, -1), Qt::white);
      if ((state >> 12) == 2)
      {
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(QPen(QColor(0x21, 0x21, 0x21), 1.4));
        const QPointF pts[3] = { QPointF(c.x() + 2.8, c.y() + 6.5), QPointF(c.x() + 5.3, c.y() + 9.2), QPointF(c.x() + 10.4, c.y() + 3.8) };
        p->drawPolyline(pts, 3);
        p->restore();
      }
    }
  }

  const QRect iconRect = IconRect(i);
  if (!iconRect.isEmpty())
  {
    const HIMAGELIST list = Mode() == LVS_ICON ? LargeImages : SmallImages;
    if (list)
    {
      p->save();
      if (IsReport())
        p->setClipRect(QRect(cell.x() + ColumnLeft(0), cell.y(), Columns.empty() ? 0 : Columns[0].Width - 1, cell.height()));
      Qw_DrawIconTinted(p, iconRect, Qw_ImageListPixmap(list, Image(i)), selected && strong);
      p->restore();
    }
  }

  const QColor selBk = native ?
      (strong ? g_QwTheme.Accent : Qw_Mix(g_QwTheme.Base, g_QwTheme.Text, 0.14)) :
      (strong ? k_WinHighlight : k_WinInactiveHighlight);
  const QColor selText = native ?
      (strong ? g_QwTheme.AccentText : g_QwTheme.Text) :
      (strong ? QColor(Qt::white) : QColor(Qt::black));
  const QRect label = LabelRect(i);
  const bool full = IsReport() && (ExStyle & LVS_EX_FULLROWSELECT);
  QRect selRect = label;
  if (full)
    selRect = QRect(cell.x(), cell.y(), cell.width(), cell.height());
  if (full && Columns.size() > 0)
  {
    const int x = cell.x() + ColumnLeft(0) + LabelStart();
    if (ColumnLeft(0) == 0)
      selRect.setLeft(x);
  }
  const QRect selBox = selRect.adjusted(0, 0, 0, !full && Mode() == LVS_ICON ? 0 : -1);
  if (selected && !editing)
  {
    if (native)
      Qw_NativeBox(p, selBox, selBk, QColor(), 4);
    else
      p->fillRect(selBox, selBk);
  }

  p->setPen(selected ? selText : textColor);
  if (!editing)
  {
    const QString s = Text(i, 0);
    p->setFont(labelFont);
    if (Mode() == LVS_ICON)
    {
      p->save();
      p->setClipRect(label);
      p->drawText(label.adjusted(0, 0, 0, 100), Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap | Qt::TextWrapAnywhere, s);
      p->restore();
    }
    else
    {
      const QRect r = label.adjusted(k_LabelPad, 0, -k_LabelPad + 1, -1);
      const QString t = p->fontMetrics().horizontalAdvance(s) > r.width() ?
          p->fontMetrics().elidedText(s, Qt::ElideRight, r.width()) : s;
      p->drawText(r, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine | Qt::TextDontClip, t);
    }
    p->setFont(baseFont);
  }

  if (IsReport())
  {
    p->setPen(selected && full ? selText : isHot ? (native ? g_QwTheme.Text : QColor(Qt::black)) : textColor);
    const int right = viewport()->width();
    int x = cell.x();
    for (int c: Order)
    {
      const CColumn &col = Columns[(size_t)c];
      const int left = x;
      x += col.Width;
      if (c == 0 || x <= 0 || left >= right || col.Width <= k_SubPad)
        continue;
      const QString s = Text(i, col.SubItem);
      if (s.isEmpty())
        continue;
      QRect r(left + k_SubPad, cell.y(), col.Width - k_SubPad * 2 + 1, cell.height() - 1);
      const int textWidth = p->fontMetrics().horizontalAdvance(s);
      // we use the right padding, if it's enough to show full text
      if (textWidth > r.width() && textWidth < col.Width - k_SubPad && (col.Fmt & 3) == LVCFMT_LEFT)
        r.setWidth(col.Width - k_SubPad);
      const QString t = textWidth > r.width() ?
          p->fontMetrics().elidedText(s, Qt::ElideRight, r.width()) : s;
      const int fmt = col.Fmt & 3;
      p->drawText(r, (fmt == LVCFMT_RIGHT ? Qt::AlignRight : fmt == LVCFMT_CENTER ? Qt::AlignHCenter : Qt::AlignLeft)
          | Qt::AlignVCenter | Qt::TextSingleLine, t);
    }
  }

  if (i == Focused && active && !editing && !(native && selected))
    Qw_DrawFocusRect(p, selBox);
}

void CListWidget::paintEvent(QPaintEvent *)
{
  QPainter p(viewport());
  if (g_QwTheme.Native)
    p.fillRect(viewport()->rect(), isEnabled() ? g_QwTheme.Base : g_QwTheme.Window);
  else
    p.fillRect(viewport()->rect(), isEnabled() ? QColor(Qt::white) : QColor(0xF0, 0xF0, 0xF0));
  const QColor grid = g_QwTheme.Native ? Qw_Mix(g_QwTheme.Base, g_QwTheme.Text, 0.08) : QColor(0xF0, 0xF0, 0xF0);
  if (!Redraw)
    return;
  p.setFont(font());
  bool custom = false;
  {
    NMLVCUSTOMDRAW d;
    memset(&d, 0, sizeof(d));
    d.nmcd.dwDrawStage = CDDS_PREPAINT;
    custom = (Qw_Notify(H, d.nmcd.hdr, NM_CUSTOMDRAW) & CDRF_NOTIFYITEMDRAW) != 0;
  }
  const bool active = hasFocus() || (Edit != NULL);
  int first, last;
  VisibleRange(first, last);
  if (IsReport() && (ExStyle & LVS_EX_GRIDLINES))
  {
    p.setPen(grid);
    const int row = RowHeight();
    for (int y = row - 1; y < viewport()->height(); y += row)
      p.drawLine(0, y, viewport()->width(), y);
  }
  const int focused = Focused;
  if (IsReport() && Columns.empty())
    last = -1;
  for (int i = first; i <= last && i < Count(); i++)
    if (i != focused || Mode() != LVS_ICON)
      DrawItem(&p, i, custom, active);
  // full label of the focused item is drawn above other items
  if (Mode() == LVS_ICON && focused >= first && focused <= last && focused < Count())
    DrawItem(&p, focused, custom, active);
  if (IsReport() && (ExStyle & LVS_EX_GRIDLINES))
  {
    p.setPen(grid);
    int x = -Offset().x();
    for (int c: Order)
    {
      x += Columns[(size_t)c].Width;
      p.drawLine(x - 1, 0, x - 1, viewport()->height());
    }
  }
  if (Marquee && WasDragged)
  {
    const QPoint o = Offset();
    const QRect r = QRect(MarqueeStart - o, MarqueeEnd - o).normalized();
    const QColor accent = g_QwTheme.Native ? g_QwTheme.Accent : k_WinHighlight;
    p.fillRect(r, QColor(accent.red(), accent.green(), accent.blue(), 80));
    p.setPen(accent);
    p.drawRect(r.adjusted(0, 0, -1, -1));
  }
}

// ---------- events ----------

bool CListWidget::event(QEvent *e)
{
  if (e->type() == QEvent::KeyPress)
  {
    QKeyEvent *k = static_cast<QKeyEvent *>(e);
    if ((k->key() == Qt::Key_Tab || k->key() == Qt::Key_Backtab) && Qw_MainOf(this))
    {
      // 7-Zip processes Tab key in LVN_KEYDOWN notification
      keyPressEvent(k);
      return true;
    }
  }
  else if (e->type() == QEvent::FontChange || e->type() == QEvent::EnabledChange)
  {
    if (H)
    {
      if (e->type() == QEvent::FontChange && Qw_MainOf(this))
        SetColumnScale(Qw_ColumnScale());
      Changed();
    }
  }
  return QAbstractScrollArea::event(e);
}

bool CListWidget::viewportEvent(QEvent *e)
{
  if (e->type() == QEvent::ToolTip)
  {
    // Windows shows full name, if the label is truncated
    QHelpEvent *h = static_cast<QHelpEvent *>(e);
    const int i = ItemAt(h->pos(), true);
    if (IsGood(i) && Mode() != LVS_ICON)
    {
      const QRect r = LabelRect(i);
      const QString s = Text(i, 0);
      if (r.contains(h->pos()) && fontMetrics().horizontalAdvance(s) + k_LabelPad * 2 > r.width())
      {
        QToolTip::showText(h->globalPos(), s.toHtmlEscaped(), viewport(), r);
        return true;
      }
    }
    QToolTip::hideText();
    return true;
  }
  if (e->type() == QEvent::Leave)
    SetHot(-1);
  return QAbstractScrollArea::viewportEvent(e);
}

void CListWidget::resizeEvent(QResizeEvent *)
{
  UpdateLayout();
  if (Edit)
    EndEdit(true);
}

void CListWidget::scrollContentsBy(int, int)
{
  if (Edit)
    EndEdit(true);
  Header->update();
  viewport()->update();
}

void CListWidget::focusInEvent(QFocusEvent *)
{
  viewport()->update();
  Qw_Send(H, WM_SETFOCUS, 0, 0);
}

void CListWidget::focusOutEvent(QFocusEvent *)
{
  EditTimer.stop();
  viewport()->update();
  Qw_Send(H, WM_KILLFOCUS, 0, 0);
}

void CListWidget::MoveTo(int i, Qt::KeyboardModifiers m)
{
  if (Count() == 0)
    return;
  i = qBound(0, i, Count() - 1);
  const bool single = (Style & LVS_SINGLESEL) != 0;
  if ((m & Qt::ShiftModifier) && !single)
  {
    if (!IsGood(Mark))
      Mark = IsGood(Focused) ? Focused : 0;
    SelectRange(Mark, i, !(m & Qt::ControlModifier));
  }
  else if (!(m & Qt::ControlModifier))
  {
    SelectOnly(i);
    Mark = i;
  }
  if (!IsGood(i))
    return;
  SetFocusItem(i);
  EnsureVisible(i, false);
}

bool CListWidget::OnKey(QKeyEvent *e)
{
  const Qt::KeyboardModifiers m = e->modifiers();
  const int n = Count();
  const int cur = IsGood(Focused) ? Focused : -1;
  const bool alt = (m & Qt::AltModifier) != 0;
  int line = 1, side = 0; // steps for up/down and left/right
  const int per = PerLine();
  switch (Mode())
  {
    case LVS_REPORT: break;
    case LVS_LIST: line = 1; side = per; break;
    default: line = per; side = 1; break;
  }
  const int key = e->key();
  switch (key)
  {
    case Qt::Key_Up:
    case Qt::Key_Down:
      if (alt || n == 0)
        return true;
      if (cur < 0)
        MoveTo(0, m);
      else
      {
        const int next = cur + (key == Qt::Key_Up ? -line : line);
        if (IsGood(next))
          MoveTo(next, m);
        else if (NumSelected == 0 && !(m & Qt::ControlModifier))
          MoveTo(cur, m);
      }
      return true;
    case Qt::Key_Left:
    case Qt::Key_Right:
      if (alt)
        return true;
      if (IsReport())
      {
        QScrollBar *h = horizontalScrollBar();
        h->setValue(h->value() + (key == Qt::Key_Left ? -1 : 1) * h->singleStep());
      }
      else if (n != 0)
        MoveTo(cur < 0 ? 0 : cur + (key == Qt::Key_Left ? -side : side), m);
      return true;
    case Qt::Key_Home: MoveTo(0, m); return true;
    case Qt::Key_End: MoveTo(n - 1, m); return true;
    case Qt::Key_PageUp:
    case Qt::Key_PageDown:
    {
      if (n == 0)
        return true;
      const bool up = (key == Qt::Key_PageUp);
      int next;
      if (IsReport())
      {
        const int rows = PageRows();
        const int top = verticalScrollBar()->value();
        const int edge = up ? top : top + rows - 1;
        next = (cur >= top && cur < top + rows && cur != edge) ? edge : cur + (up ? -(rows - 1) : rows - 1);
      }
      else if (Mode() == LVS_LIST)
        next = cur + (up ? -1 : 1) * per * qMax(1, viewport()->width() / Cell().width());
      else
        next = cur + (up ? -1 : 1) * per * qMax(1, viewport()->height() / Cell().height());
      MoveTo(next, m);
      return true;
    }
    case Qt::Key_Return:
    case Qt::Key_Enter:
    {
      if (!Qw_MainOf(this))
        return false; // dialog calls default button
      NMHDR hdr;
      Qw_Notify(H, hdr, NM_RETURN);
      if (Qw_IsAlive(H))
        ActivateItem();
      return true;
    }
    case Qt::Key_Space:
      if (cur < 0 || (alt && !(m & Qt::ControlModifier)))
        return true;
      if (!Search.isEmpty() && SearchTime.isValid() && SearchTime.elapsed() < 1000 && !(m & Qt::ControlModifier))
        return false; // it's character of the name
      if (ExStyle & LVS_EX_CHECKBOXES)
      {
        const UINT check = (Items[(size_t)cur].State >> 12) == 2 ? 1 : 2;
        SetState(cur, INDEXTOSTATEIMAGEMASK(check), LVIS_STATEIMAGEMASK);
        return true;
      }
      if (m & Qt::ControlModifier)
        SetState(cur, IsSelected(cur) ? 0 : LVIS_SELECTED, LVIS_SELECTED);
      else if ((m & Qt::ShiftModifier) && !(Style & LVS_SINGLESEL))
        SelectRange(IsGood(Mark) ? Mark : cur, cur, true);
      else
        SetState(cur, LVIS_SELECTED, LVIS_SELECTED);
      if (!(m & Qt::ShiftModifier))
        Mark = cur;
      return true;
    case Qt::Key_Shift:
    case Qt::Key_Control:
    case Qt::Key_Alt:
      return false;
  }
  if (key == Qt::Key_Menu || (key == Qt::Key_F10 && (m & Qt::ShiftModifier)))
  {
    Qw_Send(H, WM_CONTEXTMENU, (WPARAM)H, MAKELPARAM(-1, -1));
    return true;
  }
  return false;
}

void CListWidget::TypeSearch(const QString &s)
{
  const int n = Count();
  if (n == 0 || s.isEmpty() || !s[0].isPrint())
    return;
  if (!SearchTime.isValid() || SearchTime.elapsed() > 1000)
    Search.clear();
  SearchTime.start();
  Search += s;
  bool same = true; // the same key moves to the next item
  for (const QChar c: std::as_const(Search))
    if (c.toLower() != Search[0].toLower())
      same = false;
  const QString pattern = same ? Search.left(1) : Search;
  int start = IsGood(Focused) ? Focused : -1;
  if (same)
    start++;
  start = qMax(start, 0);
  for (int k = 0; k < n; k++)
  {
    const int i = (start + k) % n;
    if (Text(i, 0).startsWith(pattern, Qt::CaseInsensitive))
    {
      MoveTo(i, Qt::NoModifier);
      return;
    }
  }
}

void CListWidget::keyPressEvent(QKeyEvent *e)
{
  EditTimer.stop();
  e->accept();
  if (!Qw_SendKey(H, e))
    return;
  const int vk = Qw_KeyToVk(e);
  if (vk != 0)
  {
    NMLVKEYDOWN n;
    memset(&n, 0, sizeof(n));
    n.wVKey = (WORD)vk;
    const LRESULT res = Qw_Notify(H, n.hdr, LVN_KEYDOWN);
    if (!Qw_IsAlive(H) || res)
      return;
  }
  if (OnKey(e) || !Qw_IsAlive(H))
    return;
  const bool alt = (e->modifiers() & Qt::AltModifier) != 0;
  const bool ctrl = (e->modifiers() & Qt::ControlModifier) != 0;
  if (vk != 0 || !e->text().isEmpty())
  {
    if (!Qw_SendChar(H, e))
      return;
    if (!alt && !ctrl && !e->text().isEmpty() && e->text()[0].isPrint())
    {
      TypeSearch(e->text());
      return;
    }
  }
  e->ignore(); // the parent dialog or menu bar can process it
}

void CListWidget::SetHot(int i)
{
  if (!(ExStyle & (LVS_EX_ONECLICKACTIVATE | LVS_EX_TRACKSELECT)))
    i = -1;
  if (i == Hot)
    return;
  Hot = i;
  HoverTimer.stop();
  if (i >= 0)
    HoverTimer.start(QApplication::styleHints()->mouseDoubleClickInterval());
  viewport()->setCursor(i >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
  viewport()->update();
}

void CListWidget::mousePressEvent(QMouseEvent *e)
{
  EditTimer.stop();
  HoverTimer.stop();
  const QPoint pos = e->position().toPoint();
  const Qt::MouseButton b = e->button();
  if (b != Qt::LeftButton && b != Qt::RightButton)
    return;
  const bool hadFocus = hasFocus();
  setFocus(Qt::MouseFocusReason);
  if (!Qw_IsAlive(H))
    return;
  const int i = ItemAt(pos, true);
  PressButton = b;
  PressIndex = i;
  PressPos = pos;
  WasDragged = false;
  Marquee = false;
  PressWasSelected = i >= 0 && IsSelected(i);
  PressCanEdit = b == Qt::LeftButton && hadFocus && i >= 0 && i == Focused && PressWasSelected && NumSelected == 1
      && (Style & LVS_EDITLABELS) && !(ExStyle & LVS_EX_ONECLICKACTIVATE) && LabelRect(i).contains(pos)
      && !(e->modifiers() & (Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier));

  if (i >= 0 && CheckRect(i).contains(pos))
  {
    if (b == Qt::LeftButton)
    {
      const UINT check = (Items[(size_t)i].State >> 12) == 2 ? 1 : 2;
      SetState(i, INDEXTOSTATEIMAGEMASK(check), LVIS_STATEIMAGEMASK);
    }
    return;
  }
  const bool shift = (e->modifiers() & Qt::ShiftModifier) && !(Style & LVS_SINGLESEL);
  const bool ctrl = (e->modifiers() & Qt::ControlModifier) != 0;
  if (i < 0)
  {
    if (!shift && !ctrl)
      SelectOnly(-1);
    if (b == Qt::LeftButton && !(Style & LVS_SINGLESEL))
    {
      Marquee = true;
      MarqueeStart = MarqueeEnd = pos + Offset();
      MarqueeBase.assign(Items.size(), false);
      for (size_t k = 0; k < Items.size(); k++)
        MarqueeBase[k] = IsSelected((int)k);
    }
    return;
  }
  if (b == Qt::RightButton)
  {
    if (!PressWasSelected)
    {
      if (!ctrl)
        SelectOnly(i);
      else
        SetState(i, LVIS_SELECTED, LVIS_SELECTED);
      Mark = i;
    }
    if (IsGood(i))
      SetFocusItem(i);
    return;
  }
  if (shift)
  {
    if (!IsGood(Mark))
      Mark = IsGood(Focused) ? Focused : 0;
    SelectRange(Mark, i, !ctrl);
  }
  else if (ctrl)
  {
    if (!PressWasSelected)
      SetState(i, LVIS_SELECTED, LVIS_SELECTED);
    Mark = i;
  }
  else
  {
    if (!PressWasSelected)
      SelectOnly(i);
    Mark = i;
  }
  if (IsGood(i))
    SetFocusItem(i);
}

void CListWidget::UpdateMarquee()
{
  if (!Marquee)
    return;
  const QPoint pos = viewport()->mapFromGlobal(QCursor::pos());
  QScrollBar *v = verticalScrollBar();
  QScrollBar *h = horizontalScrollBar();
  if (pos.y() < 0) v->setValue(v->value() - v->singleStep());
  if (pos.y() >= viewport()->height()) v->setValue(v->value() + v->singleStep());
  if (pos.x() < 0) h->setValue(h->value() - h->singleStep());
  if (pos.x() >= viewport()->width()) h->setValue(h->value() + h->singleStep());
  const QPoint o = Offset();
  MarqueeEnd = pos + o;
  const QRect r = QRect(MarqueeStart, MarqueeEnd).normalized();
  const bool ctrl = (QGuiApplication::keyboardModifiers() & Qt::ControlModifier) != 0;
  for (int i = 0; i < Count() && (size_t)i < MarqueeBase.size(); i++)
  {
    bool inside;
    const QRect cell = CellRect(i).translated(o);
    if (cell.bottom() < r.top() - 200 || cell.top() > r.bottom())
      inside = false;
    else if (IsReport() && (ExStyle & LVS_EX_FULLROWSELECT))
      inside = cell.intersects(r);
    else if (!cell.adjusted(0, 0, 0, 200).intersects(r))
      inside = false;
    else
      inside = (IconRect(i) | LabelRect(i)).translated(o).intersects(r);
    const bool base = MarqueeBase[(size_t)i];
    const bool sel = inside ? (ctrl ? !base : true) : base;
    if (sel != IsSelected(i))
      SetStateOne(i, sel ? LVIS_SELECTED : 0, LVIS_SELECTED);
  }
  viewport()->update();
}

void CListWidget::mouseMoveEvent(QMouseEvent *e)
{
  const QPoint pos = e->position().toPoint();
  if (PressButton == Qt::NoButton || !(e->buttons() & PressButton))
  {
    SetHot(ItemAt(pos, true));
    return;
  }
  if (!WasDragged)
  {
    if ((pos - PressPos).manhattanLength() < QApplication::startDragDistance())
      return;
    WasDragged = true;
    if (Marquee)
      ScrollTimer.start(50);
    else if (PressIndex >= 0 && IsGood(PressIndex))
    {
      const UINT code = PressButton == Qt::LeftButton ? LVN_BEGINDRAG : LVN_BEGINRDRAG;
      const int i = PressIndex;
      PressButton = Qt::NoButton;
      PressIndex = -1;
      NotifyItem(code, i, PressPos);
      return;
    }
  }
  if (Marquee)
    UpdateMarquee();
}

void CListWidget::mouseReleaseEvent(QMouseEvent *e)
{
  const QPoint pos = e->position().toPoint();
  if (e->button() != PressButton || PressButton == Qt::NoButton)
    return;
  PressButton = Qt::NoButton;
  ScrollTimer.stop();
  const bool dragged = WasDragged;
  WasDragged = false;
  if (Marquee)
  {
    Marquee = false;
    viewport()->update();
    NotifyItem(NM_CLICK, -1, pos, -1);
    return;
  }
  if (dragged)
    return;
  const int i = PressIndex;
  int sub = 0;
  if (IsReport())
  {
    int x = -Offset().x();
    for (int c: Order)
    {
      if (pos.x() >= x && pos.x() < x + Columns[(size_t)c].Width)
        sub = c;
      x += Columns[(size_t)c].Width;
    }
  }
  if (e->button() == Qt::RightButton)
  {
    const LRESULT res = NotifyItem(NM_RCLICK, i, pos, sub);
    if (Qw_IsAlive(H) && !res)
    {
      const QPoint g = viewport()->mapToGlobal(pos);
      Qw_Send(H, WM_CONTEXTMENU, (WPARAM)H, MAKELPARAM(g.x(), g.y()));
    }
    return;
  }
  const bool ctrl = (e->modifiers() & Qt::ControlModifier) != 0;
  const bool shift = (e->modifiers() & Qt::ShiftModifier) != 0;
  if (IsGood(i) && PressWasSelected && !CheckRect(i).contains(pos))
  {
    // it wasn't drag operation
    if (ctrl && !shift)
      SetState(i, 0, LVIS_SELECTED);
    else if (!ctrl && !shift)
      SelectOnly(i);
  }
  if (PressCanEdit && LabelRect(i).contains(pos))
  {
    EditTimerIndex = i;
    EditTimer.start(QApplication::styleHints()->mouseDoubleClickInterval() + 50);
  }
  PressCanEdit = false;
  NotifyItem(NM_CLICK, i, pos, sub);
  if (!Qw_IsAlive(H))
    return;
  if ((ExStyle & LVS_EX_ONECLICKACTIVATE) && IsGood(i) && !ctrl && !shift && ItemAt(pos, true) == i)
    ActivateItem();
}

void CListWidget::mouseDoubleClickEvent(QMouseEvent *e)
{
  EditTimer.stop();
  if (e->button() != Qt::LeftButton)
  {
    mousePressEvent(e);
    return;
  }
  const QPoint pos = e->position().toPoint();
  const int i = ItemAt(pos, true);
  if (i >= 0 && CheckRect(i).contains(pos))
  {
    mousePressEvent(e);
    return;
  }
  PressButton = Qt::NoButton;
  Marquee = false;
  if (i >= 0 && !IsSelected(i) && !(e->modifiers() & Qt::ControlModifier))
  {
    SelectOnly(i);
    SetFocusItem(i);
  }
  NotifyItem(NM_DBLCLK, i, pos);
  if (Qw_IsAlive(H) && i >= 0 && !(ExStyle & LVS_EX_ONECLICKACTIVATE))
    ActivateItem();
}

void CListWidget::wheelEvent(QWheelEvent *e)
{
  if (IsReport())
  {
    static int rest = 0;
    if (e->angleDelta().y() == 0)
    {
      horizontalScrollBar()->setValue(horizontalScrollBar()->value() - e->angleDelta().x() / 2);
      return;
    }
    rest += e->angleDelta().y() * QApplication::wheelScrollLines();
    const int rows = rest / 120;
    rest -= rows * 120;
    verticalScrollBar()->setValue(verticalScrollBar()->value() - rows);
    e->accept();
    return;
  }
  QScrollBar *s = Mode() == LVS_LIST ? horizontalScrollBar() : verticalScrollBar();
  const int step = e->angleDelta().y() > 0 ? -1 : 1;
  s->setValue(s->value() + step * s->singleStep() * (Mode() == LVS_LIST ? 1 : 3));
  e->accept();
}

// Qt sends the event after mouse press in X11. But Windows sends it after mouse release
void CListWidget::contextMenuEvent(QContextMenuEvent *e) { e->accept(); }

// ---------- edit of label ----------

void CListWidget::StartEdit(int i)
{
  if (!IsGood(i))
    return;
  if (Edit)
    EndEdit(true);
  EnsureVisible(i, false);
  Edit = new CQwEdit(viewport());
  Edit->setFont(font());
  EditHandle = Qw_NewHandle(kQw_Edit, Edit, H, 1, 0);
  EditIndex = i;
  Edit->setText(Text(i, 0));
  Edit->setProperty("labelEdit", true);
  Edit->setProperty("oldText", Edit->text());

  LV_DISPINFOW d;
  memset(&d, 0, sizeof(d));
  std::wstring text = Edit->text().toStdWString();
  d.item.mask = LVIF_TEXT;
  d.item.iItem = i;
  d.item.lParam = Items[(size_t)i].Param;
  d.item.pszText = &text[0];
  if (Qw_Notify(H, d.hdr, LVN_BEGINLABELEDITW) || !Edit)
  {
    if (Edit)
    {
      Edit->deleteLater();
      Edit = NULL;
      EditHandle->Alive = false;
      EditHandle = NULL;
      EditIndex = -1;
    }
    return;
  }
  auto place = [this]()
  {
    if (!Edit || !IsGood(EditIndex))
      return;
    const QRect r = LabelRect(EditIndex);
    if (Mode() == LVS_ICON)
    {
      const int w = qBound(50, fontMetrics().horizontalAdvance(Edit->text()) + 16, 160);
      Edit->setGeometry(r.center().x() - w / 2, r.y() - 1, w, LineHeight() + 5);
    }
    else
    {
      const int w = fontMetrics().horizontalAdvance(Edit->text()) + 18;
      Edit->setGeometry(r.x() - 1, r.y() - 1, qMin(w, viewport()->width() - r.x()), r.height() + 1);
    }
  };
  place();
  connect(Edit, &QLineEdit::textChanged, Edit, place);
  Edit->installEventFilter(this);
  Edit->selectAll();
  Edit->show();
  Edit->setFocus(Qt::OtherFocusReason);
  viewport()->update();
}

void CListWidget::EndEdit(bool cancel)
{
  if (!Edit || EditIsClosing)
    return;
  EditIsClosing = true;
  const int i = EditIndex;
  std::wstring text = Edit->text().toStdWString();
  // Windows also sends (pszText == NULL), if the text was not changed
  if (Edit->property("oldText").toString() == Edit->text())
    cancel = true;
  const bool hadFocus = Edit->hasFocus();
  Edit->removeEventFilter(this);
  Edit->hide();
  Edit->deleteLater();
  Edit = NULL;
  if (EditHandle)
  {
    EditHandle->Alive = false;
    H->Children.removeOne(EditHandle);
    EditHandle = NULL;
  }
  EditIndex = -1;
  EditIsClosing = false;
  viewport()->update();
  if (hadFocus)
    setFocus(Qt::OtherFocusReason);
  if (!IsGood(i))
    return;
  LV_DISPINFOW d;
  memset(&d, 0, sizeof(d));
  d.item.iItem = i;
  d.item.lParam = Items[(size_t)i].Param;
  if (!cancel)
  {
    d.item.mask = LVIF_TEXT;
    d.item.pszText = &text[0];
    d.item.cchTextMax = (int)text.size() + 1;
  }
  const LRESULT res = Qw_Notify(H, d.hdr, LVN_ENDLABELEDITW);
  if (!cancel && res && Qw_IsAlive(H) && IsGood(i) && !Items[(size_t)i].IsCallback)
  {
    if (Items[(size_t)i].Texts.empty())
      Items[(size_t)i].Texts.resize(1);
    Items[(size_t)i].Texts[0] = QString::fromStdWString(text);
    Changed();
  }
}

bool CListWidget::eventFilter(QObject *o, QEvent *e)
{
  if (o == Edit && Edit)
  {
    if (e->type() == QEvent::KeyPress || e->type() == QEvent::ShortcutOverride)
    {
      const int k = static_cast<QKeyEvent *>(e)->key();
      if (e->type() == QEvent::ShortcutOverride)
      {
        e->accept();
        return true;
      }
      if (k == Qt::Key_Escape) { EndEdit(true); return true; }
      if (k == Qt::Key_Return || k == Qt::Key_Enter) { EndEdit(false); return true; }
      if (k == Qt::Key_Tab || k == Qt::Key_Backtab) return true;
    }
    else if (e->type() == QEvent::FocusOut)
    {
      if (static_cast<QFocusEvent *>(e)->reason() != Qt::PopupFocusReason)
      {
        EndEdit(false);
        return false;
      }
    }
  }
  return QAbstractScrollArea::eventFilter(o, e);
}

// ---------- header ----------

int CHeader::ColumnAt(int x, int *divider) const
{
  if (divider)
    *divider = -1;
  int left = -List->horizontalScrollBar()->value();
  int res = -1;
  for (int c: List->Order)
  {
    const int right = left + List->Columns[(size_t)c].Width;
    if (divider && x >= right - k_DividerZone && x < right + k_DividerZone)
      *divider = c;
    if (x >= left && x < right)
      res = c;
    left = right;
  }
  return res;
}

void CHeader::Notify(int column, UINT code)
{
  NMLISTVIEW n;
  memset(&n, 0, sizeof(n));
  n.iItem = -1;
  n.iSubItem = column;
  Qw_Notify(List->H, n.hdr, code);
}

void CHeader::mousePressEvent(QMouseEvent *e)
{
  const int x = (int)e->position().x();
  int divider;
  const int c = ColumnAt(x, &divider);
  if (e->button() != Qt::LeftButton)
    return;
  StartX = x;
  if (List->Edit)
    List->EndEdit(false);
  if (divider >= 0)
  {
    Resizing = divider;
    StartWidth = List->Columns[(size_t)divider].Width;
  }
  else if (!(List->Style & LVS_NOSORTHEADER))
    Pressed = c;
  update();
}

void CHeader::mouseMoveEvent(QMouseEvent *e)
{
  const int x = (int)e->position().x();
  if (Resizing >= 0)
  {
    List->Columns[(size_t)Resizing].Width = qMax(0, StartWidth + x - StartX);
    List->UpdateLayout();
    List->viewport()->update();
    return;
  }
  if (Pressed >= 0 && (e->buttons() & Qt::LeftButton))
  {
    if (Moving < 0 && (List->ExStyle & LVS_EX_HEADERDRAGDROP) && qAbs(x - StartX) > QApplication::startDragDistance())
      Moving = Pressed;
    if (Moving >= 0)
    {
      MoveTarget = x < 0 ? List->Order.front() : ColumnAt(x, NULL);
      if (MoveTarget < 0 && !List->Order.empty())
        MoveTarget = List->Order.back();
    }
    update();
    return;
  }
  int divider;
  const int c = ColumnAt(x, &divider);
  setCursor(divider >= 0 ? Qt::SplitHCursor : Qt::ArrowCursor);
  if (c != Hot)
  {
    Hot = c;
    update();
  }
}

void CHeader::mouseReleaseEvent(QMouseEvent *e)
{
  const int x = (int)e->position().x();
  if (e->button() == Qt::RightButton)
  {
    // the header is parent of this notification, and the list forwards it to the panel
    NMITEMACTIVATE n;
    memset(&n, 0, sizeof(n));
    n.hdr.hwndFrom = List->HeaderHandle;
    n.hdr.code = NM_RCLICK;
    const QPoint g = QCursor::pos();
    n.ptAction.x = g.x();
    n.ptAction.y = g.y();
    n.iItem = -1;
    Qw_Send(List->H->Parent, WM_NOTIFY, 0, (LPARAM)&n);
    return;
  }
  if (e->button() != Qt::LeftButton)
    return;
  const int pressed = Pressed;
  const bool resized = Resizing >= 0;
  const int moving = Moving, target = MoveTarget;
  Pressed = Resizing = Moving = MoveTarget = -1;
  update();
  if (resized)
    return;
  if (moving >= 0)
  {
    if (target >= 0 && target != moving)
    {
      std::vector<int> &o = List->Order;
      const auto from = std::find(o.begin(), o.end(), moving) - o.begin();
      const auto to = std::find(o.begin(), o.end(), target) - o.begin();
      o.erase(o.begin() + from);
      o.insert(o.begin() + to, moving);
      List->viewport()->update();
    }
    return;
  }
  if (pressed >= 0 && rect().contains(e->position().toPoint()) && ColumnAt(x, NULL) == pressed)
    Notify(pressed, LVN_COLUMNCLICK);
}

void CHeader::mouseDoubleClickEvent(QMouseEvent *e)
{
  int divider;
  ColumnAt((int)e->position().x(), &divider);
  if (e->button() == Qt::LeftButton && divider >= 0)
  {
    List->Columns[(size_t)divider].Width = List->AutoWidth(divider, false);
    List->UpdateLayout();
    List->viewport()->update();
    return;
  }
  mousePressEvent(e);
}

void CHeader::paintEvent(QPaintEvent *)
{
  QPainter p(this);
  const bool native = g_QwTheme.Native;
  const CQwTheme &theme = g_QwTheme;
  p.fillRect(rect(), native ? theme.Base : QColor(Qt::white));
  if (native)
    p.fillRect(QRect(0, height() - 1, width(), 1), theme.Line);
  p.setFont(List->font());
  int left = -List->horizontalScrollBar()->value();
  for (int c: List->Order)
  {
    const CColumn &col = List->Columns[(size_t)c];
    const QRect r(left, 0, col.Width, height());
    left += col.Width;
    if (r.right() < 0 || r.left() > width())
      continue;
    if (c == Pressed && Moving < 0)
      p.fillRect(r.adjusted(0, 0, -1, native ? -1 : 0), native ? theme.Down : QColor(0xBC, 0xDC, 0xF4));
    else if (c == Hot && Resizing < 0 && !(List->Style & LVS_NOSORTHEADER))
      p.fillRect(r.adjusted(0, 0, -1, native ? -1 : 0), native ? theme.Hot : QColor(0xD9, 0xEB, 0xF9));
    if (native)
      p.fillRect(QRect(r.right(), 7, 1, height() - 14), theme.Line);
    else
      p.fillRect(QRect(r.right(), 0, 1, height()), QColor(0xE5, 0xE5, 0xE5));
    if (Moving >= 0 && c == MoveTarget && c != Moving)
      p.fillRect(QRect(r.left(), 0, r.width(), 2), native ? theme.Accent : k_WinHighlight);
    const QRect t = r.adjusted(k_SubPad, 0, -k_SubPad, 0);
    if (t.width() <= 0)
      continue;
    const int fmt = col.Fmt & 3;
    p.setPen(native ? Qw_Mix(theme.Text, theme.Base, 0.3) : QColor(Qt::black));
    p.drawText(t, (fmt == LVCFMT_RIGHT ? Qt::AlignRight : fmt == LVCFMT_CENTER ? Qt::AlignHCenter : Qt::AlignLeft)
        | Qt::AlignVCenter | Qt::TextSingleLine, p.fontMetrics().elidedText(col.Text, Qt::ElideRight, t.width()));
  }
}

// ---------- functions ----------

static CListWidget *GetList(HWND h)
{
  if (!Qw_IsAlive(h) || h->Kind != kQw_List)
    return NULL;
  return static_cast<CListWidget *>(h->W.data());
}

HWND Qw_CreateList(QWidget *parentWidget, HWND parent, int id, LONG_PTR style)
{
  CListWidget *w = new CListWidget(parentWidget, (unsigned)style);
  HWND h = Qw_NewHandle(kQw_List, w, parent, id, style);
  w->H = h;
  w->HeaderHandle = Qw_NewHandle(kQw_Header, w->Header, h, 0, 0);
  if (Qw_MainOf(parentWidget))
  {
    w->setFont(Qw_FontUi());
    w->SetColumnScale(Qw_ColumnScale());
  }
  w->resize(100, 100);
  w->UpdateLayout();
  return h;
}

void Qw_ListSetStyle(HWND h, LONG_PTR style)
{
  if (CListWidget *w = GetList(h))
  {
    w->Style = (unsigned)style;
    w->horizontalScrollBar()->setValue(0);
    w->verticalScrollBar()->setValue(0);
    w->Changed();
    if (w->IsGood(w->Focused))
      w->EnsureVisible(w->Focused, false);
  }
}

void Qw_ListSetRedraw(HWND h, bool redraw)
{
  if (CListWidget *w = GetList(h))
  {
    w->Redraw = redraw;
    if (redraw)
      w->Changed();
  }
}

#define LIST_OR_RETURN(expr, res) \
  QW_GUI(expr) \
  CListWidget *w = GetList(h); \
  if (!w) return res;

BOOL ListView_DeleteAllItems(HWND h)
{
  LIST_OR_RETURN(ListView_DeleteAllItems(h), FALSE)
  if (w->Edit)
    w->EndEdit(true);
  w->EditTimer.stop();
  w->Items.clear();
  w->PrevTexts.clear();
  w->Focused = w->Mark = w->Hot = -1;
  w->NumSelected = 0;
  w->Marquee = false;
  w->PressIndex = -1;
  w->PressButton = Qt::NoButton;
  w->Changed();
  return TRUE;
}

BOOL ListView_DeleteItem(HWND h, int i)
{
  LIST_OR_RETURN(ListView_DeleteItem(h, i), FALSE)
  if (!w->IsGood(i))
    return FALSE;
  if (w->IsSelected(i))
    w->NumSelected--;
  w->Items.erase(w->Items.begin() + i);
  w->PrevTexts.clear();
  if (w->Focused > i || (w->Focused == i && i == w->Count()))
    w->Focused--;
  if (w->Mark > i || (w->Mark == i && i == w->Count()))
    w->Mark--;
  if (w->IsGood(w->Focused))
    w->Items[(size_t)w->Focused].State |= LVIS_FOCUSED;
  w->Changed();
  return TRUE;
}

BOOL ListView_DeleteColumn(HWND h, int i)
{
  LIST_OR_RETURN(ListView_DeleteColumn(h, i), FALSE)
  if (i < 0 || (size_t)i >= w->Columns.size())
    return FALSE;
  w->Columns.erase(w->Columns.begin() + i);
  std::vector<int> order;
  for (int c: w->Order)
    if (c != i)
      order.push_back(c > i ? c - 1 : c);
  w->Order = order;
  w->Changed();
  return TRUE;
}

int ListView_InsertColumn(HWND h, int i, const LVCOLUMN *c)
{
  LIST_OR_RETURN(ListView_InsertColumn(h, i, c), -1)
  const int n = (int)w->Columns.size();
  if (i < 0)
    return -1;
  if (i > n)
    i = n;
  CColumn col;
  if (c->mask & LVCF_FMT)
    col.Fmt = c->fmt;
  if (i == 0)
    col.Fmt = LVCFMT_LEFT; // Windows doesn't support another alignment for first column
  if (c->mask & LVCF_WIDTH)
    col.Width = w->ToPixels(qMax(c->cx, 0));
  if (c->mask & LVCF_TEXT)
    col.Text = Qw_Str(c->pszText);
  col.SubItem = (c->mask & LVCF_SUBITEM) ? c->iSubItem : i;
  w->Columns.insert(w->Columns.begin() + i, col);
  for (int &o: w->Order)
    if (o >= i)
      o++;
  int pos = (c->mask & LVCF_ORDER) ? c->iOrder : i;
  pos = qBound(0, pos, (int)w->Order.size());
  w->Order.insert(w->Order.begin() + pos, i);
  w->Changed();
  return i;
}

BOOL ListView_GetColumn(HWND h, int i, LVCOLUMN *c)
{
  LIST_OR_RETURN(ListView_GetColumn(h, i, c), FALSE)
  if (i < 0 || (size_t)i >= w->Columns.size())
    return FALSE;
  const CColumn &col = w->Columns[(size_t)i];
  if (c->mask & LVCF_FMT)
    c->fmt = col.Fmt;
  if (c->mask & LVCF_WIDTH)
    c->cx = qRound(col.Width / w->ColumnScale);
  if (c->mask & LVCF_SUBITEM)
    c->iSubItem = col.SubItem;
  if (c->mask & LVCF_ORDER)
    c->iOrder = (int)(std::find(w->Order.begin(), w->Order.end(), i) - w->Order.begin());
  if ((c->mask & LVCF_TEXT) && c->pszText)
    Qw_CopyStr(col.Text, c->pszText, c->cchTextMax);
  return TRUE;
}

BOOL ListView_SetColumnOrderArray(HWND h, int count, int *order)
{
  LIST_OR_RETURN(ListView_SetColumnOrderArray(h, count, order), FALSE)
  if ((size_t)count != w->Columns.size())
    return FALSE;
  std::vector<int> v(order, order + count);
  std::vector<int> sorted = v;
  std::sort(sorted.begin(), sorted.end());
  for (int i = 0; i < count; i++)
    if (sorted[(size_t)i] != i)
      return FALSE;
  w->Order = v;
  w->Changed();
  return TRUE;
}

BOOL ListView_GetColumnOrderArray(HWND h, int count, int *order)
{
  LIST_OR_RETURN(ListView_GetColumnOrderArray(h, count, order), FALSE)
  for (int i = 0; i < count && (size_t)i < w->Order.size(); i++)
    order[i] = w->Order[(size_t)i];
  return TRUE;
}

BOOL ListView_SetColumnWidth(HWND h, int i, int width)
{
  LIST_OR_RETURN(ListView_SetColumnWidth(h, i, width), FALSE)
  if (i < 0 || (size_t)i >= w->Columns.size())
    return FALSE;
  if (width == LVSCW_AUTOSIZE || width == LVSCW_AUTOSIZE_USEHEADER)
    width = w->AutoWidth(i, width == LVSCW_AUTOSIZE_USEHEADER);
  else
    width = w->ToPixels(width);
  w->Columns[(size_t)i].Width = qMax(width, 0);
  w->Changed();
  return TRUE;
}

static void SetItemData_FromStruct(CItem &item, const LVITEM *src)
{
  if (src->mask & LVIF_TEXT)
  {
    const size_t sub = (size_t)qMax(src->iSubItem, 0);
    if (src->pszText == LPSTR_TEXTCALLBACKW)
    {
      item.IsCallback = true;
      if (sub < item.Texts.size())
        item.Texts[sub] = QString();
    }
    else
    {
      if (sub >= item.Texts.size())
        item.Texts.resize(sub + 1);
      item.Texts[sub] = src->pszText ? Qw_Str(src->pszText) : QString();
      if (item.Texts[sub].isNull())
        item.Texts[sub] = QStringLiteral("");
    }
  }
  if (src->iSubItem == 0)
  {
    if (src->mask & LVIF_IMAGE)
      item.Image = src->iImage;
    if (src->mask & LVIF_PARAM)
      item.Param = src->lParam;
  }
}

int ListView_InsertItem(HWND h, const LVITEM *src)
{
  LIST_OR_RETURN(ListView_InsertItem(h, src), -1)
  const int i = qBound(0, src->iItem, w->Count());
  CItem item;
  SetItemData_FromStruct(item, src);
  if (w->ExStyle & LVS_EX_CHECKBOXES)
    item.State = INDEXTOSTATEIMAGEMASK(1);
  w->Items.insert(w->Items.begin() + i, item);
  w->PrevTexts.clear();
  if (w->Focused >= i)
    w->Focused++;
  if (w->Mark >= i)
    w->Mark++;
  if (src->mask & LVIF_STATE)
    w->SetState(i, src->state, src->stateMask);
  if (w->Redraw)
    w->Changed();
  else
  {
    w->LayoutIsDirty = true;
    w->MaxLabel = -1;
  }
  return i;
}

BOOL ListView_SetItem(HWND h, const LVITEM *src)
{
  LIST_OR_RETURN(ListView_SetItem(h, src), FALSE)
  if (!w->IsGood(src->iItem))
    return FALSE;
  SetItemData_FromStruct(w->Items[(size_t)src->iItem], src);
  if (src->mask & LVIF_STATE)
    w->SetState(src->iItem, src->state, src->stateMask);
  if (w->Redraw)
    w->viewport()->update();
  w->MaxLabel = -1;
  return TRUE;
}

BOOL ListView_GetItem(HWND h, LVITEM *item)
{
  LIST_OR_RETURN(ListView_GetItem(h, item), FALSE)
  if (!w->IsGood(item->iItem))
    return FALSE;
  const CItem &src = w->Items[(size_t)item->iItem];
  if (item->mask & LVIF_PARAM)
    item->lParam = src.Param;
  if (item->mask & LVIF_IMAGE)
    item->iImage = src.Image;
  if (item->mask & LVIF_STATE)
    item->state = src.State & item->stateMask;
  if ((item->mask & LVIF_TEXT) && item->pszText)
    Qw_CopyStr(w->Text(item->iItem, item->iSubItem), item->pszText, item->cchTextMax);
  return TRUE;
}

void ListView_SetItemCount(HWND h, int n)
{
  LIST_OR_RETURN(ListView_SetItemCount(h, n), )
  if (n > 0)
    w->Items.reserve((size_t)n);
}

int ListView_GetItemCount(HWND h) { LIST_OR_RETURN(ListView_GetItemCount(h), 0) return w->Count(); }
UINT ListView_GetSelectedCount(HWND h) { LIST_OR_RETURN(ListView_GetSelectedCount(h), 0) return (UINT)w->NumSelected; }
int ListView_GetSelectionMark(HWND h) { LIST_OR_RETURN(ListView_GetSelectionMark(h), -1) return w->Mark; }

int ListView_GetNextItem(HWND h, int start, UINT flags)
{
  LIST_OR_RETURN(ListView_GetNextItem(h, start, flags), -1)
  if (flags & LVNI_FOCUSED)
  {
    if (!w->IsGood(w->Focused) || w->Focused <= start)
      return -1;
    if ((flags & LVNI_SELECTED) && !w->IsSelected(w->Focused))
      return -1;
    return w->Focused;
  }
  for (int i = qMax(start, -1) + 1; i < w->Count(); i++)
    if (!(flags & LVNI_SELECTED) || w->IsSelected(i))
      return i;
  return -1;
}

void ListView_SetItemState_Func(HWND h, int i, UINT state, UINT mask)
{
  LIST_OR_RETURN(ListView_SetItemState_Func(h, i, state, mask), )
  w->SetState(i, state, mask);
}

UINT ListView_GetItemState(HWND h, int i, UINT mask)
{
  LIST_OR_RETURN(ListView_GetItemState(h, i, mask), 0)
  return w->IsGood(i) ? (w->Items[(size_t)i].State & mask) : 0;
}

BOOL ListView_SortItems(HWND h, PFNLVCOMPARE compare, LPARAM param)
{
  LIST_OR_RETURN(ListView_SortItems(h, compare, param), FALSE)
  if (w->Edit)
    w->EndEdit(true);
  // the marked item must keep the state
  const int markPos = w->Mark;
  std::vector<int> index(w->Items.size());
  for (size_t i = 0; i < index.size(); i++)
    index[i] = (int)i;
  const std::vector<CItem> &items = w->Items;
  /* it must work without crash for incorrect compare function also.
     So we don't use std::stable_sort() that requires strict weak ordering in some implementations */
  std::vector<int> temp(index.size());
  for (size_t width = 1; width < index.size(); width *= 2)
  {
    for (size_t a = 0; a < index.size(); a += width * 2)
    {
      const size_t mid = std::min(a + width, index.size());
      const size_t end = std::min(a + width * 2, index.size());
      size_t l = a, r = mid, d = a;
      while (l < mid && r < end)
        temp[d++] = compare(items[(size_t)index[l]].Param, items[(size_t)index[r]].Param, param) <= 0 ? index[l++] : index[r++];
      while (l < mid) temp[d++] = index[l++];
      while (r < end) temp[d++] = index[r++];
    }
    index.swap(temp);
  }
  std::vector<CItem> res;
  res.reserve(items.size());
  const int focused = w->Focused;
  for (size_t i = 0; i < index.size(); i++)
  {
    if (index[i] == focused)
      w->Focused = (int)i;
    if (index[i] == markPos)
      w->Mark = (int)i;
    res.push_back(std::move(w->Items[(size_t)index[i]]));
  }
  w->Items.swap(res);
  w->Changed();
  return TRUE;
}

HIMAGELIST ListView_SetImageList(HWND h, HIMAGELIST list, int type)
{
  LIST_OR_RETURN(ListView_SetImageList(h, list, type), NULL)
  HIMAGELIST &p = type == LVSIL_NORMAL ? w->LargeImages : w->SmallImages;
  HIMAGELIST prev = p;
  p = list;
  w->Changed();
  return prev;
}

DWORD ListView_GetExtendedListViewStyle(HWND h) { LIST_OR_RETURN(ListView_GetExtendedListViewStyle(h), 0) return w->ExStyle; }

void ListView_SetExtendedListViewStyleEx(HWND h, DWORD mask, DWORD style)
{
  LIST_OR_RETURN(ListView_SetExtendedListViewStyleEx(h, mask, style), )
  if (mask == 0)
    mask = ~(DWORD)0;
  const DWORD prev = w->ExStyle;
  w->ExStyle = (prev & ~mask) | (style & mask);
  if ((w->ExStyle & ~prev) & LVS_EX_CHECKBOXES)
    for (CItem &item: w->Items)
      if ((item.State & LVIS_STATEIMAGEMASK) == 0)
        item.State |= INDEXTOSTATEIMAGEMASK(1);
  w->SetHot(-1);
  w->Changed();
}

BOOL ListView_EnsureVisible(HWND h, int i, BOOL partialOK)
{
  LIST_OR_RETURN(ListView_EnsureVisible(h, i, partialOK), FALSE)
  w->EnsureVisible(i, partialOK != FALSE);
  return TRUE;
}

BOOL ListView_GetItemRect(HWND h, int i, RECT *r, int code)
{
  LIST_OR_RETURN(ListView_GetItemRect(h, i, r, code), FALSE)
  if (!w->IsGood(i))
    return FALSE;
  QRect q = code == LVIR_ICON ? w->IconRect(i) : code == LVIR_LABEL ? w->LabelRect(i) : w->CellRect(i);
  // client area of the window includes the header
  q.translate(w->viewport()->pos());
  r->left = q.x();
  r->top = q.y();
  r->right = q.x() + q.width();
  r->bottom = q.y() + q.height();
  return TRUE;
}

HWND ListView_GetEditControl(HWND h) { LIST_OR_RETURN(ListView_GetEditControl(h), NULL) return w->EditHandle; }

HWND ListView_EditLabel(HWND h, int i)
{
  LIST_OR_RETURN(ListView_EditLabel(h, i), NULL)
  if (i < 0)
    w->EndEdit(true);
  else if (w->Style & LVS_EDITLABELS)
  {
    w->setFocus(Qt::OtherFocusReason);
    w->StartEdit(i);
  }
  return w->EditHandle;
}

BOOL ListView_RedrawItems(HWND h, int first, int last)
{
  LIST_OR_RETURN(ListView_RedrawItems(h, first, last), FALSE)
  if (w->Redraw)
    w->viewport()->update();
  return TRUE;
}

int ListView_HitTest(HWND h, LPLVHITTESTINFO info)
{
  LIST_OR_RETURN(ListView_HitTest(h, info), -1)
  const QPoint p = QPoint(info->pt.x, info->pt.y) - w->viewport()->pos();
  info->iItem = w->viewport()->rect().contains(p) ? w->ItemAt(p, true) : -1;
  info->iSubItem = 0;
  info->flags = 0;
  return info->iItem;
}

COLORREF ListView_GetBkColor(HWND) { return RGB(255, 255, 255); }
