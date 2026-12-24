// PanelDragQt.cpp : Drag and Drop. It replaces 7zip/UI/FileManager/PanelDrag.cpp

/*
There are 2 different actions, when we drag to 7-Zip (same as in Windows version):
  1) if target panel is "7-Zip" FS and any of the 2 cases:
     - Drag from any non "7-Zip" program;
     or
     - Drag from "7-Zip" to non-panel area of "7-Zip".
     We want to create new archive for that operation with "Add to Archive" window.
  2) all another operations work as usual file COPY/MOVE
    - Drag from "7-Zip" FS to "7-Zip" FS.
        COPY/MOVE are supported.
    - Drag to open archive in 7-Zip.
        We want to update archive.
    - Drag from "7-Zip" archive to "7-Zip" FS.

Drag from archive to another program:
  The files must exist in temp folder before the target program gets the drop event.
  But we don't want to extract files, if the user cancels the operation.
  So we extract files, when the user releases the mouse button,
  and only after that the drop is sent to the target program.
*/

#include <QtCore/QCoreApplication>
#include <QtCore/QDateTime>
#include <QtCore/QMimeData>
#include <QtCore/QTimer>
#include <QtCore/QUrl>
#include <QtGui/QDrag>
#include <QtGui/QDropEvent>
#include <QtGui/QFontMetrics>
#include <QtGui/QPainter>
#include <QtWidgets/QApplication>

#include <sys/stat.h>
#include <unistd.h>

#include "QwImpl.h"
#include "QwTheme.h"

#include "../7zip/UI/FileManager/StdAfx.h"

#include "../Common/StringConvert.h"
#include "../Common/Wildcard.h"

#include "../Windows/FileDir.h"
#include "../Windows/FileName.h"
#include "../Windows/Menu.h"

#include "../7zip/UI/Common/ArchiveName.h"
#include "../7zip/UI/Common/CompressCall.h"
#include "../7zip/UI/Common/ExtractingFilePath.h"

#include "../7zip/UI/FileManager/MessagesDialog.h"
#include "../7zip/UI/FileManager/App.h"
#include "../7zip/UI/FileManager/FormatUtils.h"
#include "../7zip/UI/FileManager/LangUtils.h"
#include "../7zip/UI/FileManager/resource.h"
#include "../7zip/UI/Explorer/resource.h"

using namespace NWindows;
using namespace NFile;
using namespace NDir;

extern HWND g_HWND;

static CFSTR const kTempDirPrefix = FTEXT("7zE");

namespace NDragMenu {

enum Enum_CmdId
{
  k_None          = 0,
  k_Cancel        = 1,
  k_Copy_Base     = 2, // to fs
  k_Copy_ToArc    = 3,
  k_AddToArc      = 4
};

struct CCmdLangPair
{
  unsigned CmdId_and_Flags;
  unsigned LangId;
};

static const UInt32 k_MenuFlags_CmdMask = (1 << 7) - 1;
static const UInt32 k_MenuFlag_Copy = 1 << 14;
static const UInt32 k_MenuFlag_Move = 1 << 15;
#define IDS_CANCEL 402

static const CCmdLangPair g_Pairs[] =
{
  { k_Copy_Base  | k_MenuFlag_Copy,  IDS_COPY },
  { k_Copy_Base  | k_MenuFlag_Move,  IDS_MOVE },
  { k_Copy_ToArc | k_MenuFlag_Copy,  IDS_COPY_TO },
  { k_AddToArc   | k_MenuFlag_Copy,  IDS_CONTEXT_COMPRESS },
  { k_Cancel, IDS_CANCEL }
};

}

// flags for CPanel::CompressDropFiles()
static const UInt32 k_SourceFlags_TempFiles = 1 << 0;

// information about the drop to the window of this process
struct CDropRequest
{
  bool Defined;
  bool IsRightButton;
  bool IsAppTarget;
  bool IsFsTarget;
  Qt::DropAction Action;
  CPanel *Panel;
  UString TargetPath;  // it's not empty, if target is FS folder
  UStringVector Paths;
  POINT Point;

  CDropRequest(): Defined(false) {}
};


