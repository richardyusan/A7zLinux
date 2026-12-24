// FileAssocLinux.cpp : file associations. It replaces 7zip/UI/FileManager/RegistryAssociations.cpp

/*
Linux desktops associate programs with MIME types, and there is a database that links
file name extensions with MIME types. So the state of some extensions can be linked together.
  HKEY_CURRENT_USER  : ~/.config/mimeapps.list
  HKEY_LOCAL_MACHINE : /etc/xdg/mimeapps.list (it requires root rights)
*/

#include "QwDesktop.h"
#include "QwImpl.h"

#include "../Windows/DLL.h"
#include "../Common/StringConvert.h"

#include "../7zip/UI/FileManager/RegistryAssociations.h"
#include "../7zip/UI/Explorer/RegistryContextMenu.h"
#include "../Windows/Registry.h"

namespace NRegistryAssoc {

static QString GetList(HKEY key) { return Desktop_GetListPath(key == HKEY_LOCAL_MACHINE); }

bool CShellExtInfo::ReadFromRegistry(HKEY hkey, const CSysString &ext)
{
  ProgramKey.Empty();
  IconPath.Empty();
  IconIndex = -1;
  const QString mime = Desktop_GetMimeForExt(Qw_Str(ext));
  if (mime.isEmpty())
    return false;
  QString id = Desktop_ReadDefault(GetList(hkey), mime);
  if (id.isEmpty() && hkey == HKEY_LOCAL_MACHINE)
  {
    // the default of the system, if the user didn't change it
    if (Desktop_ReadDefault(GetList(HKEY_CURRENT_USER), mime).isEmpty())
      id = Desktop_GetDefaultAppId(mime);
  }
  if (id.isEmpty())
    return false;
  if (id == kA7zDesktopId)
  {
    ProgramKey = "7-Zip.";
    ProgramKey += ext;
    IconPath = fs2us(NWindows::NDLL::GetModuleDirPrefix());
    IconPath += "7z.so";
    return true;
  }
  CDesktopApp app;
  if (!Desktop_LoadApp(id, app))
    return false;
  ProgramKey = Qw_UStr(app.Name);
  IconPath = Qw_UStr("theme-icon:" + app.Icon);
  IconIndex = 0;
  return true;
}

bool CShellExtInfo::IsIt7Zip() const
{
  return ProgramKey.IsPrefixedBy_Ascii_NoCase("7-Zip.");
}

LONG DeleteShellExtensionInfo(HKEY hkey, const CSysString &ext)
{
  const QString mime = Desktop_GetMimeForExt(Qw_Str(ext));
  if (mime.isEmpty())
    return 0;
  return Desktop_WriteDefault(GetList(hkey), mime, QString());
}

LONG AddShellExtensionInfo(HKEY hkey,
    const CSysString &ext,
    const UString & /* programTitle */,
    const UString & /* programOpenCommand */,
    const UString & /* iconPath */, int /* iconIndex */
    )
{
  const QString mime = Desktop_GetMimeForExt(Qw_Str(ext));
  if (mime.isEmpty())
    return ENOENT;
  return Desktop_WriteDefault(GetList(hkey), mime, kA7zDesktopId);
}

}

// ---------- menu of file managers ----------

/* The extensions for file managers are installed with the package.
   They read that value, and they don't show the menu, if (value == 0) */

static const wchar_t * const kOptionsKey = L"Software\\7-Zip\\Options";
static const wchar_t * const kMenuValue = L"ShellMenu";

bool CheckContextMenuHandler(const UString & /* path */, UInt32 /* wow */)
{
  NWindows::NRegistry::CKey key;
  bool value = true;
  if (key.Open(HKEY_CURRENT_USER, kOptionsKey, KEY_READ) == ERROR_SUCCESS)
    key.GetValue_bool_IfOk(kMenuValue, value);
  return value;
}

LONG SetContextMenuHandler(bool setMode, const UString & /* path */, UInt32 /* wow */)
{
  NWindows::NRegistry::CKey key;
  const LONG res = key.Create(HKEY_CURRENT_USER, kOptionsKey);
  return res != ERROR_SUCCESS ? res : key.SetValue(kMenuValue, setMode);
}
