// QwSystem.cpp : functions of the system and the desktop: processes, clipboard, file dialogs, trash and so on

#include <QtCore/QProcess>
#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QStandardPaths>
#include <QtCore/QUrl>
#include <QtDBus/QDBusConnection>
#include <QtDBus/QDBusMessage>
#include <QtGui/QClipboard>
#include <QtGui/QGuiApplication>
#include <QtWidgets/QFileDialog>

#include <dirent.h>
#include <pwd.h>
#include <sched.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <unistd.h>

#include "QwImpl.h"
#include "QwDesktop.h"
#include "Resources.h"

#include "../Common/MyCom.h"
#include "../Common/StringConvert.h"

#include "../Windows/Clipboard.h"
#include "../Windows/CommonDialog.h"
#include "../Windows/DLL.h"
#include "../Windows/ErrorMsg.h"
#include "../Windows/ProcessUtils.h"
#include "../Windows/Shell.h"

#include "../7zip/UI/FileManager/LangUtils.h"
#include "../7zip/UI/FileManager/resource.h"
#include "../7zip/UI/FileManager/FormatUtils.h"

using namespace NWindows;

// ---------- misc ----------

void Sleep(DWORD milliseconds) { usleep(milliseconds * 1000); }

void OutputDebugStringA(LPCSTR s) { fprintf(stderr, "%s\n", s); }
void OutputDebugStringW(LPCWSTR s) { fprintf(stderr, "%s\n", Qw_Str(s).toUtf8().constData()); }

void *CoTaskMemAlloc(size_t size) { return malloc(size); }
void CoTaskMemFree(void *p) { free(p); }

BOOL GetUserNameW(LPWSTR s, LPDWORD size)
{
  const struct passwd *p = getpwuid(geteuid());
  if (!p)
    return FALSE;
  const int len = Qw_CopyStr(QString::fromLocal8Bit(p->pw_name), s, (int)*size);
  *size = (DWORD)len + 1;
  return TRUE;
}

DWORD ExpandEnvironmentStringsW(LPCWSTR src, LPWSTR dest, DWORD size)
{
  // there are no %NAME% strings in Linux
  const size_t len = wcslen(src) + 1;
  if (dest && len <= size)
    wmemcpy(dest, src, len);
  return (DWORD)len;
}

// the string from Bundles/Format7zF/resource.rc
static const UINT k_IconTypes_ResId = 100;
static const wchar_t * const k_IconTypes =
    L"7z:0 zip:1 rar:3 001:9 cab:7 iso:8 xz:23 txz:23 lzma:16 tar:13 cpio:12 bz2:2 bzip2:2 tbz2:2 tbz:2"
    L" gz:14 gzip:14 tgz:14 tpz:14 zst:26 tzst:26 z:5 taz:5 lzh:6 lha:6 rpm:10 deb:11 arj:4 vhd:20 vhdx:20"
    L" wim:15 swm:15 esd:15 fat:21 ntfs:22 dmg:17 hfs:18 xar:19 squashfs:24 apfs:25";

extern HINSTANCE g_hInstance;

int LoadStringW(HINSTANCE inst, UINT id, LPWSTR buf, int maxCount)
{
  if (maxCount <= 0)
    return 0;
  if (id == k_IconTypes_ResId && inst && inst != g_hInstance)
  {
    // it's 7z.so
    const int len = qMin((int)wcslen(k_IconTypes), maxCount - 1);
    wmemcpy(buf, k_IconTypes, (size_t)len);
    buf[len] = 0;
    return len;
  }
  for (const CQwString *p = g_QwStrings; p->Text; p++)
    if ((UINT)p->Id == id)
    {
      const int len = qMin((int)wcslen(p->Text), maxCount - 1);
      wmemcpy(buf, p->Text, (size_t)len);
      buf[len] = 0;
      return len;
    }
  buf[0] = 0;
  return 0;
}

void SHChangeNotify(LONG, UINT, LPCVOID, LPCVOID) {}

// version of comctl32.dll that has same functions as our controls
extern DWORD g_ComCtl32Version;
DWORD g_ComCtl32Version = MAKELONG(0, 6);