class CDropTarget Z7_final: public QObject, public IDropTarget, public CMyUnknownImp
{
  STDMETHOD(QueryInterface)(REFIID, void **p) throw() Z7_override { *p = NULL; return E_NOINTERFACE; }
  Z7_COM_ADDREF_RELEASE

  bool m_IsRightButton;
  bool m_DropIsAllowed;      // = true, if there are paths of files
  bool m_PanelDropIsAllowed; // = false, if current target_panel is source_panel.
  UStringVector m_SourcePaths;
  CPanel *m_Panel;
  bool m_IsAppTarget;        // true, if we want to drop to app window (not to panel)

  void ClearState();
  void RemoveSelection();
  void PositionCursor(const POINT &pt);
  bool IsFsFolderPath() const;
  bool IsItSameDrive() const;
  UString GetTargetPath() const;
  Qt::DropAction GetAction(const QDropEvent *e, bool fromThisProcess) const;
  void DragOver(QDropEvent *e, QWidget *w);
  void Drop(QDropEvent *e, QWidget *w);

protected:
  bool eventFilter(QObject *o, QEvent *e) override;

public:
  CDropTarget();

  bool IsActive; // the cursor is over our window

  // the source must extract files to temp folder before the drop
  bool NeedFilesFromSource() const { return !(IsActive && IsFsFolderPath()); }

  CApp *App;
  int SrcPanelIndex;     // index of D&D source_panel
  int TargetPanelIndex;  // what panel to use as target_panel of Application
};

static CDropTarget *g_DropTarget;


// ---------- source ----------

struct CTempDirItem
{
  FString Path;
  Int64 Time;
};

/* Target program can read files after the drop event. And we don't know when it finishes.
   So we don't delete temp folder just after drop. */
static CObjectVector<CTempDirItem> g_TempDirs;
static const unsigned kTempDirAge_Drag = 30 * 60;
static const unsigned kTempDirAge_Exit =  5 * 60;

static void DeleteOldTempDirs(unsigned age)
{
  const Int64 curTime = QDateTime::currentSecsSinceEpoch();
  for (unsigned i = g_TempDirs.Size(); i != 0;)
  {
    i--;
    // the folder is empty, if the target program has moved the files already
    if (::rmdir(g_TempDirs[i].Path) != 0 && errno != ENOENT)
    {
      if (curTime - g_TempDirs[i].Time < (Int64)age)
        continue;
      RemoveDirWithSubItems(g_TempDirs[i].Path);
    }
    g_TempDirs.Delete(i);
  }
}

static struct CTempDirsCleaner
{
  ~CTempDirsCleaner() { DeleteOldTempDirs(kTempDirAge_Exit); }
} g_TempDirsCleaner;


class CDragSource: public QObject
{
  void ExtractToTemp();
protected:
  bool eventFilter(QObject *o, QEvent *e) override;
public:
  CPanel *Panel;
  CRecordVector<UInt32> Indices;
  UString TempPrefix;       // it's empty, if source is FS folder
  bool IsTargetAccepted;
  bool IsExtracting;
  bool WasExtracted;
  HRESULT Res;
  UStringVector Messages;
  CDropRequest Request;     // drop to window of this process

  CDragSource():
      Panel(NULL),
      IsTargetAccepted(false), IsExtracting(false), WasExtracted(false),
      Res(S_OK)
      {}
  ~CDragSource() { Stop(); }
  void Start() { QCoreApplication::instance()->installEventFilter(this); }
  void Stop() { QCoreApplication::instance()->removeEventFilter(this); }
};

static CDragSource *g_DragSource;

void CDragSource::ExtractToTemp()
{
  IsExtracting = true;
  WasExtracted = true;
  Res = E_FAIL;
  try
  {
    CCopyToOptions options;
    options.folder = TempPrefix;
    Res = Panel->CopyTo(options, Indices, &Messages);
  }
  catch(...) { Res = E_FAIL; }
  IsExtracting = false;
}

