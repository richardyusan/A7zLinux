// QwMenu.cpp : menus

#include <QtCore/QEventLoop>
#include <QtGui/QAction>
#include <QtGui/QActionGroup>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QScreen>
#include <QtGui/QGuiApplication>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QStyleOption>

#include <vector>

#include "QwImpl.h"
#include "QwTheme.h"
#include "Resources.h"

#define MFS_DEFAULT_ 0x1000

struct CMenuEntry
{
  UINT Type = MFT_STRING;
  UINT State = 0;
  UINT Id = 0;
  HMENU Sub = NULL;
  QString Text;
  HBITMAP Bitmap = NULL;
  ULONG_PTR Data = 0;
};

struct HMENU__
{
  std::vector<CMenuEntry> Items;
};

HMENU CreateMenu() { return new HMENU__; }
HMENU CreatePopupMenu() { return new HMENU__; }

BOOL DestroyMenu(HMENU m)
{
  if (!m)
    return FALSE;
  for (const CMenuEntry &e: m->Items)
    if (e.Sub)
      DestroyMenu(e.Sub);
  delete m;
  return TRUE;
}

static const CQwMenuRow *LoadLevel(const CQwMenuRow *row, int level, HMENU m)
{
  while (row->Level == level)
  {
    CMenuEntry e;
    e.Text = Qw_Str(row->Text);
    e.Id = (UINT)row->Id;
    e.Type = row->Flags;
    const bool popup = row->Popup;
    row++;
    if (popup)
    {
      e.Sub = CreatePopupMenu();
      row = LoadLevel(row, level + 1, e.Sub);
    }
    m->Items.push_back(e);
  }
  return row;
}

HMENU LoadMenuW(HINSTANCE, LPCWSTR)
{
  HMENU m = CreateMenu();
  LoadLevel(g_QwMainMenu, 0, m);
  return m;
}

static CMenuEntry *Find(HMENU m, UINT item, bool byPos)
{
  if (!m)
    return NULL;
  if (byPos)
    return item < m->Items.size() ? &m->Items[item] : NULL;
  for (CMenuEntry &e: m->Items)
  {
    if (e.Id == item && !(e.Type & MFT_SEPARATOR) && !e.Sub)
      return &e;
    if (e.Sub)
      if (CMenuEntry *res = Find(e.Sub, item, false))
        return res;
  }
  return NULL;
}

// it finds the menu that contains the item with specified command
static HMENU FindParent(HMENU m, UINT &item, UINT flags)
{
  if (!m)
    return NULL;
  if (flags & MF_BYPOSITION)
    return item < m->Items.size() ? m : NULL;
  for (size_t i = 0; i < m->Items.size(); i++)
  {
    CMenuEntry &e = m->Items[i];
    if (e.Id == item && !(e.Type & MFT_SEPARATOR) && !e.Sub)
    {
      item = (UINT)i;
      return m;
    }
    if (e.Sub)
      if (HMENU res = FindParent(e.Sub, item, flags))
        return res;
  }
  return NULL;
}

HMENU GetSubMenu(HMENU m, int pos)
{
  const CMenuEntry *e = Find(m, (UINT)pos, true);
  return e ? e->Sub : NULL;
}

int GetMenuItemCount(HMENU m) { return m ? (int)m->Items.size() : -1; }

UINT GetMenuItemID(HMENU m, int pos)
{
  const CMenuEntry *e = Find(m, (UINT)pos, true);
  return !e || e->Sub ? (UINT)-1 : e->Id;
}

BOOL GetMenuItemInfoW(HMENU m, UINT item, BOOL byPos, MENUITEMINFOW *mi)
{
  const CMenuEntry *e = Find(m, item, byPos != FALSE);
  if (!e)
    return FALSE;
  if (mi->fMask & MIIM_STATE) mi->fState = e->State;
  if (mi->fMask & MIIM_ID) mi->wID = e->Id;
  if (mi->fMask & MIIM_SUBMENU) mi->hSubMenu = e->Sub;
  if (mi->fMask & MIIM_DATA) mi->dwItemData = e->Data;
  if (mi->fMask & MIIM_BITMAP) mi->hbmpItem = e->Bitmap;
  if (mi->fMask & (MIIM_TYPE | MIIM_FTYPE)) mi->fType = e->Type;
  if (mi->fMask & (MIIM_TYPE | MIIM_STRING))
  {
    const int len = (int)e->Text.toStdWString().size();
    if (mi->dwTypeData && mi->cch != 0)
      mi->cch = (UINT)Qw_CopyStr(e->Text, mi->dwTypeData, (int)mi->cch);
    else
      mi->cch = (UINT)len;
  }
  return TRUE;
}

