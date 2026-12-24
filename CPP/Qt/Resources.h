// Resources.h : tables that rc2cpp.py generates from the original .rc files

#ifndef A7Z_QT_RESOURCES_H
#define A7Z_QT_RESOURCES_H

#include "QtWin32.h"

struct CQwDlgItem
{
  const wchar_t *Class;
  const wchar_t *Text;
  int Id;
  short X, Y, W, H; // dialog units
  UINT Style;
};

struct CQwDlgTemplate
{
  int Id;
  const wchar_t *Caption;
  short W, H; // dialog units
  UINT Style;
  const CQwDlgItem *Items;
};

struct CQwMenuRow
{
  int Level; // -1 : end of table
  bool Popup;
  const wchar_t *Text;
  int Id;
  UINT Flags;
};

struct CQwString
{
  int Id;
  const wchar_t *Text;
};

extern const CQwDlgTemplate g_QwDialogs[];
extern const CQwMenuRow g_QwMainMenu[];
extern const CQwString g_QwStrings[];

#endif