bool CDragSource::eventFilter(QObject *o, QEvent *e)
{
  if (IsExtracting)
  {
    /* The drag operation is not finished still. So Qt gets all mouse and keyboard events.
       But the progress window and password window need these events */
    switch ((int)e->type())
    {
      case QEvent::MouseButtonPress:
      case QEvent::MouseButtonRelease:
      case QEvent::MouseButtonDblClick:
      case QEvent::MouseMove:
      case QEvent::Wheel:
      case QEvent::KeyPress:
      case QEvent::KeyRelease:
      case QEvent::ShortcutOverride:
        o->event(e);
        return true;
    }
    return false;
  }
  if (e->type() != QEvent::MouseButtonRelease || TempPrefix.IsEmpty() || WasExtracted)
    return false;
  if (!IsTargetAccepted || !g_DropTarget || !g_DropTarget->NeedFilesFromSource())
    return false;
  ExtractToTemp();
  if (Res != S_OK || !Messages.IsEmpty())
  {
    QDrag::cancel();
    return true;
  }
  return false;
}


static QPixmap GetDragPixmap(const UString &name, bool isDir, unsigned numItems)
{
  SHFILEINFOW info;
  const HIMAGELIST list = (HIMAGELIST)SHGetFileInfoW(name,
      isDir ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_ARCHIVE,
      &info, sizeof(info), SHGFI_USEFILEATTRIBUTES | SHGFI_SYSICONINDEX | SHGFI_SMALLICON);
  QString text = Qw_Str(name);
  if (numItems > 1)
    text += QString(" (+%1)").arg(numItems - 1);
  const QFont font = Qw_FontUi();
  const QFontMetrics fm(font);
  text = fm.elidedText(text, Qt::ElideMiddle, 250);
  const int h = qMax(fm.height(), 16) + 2;
  QPixmap pix(16 + 6 + fm.horizontalAdvance(text) + 4, h);
  pix.fill(Qt::transparent);
  QPainter p(&pix);
  p.setOpacity(0.7);
  p.fillRect(pix.rect(), g_QwTheme.Native ? g_QwTheme.Accent : QColor(204, 232, 255));
  p.drawPixmap(1, (h - 16) / 2, Qw_ImageListPixmap(list, info.iIcon));
  p.setFont(font);
  p.setPen(g_QwTheme.Native ? g_QwTheme.AccentText : QColor(Qt::black));
  p.drawText(QRect(21, 0, pix.width() - 21, h), Qt::AlignVCenter | Qt::AlignLeft, text);
  return pix;
}

static void ProcessDrop(const CDropRequest &req, CDragSource *source);

void CPanel::OnDrag(LPNMLISTVIEW /* nmListView */, bool isRightButton)
{
  if (!DoesItSupportOperations() || g_DragSource)
    return;

  CDisableTimerProcessing disableTimerProcessing2(*this);

  CRecordVector<UInt32> indices;
  Get_ItemIndices_Operated(indices);
  if (indices.Size() == 0)
    return;

  const bool isFSFolder = IsFSFolder();
  // the menu is supported only for files
  if (!isFSFolder && isRightButton)
    return;

  CDragSource source;
  source.Panel = this;
  source.Indices = indices;

  UString dirPrefix;
  CTempDir tempDirectory;
  if (isFSFolder)
    dirPrefix = GetFsPath();
  else
  {
    DeleteOldTempDirs(kTempDirAge_Drag);
    if (!tempDirectory.Create(kTempDirPrefix))
    {
      MessageBox_Error(L"Can't create temp folder");
      return;
    }
    dirPrefix = fs2us(tempDirectory.GetPath());
    NName::NormalizeDirPathPrefix(dirPrefix);
    source.TempPrefix = dirPrefix;
  }

  UStringVector names;
  QByteArray uris;
  FOR_VECTOR (i, indices)
  {
    const UInt32 index = indices[i];
    UString s;
    if (isFSFolder)
      s = GetItemRelPath(index);
    else
      s = Get_Correct_FsFile_Name(GetItemName(index));
    s.Insert(0, dirPrefix);
    names.Add(s);
    const FString fs = us2fs(s);
    uris += "file://" + QByteArray(fs.Ptr(), (int)fs.Len()).toPercentEncoding("/") + "\r\n";
  }

  QMimeData *mimeData = new QMimeData;
  mimeData->setData("text/uri-list", uris);

  // (drag) will be deleted by Qt
  QDrag *drag = new QDrag(Qw_OwnerWidget(_mainWindow));
  drag->setMimeData(mimeData);
  drag->setPixmap(GetDragPixmap(GetItemName(indices[0]), IsItem_Folder(indices[0]), indices.Size()));
  drag->setHotSpot(QPoint(-14, -6));
  QObject::connect(drag, &QDrag::actionChanged, &source, [&source](Qt::DropAction action)
      { source.IsTargetAccepted = (action != Qt::IgnoreAction); });

  g_DragSource = &source;
  _panelCallback->DragBegin();
  /* our event filter must be called before the filter of Qt that is installed in exec().
     So we install our filter from the message loop */
  QTimer::singleShot(0, &source, [&source]() { source.Start(); });
  const Qt::DropAction action = drag->exec(Qt::CopyAction | Qt::MoveAction,
      isFSFolder ? Qt::CopyAction : Qt::MoveAction);
  source.Stop();
  _panelCallback->DragEnd();
  g_DragSource = NULL;

  const bool canceled = (action == Qt::IgnoreAction && !source.Request.Defined);

  CDisableNotify disableNotify(*this);

  if (source.Request.Defined && source.Res == S_OK && source.Messages.IsEmpty())
  {
    source.Request.Paths = names;
    ProcessDrop(source.Request, &source);
  }
  else if (source.WasExtracted && !canceled)
  {
    CTempDirItem &item = g_TempDirs.AddNew();
    item.Path = tempDirectory.GetPath();
    item.Time = QDateTime::currentSecsSinceEpoch();
    tempDirectory.DisableDeleting();
  }

  if (!source.Messages.IsEmpty())
  {
    CMessagesDialog messagesDialog;
    messagesDialog.Messages = &source.Messages;
    messagesDialog.Create((*this));
  }

  if (source.Res != S_OK && source.Res != E_ABORT)
  {
    // we restore Notify before MessageBox_Error_HRESULT. So we will see files selection
    disableNotify.Restore();
    MessageBox_Error_HRESULT(source.Res);
  }
  if (source.Res == S_OK && source.Messages.IsEmpty() && !canceled)
    KillSelection();
}