static void SetEntry(CMenuEntry &e, const MENUITEMINFOW *mi)
{
  if (mi->fMask & MIIM_STATE) e.State = mi->fState;
  if (mi->fMask & MIIM_ID) e.Id = mi->wID;
  if (mi->fMask & MIIM_SUBMENU) e.Sub = mi->hSubMenu;
  if (mi->fMask & MIIM_DATA) e.Data = mi->dwItemData;
  if (mi->fMask & MIIM_BITMAP) e.Bitmap = mi->hbmpItem;
  if (mi->fMask & MIIM_CHECKMARKS) e.Bitmap = mi->hbmpUnchecked;
  if (mi->fMask & (MIIM_TYPE | MIIM_FTYPE)) e.Type = mi->fType;
  if ((mi->fMask & (MIIM_TYPE | MIIM_STRING)) && mi->dwTypeData && !(e.Type & MFT_SEPARATOR))
    e.Text = Qw_Str(mi->dwTypeData);
}

BOOL SetMenuItemInfoW(HMENU m, UINT item, BOOL byPos, const MENUITEMINFOW *mi)
{
  CMenuEntry *e = Find(m, item, byPos != FALSE);
  if (!e)
    return FALSE;
  SetEntry(*e, mi);
  return TRUE;
}

static BOOL Insert(HMENU m, UINT item, bool byPos, const CMenuEntry &e)
{
  if (!m)
    return FALSE;
  size_t pos = m->Items.size();
  if (byPos)
    pos = item < pos ? item : pos;
  else
    for (size_t i = 0; i < m->Items.size(); i++)
      if (m->Items[i].Id == item)
      {
        pos = i;
        break;
      }
  m->Items.insert(m->Items.begin() + (ptrdiff_t)pos, e);
  return TRUE;
}

BOOL InsertMenuItemW(HMENU m, UINT item, BOOL byPos, const MENUITEMINFOW *mi)
{
  CMenuEntry e;
  SetEntry(e, mi);
  return Insert(m, item, byPos != FALSE, e);
}

static CMenuEntry EntryFromFlags(UINT flags, UINT_PTR id, LPCWSTR s)
{
  CMenuEntry e;
  if (flags & MF_SEPARATOR)
    e.Type = MFT_SEPARATOR;
  else
    e.Text = Qw_Str(s);
  if (flags & MF_POPUP)
    e.Sub = (HMENU)id;
  else
    e.Id = (UINT)id;
  if (flags & (MF_GRAYED | 2)) e.State |= MFS_DISABLED;
  if (flags & MF_CHECKED) e.State |= MFS_CHECKED;
  return e;
}

BOOL AppendMenuW(HMENU m, UINT flags, UINT_PTR id, LPCWSTR s)
{
  return Insert(m, (UINT)-1, true, EntryFromFlags(flags, id, s));
}

BOOL InsertMenuW(HMENU m, UINT pos, UINT flags, UINT_PTR id, LPCWSTR s)
{
  return Insert(m, pos, (flags & MF_BYPOSITION) != 0, EntryFromFlags(flags, id, s));
}

UINT GetMenuState(HMENU m, UINT item, UINT flags)
{
  const CMenuEntry *e = Find(m, item, (flags & MF_BYPOSITION) != 0);
  if (!e)
    return (UINT)-1;
  return ((e->State & MFS_DISABLED) ? MF_GRAYED : 0) | ((e->State & MFS_CHECKED) ? MF_CHECKED : 0)
      | ((e->Type & MFT_SEPARATOR) ? MF_SEPARATOR : 0) | (e->Sub ? MF_POPUP : 0);
}

static BOOL Remove(HMENU m, UINT item, UINT flags, bool destroy)
{
  HMENU parent = FindParent(m, item, flags);
  if (!parent)
    return FALSE;
  HMENU sub = parent->Items[item].Sub;
  parent->Items.erase(parent->Items.begin() + (ptrdiff_t)item);
  if (sub && destroy)
    DestroyMenu(sub);
  return TRUE;
}

BOOL RemoveMenu(HMENU m, UINT item, UINT flags) { return Remove(m, item, flags, false); }
BOOL DeleteMenu(HMENU m, UINT item, UINT flags) { return Remove(m, item, flags, true); }