namespace NWindows {
namespace NDLL {

bool MyGetModuleFileName(FString &path)
{
  path = GetModuleDirPrefix();
  path += "7z.so"; // it's used for icons of archives
  return true;
}

FString GetModuleDirPrefix()
{
  FString s;
  const unsigned kSize = 1 << 12;
  const ssize_t len = readlink("/proc/self/exe", s.GetBuf(kSize), kSize);
  s.ReleaseBuf_SetEnd(len > 0 ? (unsigned)len : 0);
  const int pos = s.ReverseFind_PathSepar();
  if (pos < 0)
    return FString("./");
  s.DeleteFrom((unsigned)pos + 1);
  return s;
}

}}

/* Windows has background mode for threads.
   SCHED_IDLE is similar mode in Linux: the thread gets only CPU time that is not used by another programs.
   And it's possible to return to normal mode without special rights since Linux 2.6.39 */

void Qw_SetBackgroundPriority(bool background)
{
  DIR *dir = opendir("/proc/self/task");
  if (!dir)
    return;
  while (const struct dirent *de = readdir(dir))
  {
    const int tid = atoi(de->d_name);
    if (tid <= 0)
      continue;
    struct sched_param param;
    memset(&param, 0, sizeof(param));
    sched_setscheduler(tid, background ? SCHED_IDLE : SCHED_OTHER, &param);
  }
  closedir(dir);
}