// ---------- target ----------

CDropTarget::CDropTarget():
      m_IsRightButton(false),
      m_DropIsAllowed(false),
      m_PanelDropIsAllowed(false),
      m_Panel(NULL),
      m_IsAppTarget(false),
      IsActive(false),
      App(NULL),
      SrcPanelIndex(-1),
      TargetPanelIndex(-1)
{
}

void CDropTarget::ClearState()
{
  m_SourcePaths.Clear();
  m_IsRightButton = false;
  m_DropIsAllowed = false;
  m_PanelDropIsAllowed = false;
  m_Panel = NULL;
  m_IsAppTarget = false;
  IsActive = false;
}

// Removes DropHighlighted state in ListView item, if it was set before
void CDropTarget::RemoveSelection()
{
  if (m_Panel)
  {
    m_Panel->m_DropHighlighted_SubFolderName.Empty();
    if (m_Panel->m_DropHighlighted_SelectionIndex >= 0)
    {
      m_Panel->_listView.SetItemState(m_Panel->m_DropHighlighted_SelectionIndex, 0, LVIS_DROPHILITED);
      m_Panel->m_DropHighlighted_SelectionIndex = -1;
    }
  }
}

static bool IsPointInWindow(HWND h, const POINT &pt)
{
  RECT r;
  return h && IsWindowVisible(h) && GetWindowRect(h, &r)
      && pt.x >= r.left && pt.x < r.right
      && pt.y >= r.top  && pt.y < r.bottom;
}