DWORD CheckMenuItem(HMENU m, UINT item, UINT flags)
{
  CMenuEntry *e = Find(m, item, (flags & MF_BYPOSITION) != 0);
  if (!e)
    return (DWORD)-1;
  const DWORD prev = e->State & MFS_CHECKED;
  e->State = (e->State & ~(UINT)MFS_CHECKED) | (flags & MF_CHECKED);
  e->Type &= ~(UINT)MFT_RADIOCHECK;
  return prev;
}

BOOL EnableMenuItem(HMENU m, UINT item, UINT flags)
{
  CMenuEntry *e = Find(m, item, (flags & MF_BYPOSITION) != 0);
  if (!e)
    return -1;
  const BOOL prev = (e->State & MFS_DISABLED) ? MF_GRAYED : MF_ENABLED;
  e->State = (e->State & ~(UINT)MFS_DISABLED) | ((flags & (MF_GRAYED | 2)) ? MFS_DISABLED : 0);
  return prev;
}

BOOL CheckMenuRadioItem(HMENU m, UINT first, UINT last, UINT check, UINT flags)
{
  const bool byPos = (flags & MF_BYPOSITION) != 0;
  for (UINT i = first; i <= last; i++)
    if (CMenuEntry *e = Find(m, i, byPos))
    {
      e->State &= ~(UINT)MFS_CHECKED;
      if (i == check)
      {
        e->State |= MFS_CHECKED;
        e->Type |= MFT_RADIOCHECK;
      }
    }
  return TRUE;
}

BOOL SetMenuDefaultItem(HMENU m, UINT item, UINT byPos)
{
  if (CMenuEntry *e = Find(m, item, byPos != 0))
    e->State |= MFS_DEFAULT_;
  return TRUE;
}

// ---------- Qt ----------

namespace {

/* The menu can contain the items with MFT_MENUBARBREAK type ("Edit" menu).
   Such item starts new column in Windows. QMenu doesn't support it.
   So QMenu works with one column, and we use own code for drawing and for mouse events */
class CMenu: public QMenu
{
  QList<QAction *> Breaks; // first items of the columns, except of first column

  struct CColumn { int Start, Height; }; // the coordinates in QMenu layout

  QList<CColumn> Columns() const
  {
    QList<CColumn> res;
    const int margin = Margin();
    int end = margin;
    int start = margin;
    for (QAction *a: actions())
    {
      const QRect r = actionGeometry(a);
      if (r.isEmpty())
        continue;
      if (Breaks.contains(a))
      {
        res.append({ start, end - start });
        start = r.y();
      }
      end = r.bottom() + 1;
    }
    res.append({ start, end - start });
    return res;
  }
  int Margin() const
  {
    return style()->pixelMetric(QStyle::PM_MenuVMargin, NULL, this) + style()->pixelMetric(QStyle::PM_MenuPanelWidth, NULL, this);
  }
  int ColumnWidth() const { return QMenu::sizeHint().width(); }

public:
  CMenu(QWidget *parent): QMenu(parent) {}
  void ClearBreaks() { Breaks.clear(); }
  void AddBreak(QAction *a) { Breaks.append(a); }