void Qw_GetDocumentsPath(UString &path)
{
  path = Qw_PathFromQt(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
}

// ---------- paths ----------

/* 7-Zip converts wrong UTF-8 sequences in names to special characters,
   and it can restore original bytes from these characters */

AString Qw_PathToLocal(const wchar_t *path) { return us2fs(path); }
QString Qw_PathToQt(const wchar_t *path) { return Qw_Str(path); }
UString Qw_PathFromQt(const QString &path) { return Qw_UStr(path); }

// ---------- processes ----------

static QByteArray ToLocal(const wchar_t *path)
{
  const AString s = Qw_PathToLocal(path);
  return QByteArray(s.Ptr(), (int)s.Len());
}

namespace NWindows {

WRes CProcess::Create(LPCWSTR imageName, const UStringVector &params, LPCWSTR curDir)
{
  QList<QByteArray> args;
  args += ToLocal(imageName);
  FOR_VECTOR (i, params)
    args += ToLocal(params[i]);
  _pid = 0;
  return Desktop_StartProcess(args, curDir ? ToLocal(curDir) : QByteArray(), _pid);
}

bool CProcess::CreateForDocument(LPCWSTR path, LPCWSTR curDir, const char *mimeType)
{
  _pid = 0;
  const QString qpath = Qw_PathToQt(path);
  QString mime (mimeType);
  if (mime.isEmpty())
  {
    if (!qpath.startsWith('/') && qpath.contains(':'))
      mime = "x-scheme-handler/" + QUrl(qpath).scheme();
    else
      mime = Desktop_GetMimeType(qpath);
  }
  const QByteArray dir = curDir ? ToLocal(curDir) : QByteArray();
  for (const CDesktopApp &app : Desktop_GetApps(mime))
  {
    const QList<QList<QByteArray>> commands = Desktop_GetCommands(app, { ToLocal(path) });
    if (!commands.isEmpty()
        && Desktop_StartProcess(commands[0], app.WorkDir.isEmpty() ? dir : app.WorkDir.toLocal8Bit(), _pid) == 0)
      return true;
  }
  return false;
}

bool CProcess::IsRunning()
{
  return _pid > 0 && Desktop_IsProcessRunning(_pid);
}

DWORD CProcess::Wait()
{
  const bool isGui = Qw_IsGuiThread();
  while (IsRunning())
  {
    if (isGui)
      QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    usleep(20 * 1000);
  }
  return 0;
}

}

bool Qw_OpenWithDesktop(const wchar_t *path)
{
  CProcess process;
  if (process.CreateForDocument(path, NULL))
    return true;
  UStringVector args;
  args.Add(UString(path));
  return process.Create(L"xdg-open", args, NULL) == 0;
}

void ShellExecute(HWND, LPCWSTR, LPCWSTR file, LPCWSTR, LPCWSTR, int)
{
  Qw_OpenWithDesktop(file);
}

// ---------- clipboard ----------

namespace NWindows {

bool ClipboardIsFormatAvailableHDROP() { return false; }

bool ClipboardSetText(HWND owner, const UString &s)
{
  QW_GUI(ClipboardSetText(owner, s))
  QGuiApplication::clipboard()->setText(Qw_Str(s).remove('\r'));
  return true;
}

// ---------- file dialogs ----------

static QStringList GetMasks(const UString &masks)
{
  QStringList res;
  for (QString s : Qw_Str(masks).split(';', Qt::SkipEmptyParts))
  {
    s = s.trimmed();
    res += (s == "*.*") ? QString("*") : s;
  }
  return res;
}

bool CCommonDialogInfo::CommonDlg_BrowseForFile(LPCWSTR lpstrInitialDir, const UStringVector &filters)
{
  QW_GUI(CommonDlg_BrowseForFile(lpstrInitialDir, filters))

  QFileDialog dialog(Qw_OwnerWidget(hwndOwner));
  dialog.setWindowTitle(lpstrTitle ? Qw_Str(lpstrTitle) : QFileDialog::tr(SaveMode ? "Save As" : "Open"));
  dialog.setAcceptMode(SaveMode ? QFileDialog::AcceptSave : QFileDialog::AcceptOpen);
  dialog.setFileMode(SaveMode ? QFileDialog::AnyFile : QFileDialog::ExistingFile);
  dialog.setOption(QFileDialog::HideNameFilterDetails);
  // 7-Zip shows its own request
  dialog.setOption(QFileDialog::DontConfirmOverwrite);
  if (lpstrInitialDir)
    dialog.setDirectory(Qw_PathToQt(lpstrInitialDir));

  QStringList names;
  for (unsigned i = 0; i + 1 < filters.Size(); i += 2)
  {
    QString name = Qw_Str(filters[i]);
    // Qt uses text in last brackets as list of masks
    name += " (" + GetMasks(filters[i + 1]).join(' ') + ')';
    names += name;
  }
  if (!names.isEmpty())
  {
    dialog.setNameFilters(names);
    if (FilterIndex >= 0 && FilterIndex < names.size())
      dialog.selectNameFilter(dialog.nameFilters().at(FilterIndex));
  }
  if (!FilePath.IsEmpty())
    dialog.selectFile(Qw_PathToQt(FilePath));
  if (dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty())
    return false;
  FilePath = Qw_PathFromQt(dialog.selectedFiles().at(0));
  FilterIndex = names.isEmpty() ? -1 : (int)dialog.nameFilters().indexOf(dialog.selectedNameFilter());
  return true;
}

namespace NShell {

// menu commands get the names directly. So there are no shell objects
bool GetPathFromIDList(LPCITEMIDLIST, UString &) { return false; }
HRESULT DataObject_GetData_HDROP_or_IDLIST_Names(IDataObject *, UStringVector &) { return E_NOTIMPL; }
HRESULT DataObject_GetData_FILE_ATTRS(IDataObject *, CFileAttribs &) { return E_NOTIMPL; }

bool BrowseForFolder(HWND owner, LPCTSTR title, LPCTSTR initialFolder, CSysString &resultPath)
{
  QW_GUI(BrowseForFolder(owner, title, initialFolder, resultPath))

  QFileDialog dialog(Qw_OwnerWidget(owner), Qw_Str(title));
  dialog.setFileMode(QFileDialog::Directory);
  dialog.setOption(QFileDialog::ShowDirsOnly);
  if (initialFolder && *initialFolder)
  {
    QString s = QDir::cleanPath(Qw_PathToQt(initialFolder));
    while (!QFileInfo(s).isDir())
    {
      const QString parent = QFileInfo(s).path();
      if (parent == s || parent == ".")
      {
        s = QDir::homePath();
        break;
      }
      s = parent;
    }
    dialog.setDirectory(s);
  }
  if (dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty())
    return false;
  resultPath = Qw_PathFromQt(dialog.selectedFiles().at(0));
  return true;
}

}}

// ---------- trash ----------

void Qw_MoveToTrash_Ask(HWND parent, const UStringVector &paths)
{
  if (paths.IsEmpty())
    return;
  UString title, text;
  if (paths.Size() == 1)
  {
    const bool isDir = QFileInfo(Qw_PathToQt(paths[0])).isDir()
        && !QFileInfo(Qw_PathToQt(paths[0])).isSymLink();
    title = LangString(isDir ? IDS_CONFIRM_FOLDER_DELETE : IDS_CONFIRM_FILE_DELETE);
    text = MyFormatNew(isDir ? IDS_WANT_TO_DELETE_FOLDER : IDS_WANT_TO_DELETE_FILE, paths[0]);
  }
  else
  {
    title = LangString(IDS_CONFIRM_ITEMS_DELETE);
    text = MyFormatNew(IDS_WANT_TO_DELETE_ITEMS, NumberToString(paths.Size()));
  }
  if (MessageBoxW(parent, text, title, MB_YESNO | MB_ICONQUESTION) != IDYES)
    return;
  QGuiApplication::setOverrideCursor(Qt::WaitCursor);
  UString errors;
  FOR_VECTOR (i, paths)
  {
    errno = 0;
    QFile f(Qw_PathToQt(paths[i]));
    if (f.moveToTrash())
      continue;
    errors += paths[i];
    errors.Add_LF();
    if (errors.Len() > 2000)
      break;
  }
  QGuiApplication::restoreOverrideCursor();
  if (!errors.IsEmpty())
    MessageBoxW(parent, UString("Can't move to trash:\n\n") + errors, L"7-Zip", MB_OK | MB_ICONERROR);
}

// ---------- progress in the dock ----------

namespace {

class CTaskbarList Z7_final: public ITaskbarList3, public CMyUnknownImp
{
  bool _visible;
  int _percents;

  void Send(bool visible, int percents)
  {
    if (visible == _visible && percents == _percents)
      return;
    _visible = visible;
    _percents = percents;
    QDBusMessage msg = QDBusMessage::createSignal("/com/canonical/unity/launcherentry/7zip",
        "com.canonical.Unity.LauncherEntry", "Update");
    QVariantMap map;
    map.insert("progress", percents / 100.0);
    map.insert("progress-visible", visible);
    msg << QString("application://" kA7zDesktopId) << map;
    QDBusConnection::sessionBus().send(msg);
  }
public:
  STDMETHOD(QueryInterface)(REFIID, void **p) throw() override { *p = NULL; return E_NOINTERFACE; }
  Z7_COM_ADDREF_RELEASE
public:
  CTaskbarList(): _visible(false), _percents(0) {}
  ~CTaskbarList() { Send(false, 0); }

  STDMETHOD(HrInit)() override { return S_OK; }
  STDMETHOD(SetProgressValue)(HWND, ULONGLONG completed, ULONGLONG total) override
  {
    Send(true, total == 0 ? 0 : (int)qMin(100.0, (double)completed * 100 / (double)total));
    return S_OK;
  }
  STDMETHOD(SetProgressState)(HWND, TBPFLAG flags) override
  {
    Send(flags != TBPF_NOPROGRESS, _percents);
    return S_OK;
  }
};

}

ITaskbarList3 *Qw_CreateTaskbarList()
{
  if (!QDBusConnection::sessionBus().isConnected())
    return NULL;
  ITaskbarList3 *p = new CTaskbarList;
  p->AddRef();
  return p;
}

// ---------- menu of the desktop ----------

namespace {

enum { kCmd_Open, kCmd_Trash, kCmd_Properties, kCmd_Apps };

class CDesktopMenu Z7_final: public IContextMenu, public CMyUnknownImp
{
  HWND _parent;
  UStringVector _paths;
  QList<CDesktopApp> _apps;

  QList<QByteArray> GetLocalPaths() const
  {
    QList<QByteArray> res;
    FOR_VECTOR (i, _paths)
      res += ToLocal(_paths[i]);
    return res;
  }
  HRESULT OpenWithApp(const CDesktopApp &app)
  {
    for (const QList<QByteArray> &cmd : Desktop_GetCommands(app, GetLocalPaths()))
    {
      int pid;
      const int res = Desktop_StartProcess(cmd, app.WorkDir.isEmpty() ?
          QFile::encodeName(QFileInfo(Qw_PathToQt(_paths[0])).path()) : app.WorkDir.toLocal8Bit(), pid);
      if (res != 0)
        return HRESULT_FROM_WIN32((DWORD)res);
    }
    return S_OK;
  }
  HRESULT ShowProperties()
  {
    // file managers of GNOME, KDE, Cinnamon and Xfce support it
    QStringList uris;
    for (const QByteArray &p : GetLocalPaths())
    {
      QByteArray s = p;
      while (s.size() > 1 && s.endsWith('/'))
        s.chop(1);
      uris += QString::fromLatin1("file://" + s.toPercentEncoding("/"));
    }
    QDBusMessage msg = QDBusMessage::createMethodCall("org.freedesktop.FileManager1",
        "/org/freedesktop/FileManager1", "org.freedesktop.FileManager1", "ShowItemProperties");
    msg << uris << QString();
    const QDBusMessage reply = QDBusConnection::sessionBus().call(msg, QDBus::BlockWithGui, 10000);
    return reply.type() == QDBusMessage::ErrorMessage ? E_NOTIMPL : S_OK;
  }
public:
  STDMETHOD(QueryInterface)(REFIID, void **p) throw() override { *p = NULL; return E_NOINTERFACE; }
  Z7_COM_ADDREF_RELEASE
public:

  CDesktopMenu(HWND parent, const UStringVector &paths): _parent(parent), _paths(paths)
  {
    // the application must support all types
    QStringList types;
    FOR_VECTOR (i, paths)
    {
      const QString mime = Desktop_GetMimeType(Qw_PathToQt(paths[i]));
      if (types.contains(mime))
        continue;
      types += mime;
      const QList<CDesktopApp> apps = Desktop_GetApps(mime);
      if (types.size() == 1)
      {
        _apps = apps;
        continue;
      }
      for (int k = _apps.size(); --k >= 0;)
      {
        bool found = false;
        for (const CDesktopApp &app : apps)
          if (app.Id == _apps[k].Id)
            found = true;
        if (!found)
          _apps.removeAt(k);
      }
      if (types.size() > 8)
        break;
    }
  }

  STDMETHOD(QueryContextMenu)(HMENU menu, UINT index, UINT idFirst, UINT, UINT) override
  {
    UString openName = LangString(IDM_OPEN);
    if (openName.IsEmpty())
      openName = "&Open";
    UINT pos = index;
    if (!_apps.isEmpty())
    {
      InsertMenuW(menu, pos++, MF_BYPOSITION | MF_STRING, idFirst + kCmd_Open, openName);
      HMENU sub = CreatePopupMenu();
      for (int i = 0; i < _apps.size() && i < 50; i++)
        AppendMenuW(sub, MF_STRING, idFirst + kCmd_Apps + (UINT)i, Qw_UStr(QString(_apps[i].Name).replace('&', "&&")));
      InsertMenuW(menu, pos++, MF_BYPOSITION | MF_POPUP, (UINT_PTR)sub, L"Open with");
      InsertMenuW(menu, pos++, MF_BYPOSITION | MF_SEPARATOR, 0, NULL);
    }
    InsertMenuW(menu, pos++, MF_BYPOSITION | MF_STRING, idFirst + kCmd_Trash, L"Move to Trash");
    InsertMenuW(menu, pos++, MF_BYPOSITION | MF_SEPARATOR, 0, NULL);
    InsertMenuW(menu, pos++, MF_BYPOSITION | MF_STRING, idFirst + kCmd_Properties, LangString(IDS_PROPERTIES));
    return (HRESULT)(kCmd_Apps + _apps.size()); // number of command ids
  }

  STDMETHOD(InvokeCommand)(LPCMINVOKECOMMANDINFO info) override
  {
    unsigned cmd;
    if (IS_INTRESOURCE(info->lpVerb))
      cmd = LOWORD((ULONG_PTR)info->lpVerb);
    else if (strcmp(info->lpVerb, "properties") == 0)
      cmd = kCmd_Properties;
    else
      return E_INVALIDARG;
    switch (cmd)
    {
      case kCmd_Open: return _apps.isEmpty() ? E_FAIL : OpenWithApp(_apps[0]);
      case kCmd_Trash: Qw_MoveToTrash_Ask(_parent, _paths); return S_OK;
      case kCmd_Properties: return ShowProperties();
    }
    cmd -= kCmd_Apps;
    if (cmd >= (unsigned)_apps.size())
      return E_INVALIDARG;
    return OpenWithApp(_apps[(int)cmd]);
  }

  STDMETHOD(GetCommandString)(UINT_PTR, UINT, UINT *, LPSTR, UINT) override { return E_NOTIMPL; }
};

}

HRESULT Qw_CreateShellContextMenu(HWND parent, const UStringVector &paths, IContextMenu **menu)
{
  *menu = NULL;
  if (paths.IsEmpty())
    return E_FAIL;
  IContextMenu *p = new CDesktopMenu(parent, paths);
  p->AddRef();
  *menu = p;
  return S_OK;
}

// ---------- mail ----------

bool Qw_SendMail(const FStringVector &paths, const UString &address);
bool Qw_SendMail(const FStringVector &paths, const UString &address)
{
  QStringList args;
  FOR_VECTOR (i, paths)
    args << "--attach" << Qw_PathToQt(fs2us(paths[i]));
  if (!address.IsEmpty())
    args << Qw_Str(address);
  return QProcess::execute("xdg-email", args) == 0;
}