/*
   PositionCursor() function sets m_Panel under cursor drop, and
   m_DropHighlighted_SubFolderName, if drop to some folder in Panel list.
*/
void CDropTarget::PositionCursor(const POINT &pt)
{
  RemoveSelection();

  m_IsAppTarget = true;
  m_Panel = NULL;
  m_PanelDropIsAllowed = false;

  if (!m_DropIsAllowed)
    return;

  for (unsigned i = 0; i < kNumPanelsMax; i++)
    if (App->IsPanelVisible(i))
    {
      CPanel *panel = &App->Panels[i];
      if (panel->IsEnabled() && IsPointInWindow(*panel, pt))
      {
        m_Panel = panel;
        m_IsAppTarget = false;
        if ((int)i == SrcPanelIndex)
          return; // we don't allow to drop to source panel
        break;
      }
    }

  m_PanelDropIsAllowed = true;

  if (!m_Panel)
  {
    if (TargetPanelIndex >= 0)
      m_Panel = &App->Panels[TargetPanelIndex];
    // we don't need to find item in panel
    return;
  }

  // we will try to find and highlight drop folder item in listView under cursor
  /* now we don't allow drop to subfolder under cursor, if dest panel is archive. */
  if (!m_Panel->IsFsOrPureDrivesFolder())
    return;
  if (!IsPointInWindow(m_Panel->_listView, pt))
    return;

  LVHITTESTINFO info;
  info.pt = pt;
  m_Panel->_listView.ScreenToClient(&info.pt);
  const int index = ListView_HitTest(m_Panel->_listView, &info);
  if (index < 0)
    return;
  const unsigned realIndex = m_Panel->GetRealItemIndex(index);
  if (realIndex == kParentIndex || !m_Panel->IsItem_Folder(realIndex))
    return;
  m_Panel->m_DropHighlighted_SubFolderName = m_Panel->GetItemName(realIndex);
  m_Panel->_listView.SetItemState(index, LVIS_DROPHILITED, LVIS_DROPHILITED);
  m_Panel->m_DropHighlighted_SelectionIndex = index;
}

bool CDropTarget::IsFsFolderPath() const
{
  if (m_IsAppTarget || !m_Panel)
    return false;
  if (m_Panel->IsFSFolder())
    return true;
  return m_Panel->IsFSDrivesFolder() &&
      m_Panel->m_DropHighlighted_SelectionIndex >= 0;
}

/* returns:
    - target folder path prefix, if target is FS folder
    - empty string, if target is not FS folder
*/
UString CDropTarget::GetTargetPath() const
{
  if (!IsFsFolderPath())
    return UString();
  UString path = m_Panel->IsFSFolder() ? m_Panel->GetFsPath() : UString();
  if (!m_Panel->m_DropHighlighted_SubFolderName.IsEmpty())
  {
    path += m_Panel->m_DropHighlighted_SubFolderName;
    if (!IS_PATH_SEPAR(path.Back()))
      path.Add_PathSepar();
  }
  return path;
}

/* returns true, if all m_SourcePaths[] items are at same file system
   as destination drop path in m_Panel */
bool CDropTarget::IsItSameDrive() const
{
  const UString path = GetTargetPath();
  if (path.IsEmpty() || m_SourcePaths.IsEmpty())
    return false;
  struct stat st, st2;
  if (stat(us2fs(path), &st) != 0)
    return false;
  FOR_VECTOR (i, m_SourcePaths)
    if (lstat(us2fs(m_SourcePaths[i]), &st2) != 0 || st2.st_dev != st.st_dev)
      return false;
  return true;
}

// we try to repeat Explorer's effects.
Qt::DropAction CDropTarget::GetAction(const QDropEvent *e, bool fromThisProcess) const
{
  if (!m_DropIsAllowed || !m_PanelDropIsAllowed)
    return Qt::IgnoreAction;
  const Qt::DropActions allowed = e->possibleActions();
  if (!fromThisProcess || !IsFsFolderPath())
  {
    // we create new archive or update archive. So the source must not delete files
    if (allowed & Qt::CopyAction)
      return Qt::CopyAction;
    return e->proposedAction();
  }
  const Qt::KeyboardModifiers m = e->modifiers();
  const bool ctrl = (m & Qt::ControlModifier) != 0;
  const bool shift = (m & Qt::ShiftModifier) != 0;
  if (!(m & Qt::AltModifier))
  {
    if (ctrl && !shift)
      return Qt::CopyAction;
    if (shift && !ctrl)
      return Qt::MoveAction;
  }
  if ((ctrl && shift) || ((m & Qt::AltModifier) && !ctrl && !shift))
    return Qt::IgnoreAction; // LINK is not supported
  return IsItSameDrive() ? Qt::MoveAction : Qt::CopyAction;
}