  QSize sizeHint() const override
  {
    const QSize s = QMenu::sizeHint();
    if (Breaks.isEmpty())
      return s;
    const QList<CColumn> cols = Columns();
    int height = 0;
    for (const CColumn &c: cols)
      height = qMax(height, c.Height);
    return QSize(s.width() * (int)cols.size(), height + Margin() * 2);
  }

protected:
  QAction *ItemAt(const QPoint &p) const
  {
    const QList<CColumn> cols = Columns();
    const int w = ColumnWidth();
    const int i = p.x() / w;
    if (i >= cols.size())
      return NULL;
    const int y = p.y() - Margin();
    if (y < 0 || y >= cols[i].Height)
      return NULL;
    for (QAction *a: actions())
    {
      const QRect r = actionGeometry(a);
      if (!a->isSeparator() && !r.isEmpty() && cols[i].Start + y >= r.top() && cols[i].Start + y <= r.bottom())
        return a;
    }
    return NULL;
  }
  /* QMenu ignores the positions that are out of the window, and the height of its layout
     is larger than the height of the window. So the items are selected here.
     It returns false, if the event must be processed by QMenu */
  bool ProcessMouse(QMouseEvent *e, QAction *&item)
  {
    const QPoint p = e->position().toPoint();
    if (Breaks.isEmpty() || !rect().contains(p))
      return false;
    item = ItemAt(p);
    if (item != activeAction())
    {
      setActiveAction(item);
      update();
    }
    e->accept();
    return true;
  }
  void mouseMoveEvent(QMouseEvent *e) override
  {
    QAction *item;
    if (!ProcessMouse(e, item))
      QMenu::mouseMoveEvent(e);
  }
  void mousePressEvent(QMouseEvent *e) override
  {
    QAction *item;
    if (!ProcessMouse(e, item))
      QMenu::mousePressEvent(e);
  }
  void mouseReleaseEvent(QMouseEvent *e) override
  {
    QAction *item;
    if (!ProcessMouse(e, item))
    {
      QMenu::mouseReleaseEvent(e);
      return;
    }
    if (item && item->isEnabled())
    {
      // QMenu closes the menus and sends the signals for that key
      QKeyEvent key(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
      QMenu::keyPressEvent(&key);
    }
  }
  void leaveEvent(QEvent *e) override
  {
    QMenu::leaveEvent(e);
    if (!Breaks.isEmpty())
      update();
  }
  void keyPressEvent(QKeyEvent *e) override
  {
    if (Breaks.isEmpty())
    {
      QMenu::keyPressEvent(e);
      return;
    }
    QAction *cur = activeAction();
    if (cur && (e->key() == Qt::Key_Left || e->key() == Qt::Key_Right))
    {
      // the item in another column near the current item
      const QList<CColumn> cols = Columns();
      const QRect r = actionGeometry(cur);
      int i = (int)cols.size() - 1;
      while (i > 0 && r.y() < cols[i].Start)
        i--;
      const int y = r.center().y() - cols[i].Start;
      i += (e->key() == Qt::Key_Right) ? 1 : -1;
      if (i >= 0 && i < cols.size())
      {
        QAction *best = NULL;
        int bestDist = 0;
        for (QAction *a: actions())
        {
          const int top = actionGeometry(a).center().y() - cols[i].Start;
          if (a->isSeparator() || !a->isEnabled() || top < 0 || top >= cols[i].Height)
            continue;
          if (!best || qAbs(top - y) < bestDist)
          {
            best = a;
            bestDist = qAbs(top - y);
          }
        }
        if (best)
        {
          setActiveAction(best);
          update();
          return;
        }
      }
    }
    QMenu::keyPressEvent(e);
    update();
  }
  void paintEvent(QPaintEvent *e) override
  {
    if (Breaks.isEmpty())
    {
      QMenu::paintEvent(e);
      return;
    }
    QPainter p(this);
    QStyleOptionMenuItem panel;
    panel.initFrom(this);
    panel.menuItemType = QStyleOptionMenuItem::EmptyArea;
    style()->drawPrimitive(QStyle::PE_PanelMenu, &panel, &p, this);
    const int w = ColumnWidth();
    int col = 0, shift = 0;
    const QList<CColumn> cols = Columns();
    for (QAction *a: actions())
    {
      const bool isBreak = Breaks.contains(a);
      if (isBreak)
      {
        col++;
        shift = Margin() - cols[col].Start;
        const int x = col * w;
        p.fillRect(QRect(x, Margin(), 1, height() - Margin() * 2), g_QwTheme.Native ? g_QwTheme.Line : QColor(0x91, 0x91, 0x91));
      }
      if (isBreak && a->isSeparator())
        continue;
      QStyleOptionMenuItem o;
      initStyleOption(&o, a);
      o.rect = actionGeometry(a).translated(col * w, shift);
      style()->drawControl(QStyle::CE_MenuItem, &o, &p, this);
    }
  }
};

}

static void Fill(QMenu *q, HMENU m, HWND owner);

static CMenu *CreateSub(QWidget *parent, HMENU m, HWND owner, int pos)
{
  CMenu *q = new CMenu(parent);
  if (g_QwTheme.Native && qgetenv("XDG_CURRENT_DESKTOP").contains("GNOME"))
  {
    // there is always compositor in GNOME. So we can use rounded corners
    q->setAttribute(Qt::WA_TranslucentBackground);
    q->setWindowFlag(Qt::NoDropShadowWindowHint);
  }
  q->setFont(Qw_FontUi());
  Fill(q, m, owner);
  QObject::connect(q, &QMenu::aboutToShow, q, [=]()
  {
    if (owner)
    {
      Qw_Send(owner, WM_INITMENUPOPUP, (WPARAM)m, MAKELPARAM(pos, 0));
      Fill(q, m, owner);
    }
  });
  return q;
}

static void Fill(QMenu *q, HMENU m, HWND owner)
{
  const QList<QMenu *> oldMenus = q->findChildren<QMenu *>(QString(), Qt::FindDirectChildrenOnly);
  q->clear();
  for (QMenu *old: oldMenus)
    old->deleteLater();
  CMenu *menu = static_cast<CMenu *>(q);
  menu->ClearBreaks();
  int pos = 0;
  QActionGroup *group = NULL;
  for (const CMenuEntry &e: m->Items)
  {
    const int index = pos++;
    // the item with empty text and without id is separator in Windows
    if ((e.Type & MFT_SEPARATOR) || (!e.Sub && e.Id == 0 && e.Text.isEmpty()))
    {
      QAction *a = q->addSeparator();
      if (e.Type & (MFT_MENUBARBREAK | MFT_MENUBREAK))
        menu->AddBreak(a);
      continue;
    }
    QAction *a;
    if (e.Sub)
    {
      QMenu *sub = CreateSub(q, e.Sub, owner, index);
      a = q->addMenu(sub);
      a->setText(e.Text);
    }
    else
    {
      a = q->addAction(e.Text);
      a->setData((uint)e.Id);
    }
    if (e.Type & (MFT_MENUBARBREAK | MFT_MENUBREAK))
      menu->AddBreak(a);
    a->setMenuRole(QAction::NoRole);
    a->setEnabled(!(e.State & MFS_DISABLED));
    if (e.State & MFS_CHECKED)
    {
      a->setCheckable(true);
      if (e.Type & MFT_RADIOCHECK)
      {
        group = new QActionGroup(q);
        a->setActionGroup(group);
      }
      a->setChecked(true);
    }
    if (e.State & MFS_DEFAULT_)
    {
      QFont f = Qw_FontUi();
      f.setBold(true);
      a->setFont(f);
    }
    if (e.Bitmap)
    {
      a->setIcon(QIcon(QPixmap::fromImage(e.Bitmap->Image)));
      a->setIconVisibleInMenu(true);
    }
  }
}

static bool GetTriggeredId(QAction *a, UINT &id)
{
  if (!a || a->menu())
    return false;
  bool ok;
  id = a->data().toUInt(&ok);
  return ok;
}

void Qw_FillMenuBar(QMenuBar *bar, HMENU m, HWND owner)
{
  const QList<QMenu *> oldMenus = bar->findChildren<QMenu *>(QString(), Qt::FindDirectChildrenOnly);
  bar->clear();
  for (QMenu *old: oldMenus)
    old->deleteLater();
  if (!m)
    return;
  bar->setFont(Qw_FontUi());
  int pos = 0;
  for (const CMenuEntry &e: m->Items)
  {
    if (e.Sub)
    {
      QMenu *q = CreateSub(bar, e.Sub, owner, pos);
      q->setTitle(e.Text);
      bar->addMenu(q);
    }
    pos++;
  }
}

HMENU GetMenu(HWND h) { return h ? h->Menu : NULL; }

BOOL SetMenu(HWND h, HMENU m)
{
  if (!h)
    return FALSE;
  h->Menu = m;
  return DrawMenuBar(h);
}

BOOL DrawMenuBar(HWND h)
{
  QMenuBar *bar = Qw_GetMenuBar(h);
  if (!bar)
    return FALSE;
  if (!bar->property("isConnected").toBool())
  {
    bar->setProperty("isConnected", true);
    QObject::connect(bar, &QMenuBar::triggered, bar, [h](QAction *a)
    {
      UINT id;
      if (GetTriggeredId(a, id))
        PostMessageW(h, WM_COMMAND, MAKEWPARAM(id, 0), 0);
    });
  }
  Qw_FillMenuBar(bar, h->Menu, h);
  return TRUE;
}

int TrackPopupMenuEx(HMENU m, UINT flags, int x, int y, HWND h, void *)
{
  QW_GUI(TrackPopupMenuEx(m, flags, x, y, h, NULL))
  if (!m)
    return 0;
  QPointer<QMenu> q = CreateSub(Qw_IsAlive(h) ? h->W->window() : NULL, m, NULL, 0);
  QAction *a = q->exec(QPoint(x, y));
  UINT id = 0;
  const bool ok = GetTriggeredId(a, id);
  if (q)
    q->deleteLater();
  if (!ok)
    return 0;
  if (flags & TPM_RETURNCMD)
    return (int)id;
  if (!(flags & TPM_NONOTIFY))
    PostMessageW(h, WM_COMMAND, MAKEWPARAM(id, 0), 0);
  return TRUE;
}
