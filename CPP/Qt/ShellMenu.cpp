// ShellMenu.cpp : 7-Zip menu for file managers

/*
  7zFM --shell-menu list        : it writes the menu to stdout in JSON format
  7zFM --shell-menu run INDEX   : it executes the command from the menu
  Full paths of files are read from stdin. Each path is terminated with zero byte.

  So the extensions of file managers show same menu that explorer.exe shows in Windows,
  and they don't need the code for settings, languages and names of archives.
*/

#include "../Common/StdAfx.h"

#include <stdio.h>
#include <string.h>

#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>

#include "../Common/MyCom.h"

#include "../Windows/FileFind.h"
#include "../Windows/Menu.h"

#include "../7zip/UI/Common/ZipRegistry.h"
#include "../7zip/UI/Explorer/ContextMenu.h"
#include "../7zip/UI/FileManager/LangUtils.h"

#include "QwImpl.h"

using namespace NWindows;

static const char * const kSwitch = "--shell-menu";
static const UINT kIdFirst = 1;
static const UINT kIdLast = 0x7FFF;

static bool ReadPaths(UStringVector &paths)
{
  QByteArray data;
  char buf[1 << 14];
  for (;;)
  {
    const size_t num = fread(buf, 1, sizeof(buf), stdin);
    if (num == 0)
      break;
    data.append(buf, (qsizetype)num);
  }
  if (ferror(stdin))
    return false;
  for (const QByteArray &s : data.split(0))
  {
    if (s.isEmpty())
      continue;
    if (s[0] != '/')
      return false;
    paths.Add(fs2us(FString(s.constData())));
  }
  return !paths.IsEmpty();
}

static bool CreateMenuObject(CMyComPtr<IContextMenu> &contextMenu, HMENU menu)
{
  UStringVector paths;
  if (!ReadPaths(paths))
    return false;
  CZipContextMenu *spec = new CZipContextMenu;
  contextMenu = spec;
  // we have full list of files here, so it's same case as the menu in 7-Zip File Manager
  spec->Init_For_7zFM();
  spec->_attribs.FirstDirIndex = -1;
  FOR_VECTOR (i, paths)
  {
    NFile::NFind::CFileInfo fi;
    if (!fi.Find_FollowLink(us2fs(paths[i])))
      return false;
    if (fi.IsDir())
    {
      spec->_attribs.FirstDirIndex = (int)i;
      break;
    }
  }
  spec->_fileNames = paths;
  return SUCCEEDED(contextMenu->QueryContextMenu(menu, 0, kIdFirst, kIdLast, CMF_EXPLORE));
}

static QJsonArray MenuToJson(HMENU menu, bool icons)
{
  QJsonArray res;
  const int num = GetMenuItemCount(menu);
  for (int i = 0; i < num; i++)
  {
    CMenu m;
    m.Attach(menu);
    CMenuItem item;
    item.fMask = MIIM_TYPE | MIIM_ID | MIIM_SUBMENU;
    if (!m.GetItem((UINT)i, true, item))
      continue;
    QJsonObject obj;
    if (item.fType & MFT_SEPARATOR)
      obj.insert("separator", true);
    else
    {
      // "&" is mnemonic in Windows
      QString s = Qw_Str(item.StringValue);
      s.replace("&&", QString(QChar(1)));
      s.remove('&');
      s.replace(QChar(1), '&');
      obj.insert("text", s);
      if (icons)
        obj.insert("icon", true);
      if (item.hSubMenu)
        obj.insert("menu", MenuToJson(item.hSubMenu, icons));
      else
        obj.insert("id", (int)(item.wID - kIdFirst));
    }
    res.append(obj);
  }
  return res;
}

bool CheckContextMenuHandler(const UString &path, UInt32 wow);

static bool List(int argc, char **argv, int &res)
{
  if (argc != 3 || strcmp(argv[1], kSwitch) != 0 || strcmp(argv[2], "list") != 0)
    return false;
  res = 0;
  QJsonArray items;
  if (CheckContextMenuHandler(UString(), 0))
  {
    LoadLangOneTime();
    HMENU menu = CreatePopupMenu();
    CMyComPtr<IContextMenu> contextMenu;
    try
    {
      if (CreateMenuObject(contextMenu, menu))
      {
        CContextMenuInfo ci;
        ci.Load();
        items = MenuToJson(menu, ci.MenuIcons.Val);
      }
    }
    catch(...) { res = 2; }
  }
  const QByteArray data = QJsonDocument(items).toJson(QJsonDocument::Compact);
  fwrite(data.constData(), 1, (size_t)data.size(), stdout);
  fputc('\n', stdout);
  return true;
}

// the list doesn't need the connection to display. So it works faster.
static const struct CEarlyInit
{
  CEarlyInit() { g_QwEarlyMain = List; }
} g_EarlyInit;

bool ShellMenu_Run(const UStringVector &args)
{
  if (args.Size() != 3 || !args[0].IsEqualTo(kSwitch) || !args[1].IsEqualTo("run"))
    return false;
  const int index = Qw_Str(args[2]).toInt();
  HMENU menu = CreatePopupMenu();
  CMyComPtr<IContextMenu> contextMenu;
  if (index >= 0 && CreateMenuObject(contextMenu, menu))
  {
    CMINVOKECOMMANDINFO ci;
    memset(&ci, 0, sizeof(ci));
    ci.cbSize = sizeof(ci);
    ci.lpVerb = (LPCSTR)(uintptr_t)(WORD)index;
    contextMenu->InvokeCommand(&ci);
  }
  return true;
}