static void GetPathsFromMimeData(const QMimeData *data, UStringVector &paths)
{
  paths.Clear();
  if (!data->hasFormat("text/uri-list"))
    return;
  for (QByteArray s : data->data("text/uri-list").split('\n'))
  {
    s = s.trimmed();
    if (!s.startsWith("file:"))
      continue;
    s.remove(0, 5);
    if (s.startsWith("//"))
    {
      const int pos = s.indexOf('/', 2); // host name
      if (pos < 0)
        continue;
      s.remove(0, pos);
    }
    s = QByteArray::fromPercentEncoding(s);
    while (s.size() > 1 && s.endsWith('/'))
      s.chop(1);
    if (s.startsWith('/'))
      paths.Add(fs2us(FString(s.constData())));
  }
}

static POINT GetScreenPoint(const QDropEvent *e, const QWidget *w)
{
  const QPoint p = w->mapToGlobal(e->position().toPoint());
  POINT pt;
  pt.x = p.x();
  pt.y = p.y();
  return pt;
}

void CDropTarget::DragOver(QDropEvent *e, QWidget *w)
{
  if (e->buttons() & Qt::RightButton)
    m_IsRightButton = true;
  PositionCursor(GetScreenPoint(e, w));
  const Qt::DropAction action = GetAction(e, g_DragSource != NULL);
  if (action == Qt::IgnoreAction)
  {
    e->ignore();
    return;
  }
  e->setDropAction(action);
  e->accept();
}

void CDropTarget::Drop(QDropEvent *e, QWidget *w)
{
  const bool isRightButton = m_IsRightButton;
  GetPathsFromMimeData(e->mimeData(), m_SourcePaths);
  m_DropIsAllowed = !m_SourcePaths.IsEmpty();
  DragOver(e, w);

  CDropRequest req;
  req.IsRightButton = isRightButton;
  req.IsAppTarget = m_IsAppTarget;
  req.IsFsTarget = IsFsFolderPath();
  req.Action = e->isAccepted() ? e->dropAction() : Qt::IgnoreAction;
  req.Panel = m_Panel;
  req.TargetPath = GetTargetPath();
  req.Paths = m_SourcePaths;
  req.Point = GetScreenPoint(e, w);
  req.Defined = e->isAccepted() && m_Panel;

  RemoveSelection();
  ClearState();

  if (!req.Defined)
    return;
  /* we can show windows for that operation.
     So we finish drag and drop operation at first, and we don't block the source program */
  if (g_DragSource)
    g_DragSource->Request = req;
  else
    QTimer::singleShot(0, this, [req]()
    {
      SetForegroundWindow(g_HWND);
      ProcessDrop(req, NULL);
    });
}

bool CDropTarget::eventFilter(QObject *o, QEvent *e)
{
  QWidget *w = qobject_cast<QWidget *>(o);
  if (!w)
    return false;
  switch ((int)e->type())
  {
    case QEvent::DragEnter:
    {
      QDragEnterEvent *de = static_cast<QDragEnterEvent *>(e);
      ClearState();
      if (!w->isEnabled() || (QApplication::activeModalWidget() && !g_DragSource))
      {
        e->ignore();
        return true;
      }
      IsActive = true;
      GetPathsFromMimeData(de->mimeData(), m_SourcePaths);
      m_DropIsAllowed = !m_SourcePaths.IsEmpty();
      DragOver(de, w);
      if (m_DropIsAllowed)
        e->accept(); // we want to get next events, even if there is no drop in that position
      return true;
    }
    case QEvent::DragMove:
      DragOver(static_cast<QDragMoveEvent *>(e), w);
      return true;
    case QEvent::DragLeave:
      RemoveSelection();
      ClearState();
      return true;
    case QEvent::Drop:
      Drop(static_cast<QDropEvent *>(e), w);
      return true;
  }
  return false;
}

HRESULT RegisterDragDrop(HWND h, IDropTarget *target)
{
  if (!Qw_IsAlive(h))
    return E_FAIL;
  g_DropTarget = static_cast<CDropTarget *>(target);
  h->W->setAcceptDrops(true);
  h->W->installEventFilter(g_DropTarget);
  return S_OK;
}

HRESULT RevokeDragDrop(HWND h)
{
  if (g_DropTarget && h && h->W)
  {
    h->W->setAcceptDrops(false);
    h->W->removeEventFilter(g_DropTarget);
  }
  g_DropTarget = NULL;
  return S_OK;
}


static unsigned Drag_OnContextMenu(int xPos, int yPos, UInt32 cmdFlags);

