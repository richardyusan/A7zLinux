// QwMenu.cpp : menus

#include <QtCore/QEventLoop>
#include <QtGui/QAction>
#include <QtGui/QActionGroup>
#include <QtGui/QScreen>
#include <QtGui/QGuiApplication>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMenuBar>

#include <vector>

#include "QwImpl.h"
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

static void Fill(QMenu *q, HMENU m, HWND owner);

static QMenu *CreateSub(QWidget *parent, HMENU m, HWND owner, int pos)
{
  QMenu *q = new QMenu(parent);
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
  const QList<QMenu *> oldMenus = q->findChildren<QMenu *>(Qt::FindDirectChildrenOnly);
  q->clear();
  for (QMenu *old: oldMenus)
    old->deleteLater();
  int pos = 0;
  QActionGroup *group = NULL;
  for (const CMenuEntry &e: m->Items)
  {
    const int index = pos++;
    if (e.Type & MFT_SEPARATOR)
    {
      q->addSeparator();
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
  const QList<QMenu *> oldMenus = bar->findChildren<QMenu *>(Qt::FindDirectChildrenOnly);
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