static void ProcessDrop(const CDropRequest &req, CDragSource *source)
{
  CPanel *panel = req.Panel;
  CPanel::CDisableTimerProcessing2 disableTimerProcessing(panel);

  UInt32 cmd = NDragMenu::k_None;
  bool moveMode = false;

  if (req.IsRightButton)
  {
    UInt32 flagsMask;
    if (!req.IsAppTarget && panel->IsArcFolder())
      flagsMask = (UInt32)1 << NDragMenu::k_Copy_ToArc;
    else
    {
      flagsMask = (UInt32)1 << NDragMenu::k_AddToArc;
      if (req.IsFsTarget)
        flagsMask |= (UInt32)1 << NDragMenu::k_Copy_Base;
    }
    const UInt32 cmd32 = Drag_OnContextMenu(req.Point.x, req.Point.y, flagsMask);
    cmd = cmd32 & NDragMenu::k_MenuFlags_CmdMask;
    moveMode = (cmd32 & NDragMenu::k_MenuFlag_Move) != 0;
  }
  else if (req.IsAppTarget)
    cmd = NDragMenu::k_AddToArc;
  else if (req.IsFsTarget)
  {
    if (source)
    {
      cmd = NDragMenu::k_Copy_Base;
      moveMode = (req.Action == Qt::MoveAction);
    }
    else
      cmd = NDragMenu::k_AddToArc;
  }
  else if (panel->IsArcFolder() || panel->DoesItSupportOperations())
    cmd = NDragMenu::k_Copy_ToArc;
  else
    cmd = NDragMenu::k_AddToArc;

  if (cmd == NDragMenu::k_Copy_ToArc)
  {
    const UString title = LangString(IDS_CONFIRM_FILE_COPY);
    UString s = LangString(IDS_COPY_TO);
    s.Add_LF();
    s += panel->_currentFolderPrefix;
    s.Add_LF();
    AddLangString(s, IDS_WANT_TO_COPY_FILES);
    s += " ?";
    if (::MessageBoxW(*panel, s, title, MB_YESNOCANCEL | MB_ICONQUESTION) != IDYES)
      return;
  }
  if (cmd == NDragMenu::k_Cancel || cmd == NDragMenu::k_None)
    return;

  if (cmd == NDragMenu::k_Copy_Base && source)
  {
    CCopyToOptions options;
    options.folder = req.TargetPath;
    options.moveMode = moveMode && source->TempPrefix.IsEmpty();
    source->Res = source->Panel->CopyTo(options, source->Indices, &source->Messages);
    return;
  }

  UString path;
  if (cmd != NDragMenu::k_Copy_ToArc)
  {
    path = req.TargetPath;
    if (req.IsAppTarget && panel->IsFSFolder())
      path = panel->GetFsPath();
  }
  UInt32 targetFlags = 0;
  panel->CompressDropFiles(req.Paths, path,
      (cmd == NDragMenu::k_AddToArc),  // createNewArchive,
      moveMode,
      (source && !source->TempPrefix.IsEmpty()) ? k_SourceFlags_TempFiles : 0,
      targetFlags);
}


static bool IsPathPrefixedByTemp(const UString &path)
{
  FString tempPathF;
  if (!MyGetTempPath(tempPathF))
    return false;
  const UString tempPath = fs2us(tempPathF);
  return !tempPath.IsEmpty() && path.IsPrefixedBy(tempPath);
}

static bool AreThereNamesFromTemp(const UStringVector &filePaths)
{
  FOR_VECTOR (i, filePaths)
    if (IsPathPrefixedByTemp(filePaths[i]))
      return true;
  return false;
}

/*
  empty folderPath means create new Archive to path of first fileName.
  createNewArchive == true : show "Add to archive ..." dialog with external program
    folderPath.IsEmpty()  : create archive in folder of filePaths[0].
  createNewArchive == false :
    folderPath.IsEmpty()  : copy to archive folder that is open in panel
    !folderPath.IsEmpty()  : CopyFsItems() to folderPath.
*/
void CPanel::CompressDropFiles(
    const UStringVector &filePaths,
    const UString &folderPath,
    bool createNewArchive,
    bool moveMode,
    UInt32 sourceFlags,
    UInt32 & /* targetFlags */)
{
  if (filePaths.Size() == 0)
    return;

  if (createNewArchive)
  {
    UString folderPath2 = folderPath;
    if (folderPath2.IsEmpty())
    {
      FString folderPath2F;
      GetOnlyDirPrefix(us2fs(filePaths.Front()), folderPath2F);
      folderPath2 = fs2us(folderPath2F);
      if (IsPathPrefixedByTemp(folderPath2))
      {
        /* we don't want archive to be created in temp directory.
           so we change the path to home folder (non-temp) */
        folderPath2 = GetUnicodeString(AString(getenv("HOME")));
        folderPath2.Add_PathSepar();
      }
    }

    UString arcName_base;
    const UString arcName = CreateArchiveName(filePaths,
        false, // isHash
        NULL,  // CFileInfo *fi
        arcName_base);

    const bool needWait = (sourceFlags & k_SourceFlags_TempFiles) || AreThereNamesFromTemp(filePaths);

    CompressFiles(folderPath2, arcName,
        UString(), // arcType
        true,      // addExtension
        filePaths,
        false,     // email
        true,      // showDialog
        needWait);
  }
  else if (!folderPath.IsEmpty())
  {
    CCopyToOptions options;
    options.moveMode = moveMode;
    options.folder = folderPath;
    options.showErrorMessages = true; // showErrorMessages is not used for this operation
    options.NeedRegistryZone = false;
    options.ZoneIdMode = NExtract::NZoneIdMode::kNone;
    CopyFsItems(options, filePaths, NULL);
  }
  else
    CopyFromNoAsk(moveMode, filePaths);
}


static unsigned Drag_OnContextMenu(int xPos, int yPos, UInt32 cmdFlags)
{
  CMenu menu;
  CMenuDestroyer menuDestroyer(menu);
  ::SetFocus(g_HWND);
  menu.CreatePopup();
  for (unsigned i = 0; i < Z7_ARRAY_SIZE(NDragMenu::g_Pairs); i++)
  {
    const NDragMenu::CCmdLangPair &pair = NDragMenu::g_Pairs[i];
    const UInt32 cmdAndFlags = pair.CmdId_and_Flags;
    const UInt32 cmdId = cmdAndFlags & NDragMenu::k_MenuFlags_CmdMask;
    if (cmdId != NDragMenu::k_Cancel)
    if ((cmdFlags & ((UInt32)1 << cmdId)) == 0)
      continue;
    UString name = LangString(pair.LangId);
    if (name.IsEmpty())
    {
      if (cmdId == NDragMenu::k_Cancel)
        name = "Cancel";
      else
        name.Add_UInt32(pair.LangId);
    }
    if (cmdId == NDragMenu::k_Copy_ToArc)
    {
      name.Add_Space();
      AddLangString(name, IDS_CONTEXT_ARCHIVE);
    }
    if (cmdId == NDragMenu::k_Cancel)
      menu.AppendItem(MF_SEPARATOR, 0, (LPCTSTR)NULL);
    menu.AppendItem(MF_STRING, cmdAndFlags, name);
  }
  int menuResult = menu.Track(
      TPM_LEFTALIGN | TPM_RETURNCMD | TPM_NONOTIFY,
      xPos, yPos,
      g_HWND);
  if (menuResult <= 0)
    menuResult = NDragMenu::k_Cancel;
  return (unsigned)menuResult;
}


void CApp::CreateDragTarget()
{
  _dropTargetSpec = new CDropTarget();
  _dropTarget = _dropTargetSpec;
  _dropTargetSpec->App = (this);
}

void CApp::SetFocusedPanel(unsigned index)
{
  LastFocusedPanel = index;
  _dropTargetSpec->TargetPanelIndex = (int)LastFocusedPanel;
}

void CApp::DragBegin(unsigned panelIndex)
{
  _dropTargetSpec->TargetPanelIndex = (int)(NumPanels > 1 ? 1 - panelIndex : panelIndex);
  _dropTargetSpec->SrcPanelIndex = (int)panelIndex;
}

void CApp::DragEnd()
{
  _dropTargetSpec->TargetPanelIndex = (int)LastFocusedPanel;
  _dropTargetSpec->SrcPanelIndex = -1;
}
