// QtWin32.h : the subset of the Win32 API that 7-Zip GUI uses, implemented with Qt

/*
7-Zip GUI code talks to the system through thin wrappers in CPP/Windows and
CPP/Windows/Control. On Linux these wrappers are compiled unchanged against
this header. All functions below are implemented with Qt widgets in the
QtWin32*.cpp files. It contains only what 7-Zip needs.

Threads: functions that touch widgets can be called from any thread.
If the caller is not the GUI thread, the call is forwarded to GUI thread and
the caller waits for the result (as SendMessage() does in Windows).
*/

#ifndef A7Z_QT_WIN32_H
#define A7Z_QT_WIN32_H

#include <stdint.h>
#include <string.h>
#include <wchar.h>
#include <errno.h>

#include "../Common/MyWindows.h"
#include "../../C/Threads.h"

typedef intptr_t INT_PTR;
typedef uintptr_t UINT_PTR;
typedef intptr_t LONG_PTR;
typedef uintptr_t ULONG_PTR;
typedef uintptr_t DWORD_PTR;
typedef UINT_PTR WPARAM;
typedef LONG_PTR LPARAM;
typedef LONG_PTR LRESULT;
typedef DWORD COLORREF;
typedef UInt64 UINT64;
typedef WORD ATOM;
typedef WORD LANGID;
typedef BOOL *LPBOOL, *PBOOL;
typedef DWORD *LPDWORD, *PDWORD;
typedef BYTE *LPBYTE;
typedef void *LPVOID, *PVOID;
typedef const void *LPCVOID;
typedef WCHAR *LPWSTR;
typedef CHAR *LPSTR;
typedef TCHAR *LPTSTR;
typedef void *HANDLE;
typedef size_t SIZE_T;
typedef void *HGLOBAL;
typedef void *HGDIOBJ;

struct HWND__;       typedef HWND__ *HWND;
struct HMENU__;      typedef HMENU__ *HMENU;
struct HIMAGELIST__; typedef HIMAGELIST__ *HIMAGELIST;
struct HICON__;      typedef HICON__ *HICON;
typedef HICON HCURSOR;
struct HBITMAP__;    typedef HBITMAP__ *HBITMAP;
struct HKEY__;       typedef HKEY__ *HKEY;
struct HDC__;        typedef HDC__ *HDC;
typedef void *HINSTANCE;
typedef void *HBRUSH;
typedef void *HFONT;

#define CALLBACK
#define APIENTRY
#ifndef CONST
#define CONST const
#endif

#define MAKELONG(a, b)   ((LONG)(((WORD)(((DWORD_PTR)(a)) & 0xffff)) | ((DWORD)((WORD)(((DWORD_PTR)(b)) & 0xffff))) << 16))
#define MAKEWPARAM(l, h) ((WPARAM)(DWORD)MAKELONG(l, h))
#define MAKELPARAM(l, h) ((LPARAM)(DWORD)MAKELONG(l, h))
#define MAKEINTRESOURCEW(i) ((LPCWSTR)((ULONG_PTR)((WORD)(i))))
#define MAKEINTRESOURCE     MAKEINTRESOURCEW
#define IS_INTRESOURCE(r)   ((((ULONG_PTR)(r)) >> 16) == 0)
#define ZeroMemory(p, size) memset((p), 0, (size))
#define RGB(r, g, b) ((COLORREF)(((BYTE)(r) | ((WORD)((BYTE)(g)) << 8)) | (((DWORD)(BYTE)(b)) << 16)))
#define GET_X_LPARAM(lp) ((int)(short)LOWORD(lp))
#define GET_Y_LPARAM(lp) ((int)(short)HIWORD(lp))

typedef struct tagRECT { LONG left, top, right, bottom; } RECT, *LPRECT;
typedef const RECT *LPCRECT;
typedef struct tagPOINT { LONG x, y; } POINT, *LPPOINT;
typedef struct tagSIZE { LONG cx, cy; } SIZE, *LPSIZE;

#ifndef RECT_SIZE_X
#define RECT_SIZE_X(r) ((r).right - (r).left)
#define RECT_SIZE_Y(r) ((r).bottom - (r).top)
#endif

typedef struct { HWND hwnd; UINT message; WPARAM wParam; LPARAM lParam; } MSG, *LPMSG;
typedef struct { UINT length, flags, showCmd; POINT ptMinPosition, ptMaxPosition; RECT rcNormalPosition; } WINDOWPLACEMENT;

typedef LRESULT (*WNDPROC)(HWND, UINT, WPARAM, LPARAM);
typedef INT_PTR (*DLGPROC)(HWND, UINT, WPARAM, LPARAM);
typedef void (*TIMERPROC)(HWND, UINT, UINT_PTR, DWORD);

typedef struct
{
  UINT style;
  WNDPROC lpfnWndProc;
  int cbClsExtra, cbWndExtra;
  HINSTANCE hInstance;
  HICON hIcon;
  HCURSOR hCursor;
  HBRUSH hbrBackground;
  LPCWSTR lpszMenuName, lpszClassName;
} WNDCLASSW, WNDCLASS;

typedef struct
{
  LPVOID lpCreateParams;
  HWND hwndParent;
} CREATESTRUCT, *LPCREATESTRUCT;

// ---------- windows ----------

enum
{
  WS_OVERLAPPED = 0, WS_TABSTOP = 0x00010000, WS_GROUP = 0x00020000,
  WS_MAXIMIZEBOX = 0x00010000, WS_MINIMIZEBOX = 0x00020000,
  WS_THICKFRAME = 0x00040000, WS_SIZEBOX = WS_THICKFRAME, WS_SYSMENU = 0x00080000,
  WS_HSCROLL = 0x00100000, WS_VSCROLL = 0x00200000, WS_BORDER = 0x00800000, WS_CAPTION = 0x00C00000,
  WS_MAXIMIZE = 0x01000000, WS_CLIPCHILDREN = 0x02000000, WS_CLIPSIBLINGS = 0x04000000,
  WS_DISABLED = 0x08000000, WS_VISIBLE = 0x10000000, WS_CHILD = 0x40000000
};
#define WS_POPUP 0x80000000u
#define WS_OVERLAPPEDWINDOW (WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX)
#define WS_EX_TOOLWINDOW 0x80
#define WS_EX_CLIENTEDGE 0x200
#define DS_MODALFRAME 0x80
#define DS_CENTER 0x800
#define CW_USEDEFAULT ((int)0x80000000)

enum { SW_HIDE = 0, SW_SHOWNORMAL = 1, SW_SHOWMAXIMIZED = 3, SW_SHOW = 5, SW_SHOWDEFAULT = 10 };
enum { SIZE_RESTORED = 0, SIZE_MINIMIZED = 1, SIZE_MAXIMIZED = 2, SIZE_MAXSHOW = 3, SIZE_MAXHIDE = 4 };
enum { SWP_NOSIZE = 1, SWP_NOMOVE = 2, SWP_NOZORDER = 4, SWP_NOACTIVATE = 0x10 };
#define HWND_TOP ((HWND)0)

enum
{
  WM_CREATE = 0x0001, WM_DESTROY = 0x0002, WM_SIZE = 0x0005, WM_ACTIVATE = 0x0006, WM_SETFOCUS = 0x0007, WM_KILLFOCUS = 0x0008,
  WM_SETREDRAW = 0x000B, WM_SETTEXT = 0x000C, WM_CLOSE = 0x0010, WM_NEXTDLGCTL = 0x0028, WM_SETFONT = 0x0030,
  WM_NOTIFY = 0x004E, WM_HELP = 0x0053, WM_CONTEXTMENU = 0x007B, WM_SETICON = 0x0080, WM_NCCREATE = 0x0081, WM_GETDLGCODE = 0x0087,
  WM_KEYDOWN = 0x0100, WM_KEYUP = 0x0101, WM_CHAR = 0x0102, WM_SYSKEYDOWN = 0x0104, WM_SYSKEYUP = 0x0105, WM_SYSCHAR = 0x0106,
  WM_INITDIALOG = 0x0110, WM_COMMAND = 0x0111, WM_SYSCOMMAND = 0x0112, WM_TIMER = 0x0113, WM_INITMENUPOPUP = 0x0117,
  WM_MOUSEMOVE = 0x0200, WM_LBUTTONDOWN = 0x0201, WM_LBUTTONUP = 0x0202, WM_DROPFILES = 0x0233,
  WM_USER = 0x0400, WM_APP = 0x8000
};
#define WA_INACTIVE 0
#define MK_LBUTTON 1
#define GWL_STYLE (-16)
#define GWL_EXSTYLE (-20)
#define GWLP_WNDPROC (-4)
#define GWLP_USERDATA (-21)
#define DWLP_MSGRESULT 0

ATOM RegisterClassW(const WNDCLASSW *wc);
BOOL GetClassInfoW(HINSTANCE inst, LPCWSTR name, WNDCLASSW *wc);
HWND CreateWindowExW(DWORD exStyle, LPCWSTR className, LPCWSTR windowName, DWORD style,
    int x, int y, int width, int height, HWND parent, HMENU menu, HINSTANCE inst, LPVOID param);
#define RegisterClass RegisterClassW
#define GetClassInfo GetClassInfoW
#define CreateWindowEx CreateWindowExW
#define CreateWindow(cls, name, style, x, y, w, h, parent, menu, inst, param) \
    CreateWindowExW(0, cls, name, style, x, y, w, h, parent, menu, inst, param)
BOOL DestroyWindow(HWND h);
BOOL IsWindow(HWND h);
BOOL IsWindowEnabled(HWND h);
BOOL IsWindowVisible(HWND h);
BOOL EnableWindow(HWND h, BOOL enable);
BOOL ShowWindow(HWND h, int cmd);
BOOL UpdateWindow(HWND h);
BOOL InvalidateRect(HWND h, const RECT *r, BOOL erase);
BOOL MoveWindow(HWND h, int x, int y, int width, int height, BOOL repaint);
BOOL SetWindowPos(HWND h, HWND after, int x, int y, int cx, int cy, UINT flags);
BOOL GetWindowRect(HWND h, LPRECT r);
BOOL GetClientRect(HWND h, LPRECT r);
BOOL ClientToScreen(HWND h, LPPOINT p);
BOOL ScreenToClient(HWND h, LPPOINT p);
BOOL IsZoomed(HWND h);
BOOL SetWindowPlacement(HWND h, const WINDOWPLACEMENT *p);
BOOL GetWindowPlacement(HWND h, WINDOWPLACEMENT *p);
BOOL SetForegroundWindow(HWND h);
HWND GetParent(HWND h);
HWND SetFocus(HWND h);
HWND GetFocus();
HWND GetCapture();
HWND SetCapture(HWND h);
BOOL ReleaseCapture();
BOOL SetWindowTextW(HWND h, LPCWSTR s);
int GetWindowTextLengthW(HWND h);
int GetWindowTextW(HWND h, LPWSTR s, int maxCount);
#define SetWindowText SetWindowTextW
#define GetWindowTextLength GetWindowTextLengthW
#define GetWindowText GetWindowTextW
LONG_PTR SetWindowLongPtr(HWND h, int index, LONG_PTR v);
LONG_PTR GetWindowLongPtr(HWND h, int index);
inline LONG SetWindowLong(HWND h, int index, LONG v) { return (LONG)SetWindowLongPtr(h, index, v); }
inline LONG GetWindowLong(HWND h, int index) { return (LONG)GetWindowLongPtr(h, index); }
LRESULT SendMessageW(HWND h, UINT msg, WPARAM w, LPARAM l);
BOOL PostMessageW(HWND h, UINT msg, WPARAM w, LPARAM l);
#define SendMessage SendMessageW
#define PostMessage PostMessageW
LRESULT CallWindowProcW(WNDPROC proc, HWND h, UINT msg, WPARAM w, LPARAM l);
LRESULT DefWindowProcW(HWND h, UINT msg, WPARAM w, LPARAM l);
#define CallWindowProc CallWindowProcW
#define DefWindowProc DefWindowProcW
void PostQuitMessage(int code);
UINT_PTR SetTimer(HWND h, UINT_PTR id, UINT elapse, TIMERPROC proc);
BOOL KillTimer(HWND h, UINT_PTR id);
SHORT GetKeyState(int vk);
UINT MapVirtualKey(UINT code, UINT mapType);
HCURSOR SetCursor(HCURSOR c);
HCURSOR LoadCursor(HINSTANCE inst, LPCWSTR id);
#define IDC_ARROW  MAKEINTRESOURCEW(32512)
#define IDC_WAIT   MAKEINTRESOURCEW(32514)
#define IDC_SIZEWE MAKEINTRESOURCEW(32644)
#define COLOR_WINDOW 5
#define COLOR_BTNFACE 15
void OutputDebugStringA(LPCSTR s);
void OutputDebugStringW(LPCWSTR s);
#define OutputDebugString OutputDebugStringW

// ---------- dialogs ----------

enum { IDOK = 1, IDCANCEL = 2, IDABORT = 3, IDRETRY = 4, IDIGNORE = 5, IDYES = 6, IDNO = 7, IDCLOSE = 8, IDHELP = 9, IDCONTINUE = 11 };

HWND CreateDialogParamW(HINSTANCE inst, LPCWSTR templ, HWND parent, DLGPROC proc, LPARAM param);
INT_PTR DialogBoxParamW(HINSTANCE inst, LPCWSTR templ, HWND parent, DLGPROC proc, LPARAM param);
#define CreateDialogParam CreateDialogParamW
#define DialogBoxParam DialogBoxParamW
BOOL EndDialog(HWND h, INT_PTR result);
HWND GetDlgItem(HWND h, int id);
BOOL SetDlgItemTextW(HWND h, int id, LPCWSTR s);
BOOL SetDlgItemTextA(HWND h, int id, LPCSTR s);
UINT GetDlgItemTextW(HWND h, int id, LPWSTR s, int maxCount);
#define SetDlgItemText SetDlgItemTextW
#define GetDlgItemText GetDlgItemTextW
BOOL SetDlgItemInt(HWND h, int id, UINT value, BOOL isSigned);
UINT GetDlgItemInt(HWND h, int id, BOOL *translated, BOOL isSigned);
HWND GetNextDlgGroupItem(HWND h, HWND ctl, BOOL previous);
HWND GetNextDlgTabItem(HWND h, HWND ctl, BOOL previous);
BOOL MapDialogRect(HWND h, LPRECT r);
BOOL IsDialogMessage(HWND h, LPMSG msg);
LRESULT SendDlgItemMessageW(HWND h, int id, UINT msg, WPARAM w, LPARAM l);
#define SendDlgItemMessage SendDlgItemMessageW
BOOL CheckDlgButton(HWND h, int id, UINT state);
UINT IsDlgButtonChecked(HWND h, int id);
BOOL CheckRadioButton(HWND h, int first, int last, int check);
LONG GetDialogBaseUnits();
#define SPI_GETWORKAREA 0x30
BOOL SystemParametersInfo(UINT action, UINT param, PVOID p, UINT winIni);
typedef struct HMONITOR__ *HMONITOR;
#define MONITOR_DEFAULTTOPRIMARY 1
typedef struct { DWORD cbSize; RECT rcMonitor, rcWork; DWORD dwFlags; } MONITORINFO, *LPMONITORINFO;
HMONITOR MonitorFromWindow(HWND h, DWORD flags);
BOOL GetMonitorInfoA(HMONITOR m, LPMONITORINFO mi);

enum { MB_OK = 0, MB_OKCANCEL = 1, MB_YESNOCANCEL = 3, MB_YESNO = 4,
  MB_ICONSTOP = 0x10, MB_ICONERROR = 0x10, MB_ICONQUESTION = 0x20, MB_ICONWARNING = 0x30, MB_ICONEXCLAMATION = 0x30, MB_ICONINFORMATION = 0x40,
  MB_DEFBUTTON2 = 0x100, MB_TASKMODAL = 0x2000 };
int MessageBoxW(HWND h, LPCWSTR text, LPCWSTR caption, UINT type);

// ---------- button, static, edit, spin, progress ----------

enum { BN_CLICKED = 0, BST_UNCHECKED = 0, BST_CHECKED = 1,
  BS_PUSHBUTTON = 0, BS_DEFPUSHBUTTON = 1, BS_AUTOCHECKBOX = 3, BS_GROUPBOX = 7, BS_AUTORADIOBUTTON = 9, BS_MULTILINE = 0x2000 };
enum { SS_LEFT = 0, SS_CENTER = 1, SS_RIGHT = 2, SS_ICON = 3, SS_LEFTNOWORDWRAP = 0xC, SS_ETCHEDHORZ = 0x10, SS_NOPREFIX = 0x80, SS_REALSIZEIMAGE = 0x800 };
enum { ES_CENTER = 1, ES_MULTILINE = 4, ES_PASSWORD = 0x20, ES_AUTOVSCROLL = 0x40, ES_AUTOHSCROLL = 0x80, ES_READONLY = 0x800, ES_WANTRETURN = 0x1000, ES_NUMBER = 0x2000 };
enum { EN_CHANGE = 0x300 };
enum { EM_SETSEL = 0xB1, EM_SETPASSWORDCHAR = 0xCC };
enum { STM_SETICON = 0x170, STM_GETICON, STM_SETIMAGE, STM_GETIMAGE };
#define IMAGE_ICON 1
enum { PBM_SETPOS = WM_USER + 2, PBM_SETRANGE32 = WM_USER + 6, PBM_SETBARCOLOR = WM_USER + 9, PBM_SETBKCOLOR = 0x2001, PBS_SMOOTH = 1 };
enum { UDS_SETBUDDYINT = 2, UDS_ALIGNRIGHT = 4, UDS_AUTOBUDDY = 0x10, UDS_ARROWKEYS = 0x20, UDS_NOTHOUSANDS = 0x80 };
enum { UDM_SETRANGE = WM_USER + 101, UDM_SETPOS = WM_USER + 103, UDM_GETPOS = WM_USER + 104 };

// ---------- combobox ----------

enum { CBS_DROPDOWN = 2, CBS_DROPDOWNLIST = 3, CBS_AUTOHSCROLL = 0x40, CBS_SORT = 0x100 };
#define CB_ERR (-1)
enum { CBN_SELCHANGE = 1, CBN_SETFOCUS = 3, CBN_EDITCHANGE = 5, CBN_DROPDOWN = 7, CBN_CLOSEUP = 8, CBN_SELENDOK = 9 };
enum { CB_ADDSTRING = 0x143, CB_GETCOUNT = 0x146, CB_GETCURSEL = 0x147, CB_GETLBTEXT = 0x148, CB_GETLBTEXTLEN = 0x149,
  CB_RESETCONTENT = 0x14B, CB_SETCURSEL = 0x14E, CB_SHOWDROPDOWN = 0x14F, CB_GETITEMDATA = 0x150, CB_SETITEMDATA = 0x151 };

typedef struct { UINT mask; INT_PTR iItem; LPWSTR pszText; int cchTextMax, iImage, iSelectedImage, iOverlay, iIndent; LPARAM lParam; } COMBOBOXEXITEMW, COMBOBOXEXITEM;
#define WC_COMBOBOXEXW L"ComboBoxEx32"
enum { CBEIF_TEXT = 1, CBEIF_IMAGE = 2, CBEIF_SELECTEDIMAGE = 4, CBEIF_INDENT = 0x10 };
enum { CBEM_SETIMAGELIST = WM_USER + 2, CBEM_DELETEITEM = CB_ADDSTRING + 1, CBEM_GETEDITCONTROL = WM_USER + 7,
  CBEM_INSERTITEM = WM_USER + 11, CBEM_SETITEM = WM_USER + 12, CBEM_SETEXTENDEDSTYLE = WM_USER + 14, CBEM_SETUNICODEFORMAT = 0x2005,
  CBES_EX_PATHWORDBREAKPROC = 4 };
#define CBEN_BEGINEDIT ((UINT)-804)
#define CBEN_ENDEDITW  ((UINT)-806)
#define CBEN_ENDEDIT CBEN_ENDEDITW
enum { CBENF_KILLFOCUS = 1, CBENF_RETURN = 2, CBENF_ESCAPE = 3, CBENF_DROPDOWN = 4 };

typedef struct { HWND hwndFrom; UINT_PTR idFrom; UINT code; } NMHDR, *LPNMHDR;
typedef struct { NMHDR hdr; BOOL fChanged; int iNewSelection; WCHAR szText[4096]; int iWhy; } NMCBEENDEDITW, *PNMCBEENDEDITW, *PNMCBEENDEDIT;

#define NM_CLICK      ((UINT)-2)
#define NM_DBLCLK     ((UINT)-3)
#define NM_RETURN     ((UINT)-4)
#define NM_RCLICK     ((UINT)-5)
#define NM_SETFOCUS   ((UINT)-7)
#define NM_KILLFOCUS  ((UINT)-8)
#define NM_CUSTOMDRAW ((UINT)-12)

// ---------- listview ----------

#define WC_LISTVIEWW L"SysListView32"
#define WC_LISTVIEW WC_LISTVIEWW
enum { LVS_ICON = 0, LVS_REPORT = 1, LVS_SMALLICON = 2, LVS_LIST = 3, LVS_TYPEMASK = 3, LVS_SINGLESEL = 4, LVS_SHOWSELALWAYS = 8,
  LVS_SHAREIMAGELISTS = 0x40, LVS_AUTOARRANGE = 0x100, LVS_EDITLABELS = 0x200, LVS_OWNERDATA = 0x1000, LVS_NOCOLUMNHEADER = 0x4000, LVS_NOSORTHEADER = 0x8000 };
enum { LVS_EX_GRIDLINES = 1, LVS_EX_CHECKBOXES = 4, LVS_EX_TRACKSELECT = 8, LVS_EX_HEADERDRAGDROP = 0x10, LVS_EX_FULLROWSELECT = 0x20,
  LVS_EX_ONECLICKACTIVATE = 0x40, LVS_EX_UNDERLINEHOT = 0x800 };
enum { LVIF_TEXT = 1, LVIF_IMAGE = 2, LVIF_PARAM = 4, LVIF_STATE = 8 };
enum { LVIS_FOCUSED = 1, LVIS_SELECTED = 2, LVIS_CUT = 4, LVIS_DROPHILITED = 8, LVIS_STATEIMAGEMASK = 0xF000 };
enum { LVCF_FMT = 1, LVCF_WIDTH = 2, LVCF_TEXT = 4, LVCF_SUBITEM = 8, LVCF_ORDER = 0x20 };
enum { LVCFMT_LEFT = 0, LVCFMT_RIGHT = 1, LVCFMT_CENTER = 2 };
enum { LVNI_FOCUSED = 1, LVNI_SELECTED = 2 };
enum { LVSIL_NORMAL = 0, LVSIL_SMALL = 1 };
enum { LVIR_BOUNDS = 0, LVIR_ICON = 1, LVIR_LABEL = 2 };
enum { LVSCW_AUTOSIZE = -1, LVSCW_AUTOSIZE_USEHEADER = -2 };
#define LPSTR_TEXTCALLBACKW ((LPWSTR)-1)
#define INDEXTOSTATEIMAGEMASK(i) ((i) << 12)

typedef struct { UINT mask; int iItem, iSubItem; UINT state, stateMask; LPWSTR pszText; int cchTextMax, iImage; LPARAM lParam; int iIndent; } LVITEMW, LVITEM, LV_ITEMW, LV_ITEM;
typedef struct { UINT mask; int fmt, cx; LPWSTR pszText; int cchTextMax, iSubItem, iImage, iOrder; } LVCOLUMNW, LVCOLUMN, LV_COLUMNW, LV_COLUMN;
typedef struct { NMHDR hdr; int iItem, iSubItem; UINT uNewState, uOldState, uChanged; POINT ptAction; LPARAM lParam; } NMLISTVIEW, *LPNMLISTVIEW;
typedef struct { NMHDR hdr; int iItem, iSubItem; UINT uNewState, uOldState, uChanged; POINT ptAction; LPARAM lParam; UINT uKeyFlags; } NMITEMACTIVATE, *LPNMITEMACTIVATE;
typedef struct { NMHDR hdr; WORD wVKey; UINT flags; } NMLVKEYDOWN, *LPNMLVKEYDOWN;
typedef struct { NMHDR hdr; LVITEMW item; } LV_DISPINFOW, NMLVDISPINFOW;
typedef struct { NMHDR hdr; DWORD dwDrawStage; HDC hdc; RECT rc; DWORD_PTR dwItemSpec; UINT uItemState; LPARAM lItemlParam; } NMCUSTOMDRAW;
typedef struct { NMCUSTOMDRAW nmcd; COLORREF clrText, clrTextBk; int iSubItem; } NMLVCUSTOMDRAW, *LPNMLVCUSTOMDRAW;
typedef struct { POINT pt; UINT flags; int iItem, iSubItem; } LVHITTESTINFO, *LPLVHITTESTINFO;
typedef int (CALLBACK *PFNLVCOMPARE)(LPARAM, LPARAM, LPARAM);
enum { CDDS_PREPAINT = 1, CDDS_ITEMPREPAINT = 0x10001, CDDS_SUBITEM = 0x20000, CDRF_DODEFAULT = 0, CDRF_NEWFONT = 2, CDRF_NOTIFYITEMDRAW = 0x20 };

#define LVN_ITEMCHANGED     ((UINT)-101)
#define LVN_COLUMNCLICK     ((UINT)-108)
#define LVN_BEGINDRAG       ((UINT)-109)
#define LVN_BEGINRDRAG      ((UINT)-111)
#define LVN_ITEMACTIVATE    ((UINT)-114)
#define LVN_KEYDOWN         ((UINT)-155)
#define LVN_BEGINLABELEDITW ((UINT)-175)
#define LVN_ENDLABELEDITW   ((UINT)-176)
#define LVN_GETDISPINFOW    ((UINT)-177)
#define LVN_GETDISPINFO     LVN_GETDISPINFOW

BOOL ListView_DeleteAllItems(HWND h);
BOOL ListView_DeleteItem(HWND h, int i);
BOOL ListView_DeleteColumn(HWND h, int i);
int ListView_InsertColumn(HWND h, int i, const LVCOLUMN *c);
BOOL ListView_GetColumn(HWND h, int i, LVCOLUMN *c);
BOOL ListView_SetColumnOrderArray(HWND h, int count, int *order);
BOOL ListView_GetColumnOrderArray(HWND h, int count, int *order);
BOOL ListView_SetColumnWidth(HWND h, int i, int width);
int ListView_InsertItem(HWND h, const LVITEM *item);
BOOL ListView_SetItem(HWND h, const LVITEM *item);
BOOL ListView_GetItem(HWND h, LVITEM *item);
void ListView_SetItemCount(HWND h, int n);
#define ListView_SetItemCountEx(h, n, flags) ListView_SetItemCount(h, n)
int ListView_GetItemCount(HWND h);
UINT ListView_GetSelectedCount(HWND h);
int ListView_GetSelectionMark(HWND h);
int ListView_GetNextItem(HWND h, int start, UINT flags);
void ListView_SetItemState_Func(HWND h, int i, UINT state, UINT mask);
#define ListView_SetItemState(h, i, state, mask) ListView_SetItemState_Func(h, i, state, mask);
UINT ListView_GetItemState(HWND h, int i, UINT mask);
#define ListView_SetCheckState(h, i, check) ListView_SetItemState_Func(h, (int)(i), INDEXTOSTATEIMAGEMASK((check) ? 2u : 1u), LVIS_STATEIMAGEMASK);
#define ListView_GetCheckState(h, i) ((BOOL)((ListView_GetItemState(h, (int)(i), LVIS_STATEIMAGEMASK) >> 12) == 2))
BOOL ListView_SortItems(HWND h, PFNLVCOMPARE compare, LPARAM param);
HIMAGELIST ListView_SetImageList(HWND h, HIMAGELIST list, int type);
DWORD ListView_GetExtendedListViewStyle(HWND h);
void ListView_SetExtendedListViewStyleEx(HWND h, DWORD mask, DWORD style);
#define ListView_SetExtendedListViewStyle(h, style) ListView_SetExtendedListViewStyleEx(h, 0, style)
BOOL ListView_EnsureVisible(HWND h, int i, BOOL partialOK);
BOOL ListView_GetItemRect(HWND h, int i, RECT *r, int code);
HWND ListView_GetEditControl(HWND h);
HWND ListView_EditLabel(HWND h, int i);
BOOL ListView_RedrawItems(HWND h, int first, int last);
int ListView_HitTest(HWND h, LPLVHITTESTINFO info);
COLORREF ListView_GetBkColor(HWND h);
#define ListView_SetUnicodeFormat(h, v)

// ---------- toolbar, rebar, status bar, image list ----------

#define TOOLBARCLASSNAME L"ToolbarWindow32"
#define REBARCLASSNAME   L"ReBarWindow32"
#define STATUSCLASSNAME  L"msctls_statusbar32"
#define HINST_COMMCTRL ((HINSTANCE)-1)
enum { TBSTATE_ENABLED = 4, TBSTYLE_BUTTON = 0, BTNS_BUTTON = 0, TBSTYLE_TOOLTIPS = 0x100, TBSTYLE_WRAPABLE = 0x200, TBSTYLE_FLAT = 0x800,
  CCS_TOP = 1, CCS_NORESIZE = 4, CCS_NOPARENTALIGN = 8, CCS_NODIVIDER = 0x40 };
enum { VIEW_PARENTFOLDER = 8, IDB_VIEW_SMALL_COLOR = 4 };
typedef struct { int iBitmap, idCommand; BYTE fsState, fsStyle; BYTE bReserved[6]; DWORD_PTR dwData; INT_PTR iString; } TBBUTTON;
typedef const TBBUTTON *LPCTBBUTTON;
typedef TBBUTTON *LPTBBUTTON;
typedef struct { DWORD dwSize, dwICC; } INITCOMMONCONTROLSEX;
enum { ICC_BAR_CLASSES = 4, ICC_USEREX_CLASSES = 0x200, ICC_COOL_CLASSES = 0x400 };
inline BOOL InitCommonControlsEx(const INITCOMMONCONTROLSEX *) { return TRUE; }
inline void InitCommonControls() {}
HWND CreateToolbarEx(HWND parent, DWORD style, UINT id, int numBitmaps, HINSTANCE inst, UINT_PTR bmp,
    LPCTBBUTTON buttons, int numButtons, int dx, int dy, int dxBmp, int dyBmp, UINT structSize);
enum { TB_ENABLEBUTTON = WM_USER + 1, TB_BUTTONSTRUCTSIZE = WM_USER + 30, TB_AUTOSIZE = WM_USER + 33, TB_SETIMAGELIST = WM_USER + 48,
  TB_ADDBUTTONS = WM_USER + 68, TB_INSERTBUTTON = WM_USER + 67, TB_GETBUTTONSIZE = WM_USER + 58, TB_GETMAXSIZE = WM_USER + 83, TB_ADDBUTTONSW = TB_ADDBUTTONS };
typedef struct { NMHDR hdr; LPWSTR lpszText; WCHAR szText[80]; HINSTANCE hinst; UINT uFlags; } NMTTDISPINFO, *LPNMTTDISPINFO;
#define TTN_GETDISPINFO ((UINT)-530)

enum { RB_DELETEBAND = WM_USER + 2, RB_GETBARHEIGHT = WM_USER + 27, RB_GETBANDCOUNT = WM_USER + 12, RB_SIZETORECT = WM_USER + 23, RB_SETBANDINFO = WM_USER + 6 };
typedef struct { UINT cbSize, fMask; HIMAGELIST himl; } REBARINFO, *LPREBARINFO;
typedef struct { UINT cbSize, fMask, fStyle; HWND hwndChild; UINT cxMinChild, cyMinChild, cx, cyChild; } REBARBANDINFO, *LPREBARBANDINFO;
enum { RBBIM_STYLE = 1, RBBIM_CHILD = 0x10, RBBIM_CHILDSIZE = 0x20, RBBIM_SIZE = 0x40, RBBS_NOGRIPPER = 0x100, RBS_VARHEIGHT = 0x200, RBS_BANDBORDERS = 0x400 };
#define RBN_HEIGHTCHANGE ((UINT)-831)
enum { RB_INSERTBAND = WM_USER + 1, RB_SETBARINFO = WM_USER + 4, RB_MAXIMIZEBAND = WM_USER + 31 };

enum { SB_SETTEXTW = WM_USER + 11, SB_SETTEXT = SB_SETTEXTW, SB_SETPARTS = WM_USER + 4, SB_SIMPLE = WM_USER + 9 };
HWND CreateStatusWindowW(LONG style, LPCWSTR text, HWND parent, UINT id);
#define CreateStatusWindow CreateStatusWindowW

enum { ILC_MASK = 1, ILC_COLOR32 = 0x20 };
HIMAGELIST ImageList_Create(int cx, int cy, UINT flags, int initial, int grow);
BOOL ImageList_Destroy(HIMAGELIST h);
int ImageList_GetImageCount(HIMAGELIST h);
int ImageList_AddMasked(HIMAGELIST h, HBITMAP b, COLORREF mask);
int ImageList_Add(HIMAGELIST h, HBITMAP b, HBITMAP mask);
int ImageList_ReplaceIcon(HIMAGELIST h, int i, HICON icon);
#define ImageList_AddIcon(h, icon) ImageList_ReplaceIcon(h, -1, icon)
#define ImageList_GetImageInfo(h, i, p) FALSE
HBITMAP LoadBitmap(HINSTANCE inst, LPCWSTR id);
HICON LoadIcon(HINSTANCE inst, LPCWSTR id);
BOOL DestroyIcon(HICON icon);
BOOL DeleteObject(HGDIOBJ obj);

// ---------- menu ----------

enum { MF_STRING = 0, MF_BYCOMMAND = 0, MF_ENABLED = 0, MF_UNCHECKED = 0, MF_GRAYED = 1, MF_CHECKED = 8, MF_POPUP = 0x10,
  MF_BYPOSITION = 0x400, MF_SEPARATOR = 0x800 };
enum { MFT_STRING = 0, MFT_MENUBARBREAK = 0x20, MFT_MENUBREAK = 0x40, MFT_RADIOCHECK = 0x200, MFT_SEPARATOR = 0x800 };
enum { MFS_ENABLED = 0, MFS_DISABLED = 3, MFS_CHECKED = 8 };
enum { MIIM_STATE = 1, MIIM_ID = 2, MIIM_SUBMENU = 4, MIIM_TYPE = 0x10, MIIM_CHECKMARKS = 8, MIIM_DATA = 0x20, MIIM_STRING = 0x40, MIIM_BITMAP = 0x80, MIIM_FTYPE = 0x100 };
enum { TPM_LEFTALIGN = 0, TPM_RIGHTBUTTON = 2, TPM_NONOTIFY = 0x80, TPM_RETURNCMD = 0x100 };
typedef struct { UINT cbSize, fMask, fType, fState, wID; HMENU hSubMenu; HBITMAP hbmpChecked, hbmpUnchecked; ULONG_PTR dwItemData;
  LPWSTR dwTypeData; UINT cch; HBITMAP hbmpItem; } MENUITEMINFOW, MENUITEMINFO, *LPMENUITEMINFO;
typedef const MENUITEMINFOW *LPCMENUITEMINFO;
HMENU LoadMenuW(HINSTANCE inst, LPCWSTR id);
#define LoadMenu LoadMenuW
HMENU CreateMenu();
HMENU CreatePopupMenu();
BOOL DestroyMenu(HMENU m);
HMENU GetMenu(HWND h);
BOOL SetMenu(HWND h, HMENU m);
BOOL DrawMenuBar(HWND h);
HMENU GetSubMenu(HMENU m, int pos);
int GetMenuItemCount(HMENU m);
UINT GetMenuItemID(HMENU m, int pos);
BOOL GetMenuItemInfoW(HMENU m, UINT item, BOOL byPos, MENUITEMINFOW *mi);
BOOL SetMenuItemInfoW(HMENU m, UINT item, BOOL byPos, const MENUITEMINFOW *mi);
BOOL InsertMenuItemW(HMENU m, UINT item, BOOL byPos, const MENUITEMINFOW *mi);
#define GetMenuItemInfo GetMenuItemInfoW
#define SetMenuItemInfo SetMenuItemInfoW
#define InsertMenuItem InsertMenuItemW
BOOL AppendMenuW(HMENU m, UINT flags, UINT_PTR id, LPCWSTR s);
#define AppendMenu AppendMenuW
BOOL InsertMenuW(HMENU m, UINT pos, UINT flags, UINT_PTR id, LPCWSTR s);
#define InsertMenu InsertMenuW
UINT GetMenuState(HMENU m, UINT item, UINT flags);
BOOL RemoveMenu(HMENU m, UINT item, UINT flags);
BOOL DeleteMenu(HMENU m, UINT item, UINT flags);
DWORD CheckMenuItem(HMENU m, UINT item, UINT flags);
BOOL EnableMenuItem(HMENU m, UINT item, UINT flags);
BOOL CheckMenuRadioItem(HMENU m, UINT first, UINT last, UINT check, UINT flags);
BOOL SetMenuDefaultItem(HMENU m, UINT item, UINT byPos);
int TrackPopupMenuEx(HMENU m, UINT flags, int x, int y, HWND h, void *params);
inline int TrackPopupMenu(HMENU m, UINT flags, int x, int y, int, HWND h, const RECT *) { return TrackPopupMenuEx(m, flags, x, y, h, NULL); }

// ---------- property sheet ----------

typedef struct _PROPSHEETPAGEW { DWORD dwSize, dwFlags; HINSTANCE hInstance; LPCWSTR pszTemplate; LPCWSTR pszIcon, pszTitle; DLGPROC pfnDlgProc; LPARAM lParam; } PROPSHEETPAGEW, PROPSHEETPAGE, *LPPROPSHEETPAGE;
typedef const PROPSHEETPAGEW *LPCPROPSHEETPAGEW;
typedef struct { DWORD dwSize, dwFlags; HWND hwndParent; HINSTANCE hInstance; LPCWSTR pszIcon, pszCaption; UINT nPages, nStartPage; const PROPSHEETPAGEW *ppsp; void *pfnCallback; } PROPSHEETHEADERW, PROPSHEETHEADER;
typedef struct { NMHDR hdr; LPARAM lParam; } PSHNOTIFY, *LPPSHNOTIFY;
enum { PSP_USETITLE = 8, PSP_HASHELP = 0x20, PSH_PROPSHEETPAGE = 8 };
#define PSN_SETACTIVE  ((UINT)-200)
#define PSN_KILLACTIVE ((UINT)-201)
#define PSN_APPLY      ((UINT)-202)
#define PSN_RESET      ((UINT)-203)
#define PSN_HELP       ((UINT)-205)
enum { PSNRET_NOERROR = 0, PSNRET_INVALID = 1, PSNRET_INVALID_NOCHANGEPAGE = 2 };
INT_PTR PropertySheetW(const PROPSHEETHEADERW *header);
#define PropertySheet PropertySheetW
BOOL PropSheet_Changed(HWND sheet, HWND page);
BOOL PropSheet_UnChanged(HWND sheet, HWND page);

// ---------- virtual keys ----------

enum
{
  VK_BACK = 0x08, VK_TAB = 0x09, VK_RETURN = 0x0D, VK_SHIFT = 0x10, VK_CONTROL = 0x11, VK_MENU = 0x12, VK_ESCAPE = 0x1B, VK_SPACE = 0x20,
  VK_PRIOR = 0x21, VK_NEXT = 0x22, VK_END = 0x23, VK_HOME = 0x24, VK_LEFT = 0x25, VK_UP = 0x26, VK_RIGHT = 0x27, VK_DOWN = 0x28,
  VK_INSERT = 0x2D, VK_DELETE = 0x2E, VK_APPS = 0x5D, VK_MULTIPLY = 0x6A, VK_ADD = 0x6B, VK_SEPARATOR = 0x6C, VK_SUBTRACT = 0x6D, VK_DECIMAL = 0x6E, VK_DIVIDE = 0x6F,
  VK_F1 = 0x70, VK_F2, VK_F3, VK_F4, VK_F5, VK_F6, VK_F7, VK_F8, VK_F9, VK_F10, VK_F11, VK_F12,
  VK_LCONTROL = 0xA2, VK_RCONTROL = 0xA3, VK_OEM_1 = 0xBA, VK_OEM_PLUS = 0xBB, VK_OEM_COMMA = 0xBC, VK_OEM_MINUS = 0xBD, VK_OEM_PERIOD = 0xBE,
  VK_OEM_2 = 0xBF, VK_OEM_3 = 0xC0, VK_OEM_5 = 0xDC
};

// ---------- registry: stored in ~/.config/7-Zip/7-Zip.reg ----------

typedef DWORD REGSAM;
typedef void *LPSECURITY_ATTRIBUTES;
#define HKEY_CURRENT_USER  ((HKEY)(ULONG_PTR)0x80000001u)
#define HKEY_LOCAL_MACHINE ((HKEY)(ULONG_PTR)0x80000002u)
#define HKEY_CLASSES_ROOT  ((HKEY)(ULONG_PTR)0x80000000u)
#define REG_NONE 0
#define REG_OPTION_NON_VOLATILE 0
#define KEY_ALL_ACCESS 0xF003F
#define KEY_READ 0x20019
#define ERROR_SUCCESS 0
#define ERROR_MORE_DATA 234
#define ERROR_NO_MORE_ITEMS 259
#define ERROR_UNSUPPORTED_TYPE 1630
#define ERROR_CANCELLED 1223
enum { REG_SZ = 1, REG_EXPAND_SZ = 2, REG_BINARY = 3, REG_DWORD = 4, REG_MULTI_SZ = 7, REG_QWORD = 11 };
LONG RegCreateKeyExW(HKEY parent, LPCWSTR name, DWORD, LPWSTR, DWORD, REGSAM, LPSECURITY_ATTRIBUTES, HKEY *res, LPDWORD disposition);
LONG RegOpenKeyExW(HKEY parent, LPCWSTR name, DWORD, REGSAM, HKEY *res);
LONG RegCloseKey(HKEY key);
LONG RegDeleteKeyW(HKEY key, LPCWSTR name);
LONG RegDeleteValueW(HKEY key, LPCWSTR name);
LONG RegSetValueExW(HKEY key, LPCWSTR name, DWORD, DWORD type, const BYTE *data, DWORD size);
LONG RegQueryValueExW(HKEY key, LPCWSTR name, LPDWORD, LPDWORD type, LPBYTE data, LPDWORD size);
LONG RegEnumKeyExW(HKEY key, DWORD index, LPWSTR name, LPDWORD nameSize, LPDWORD, LPWSTR, LPDWORD, FILETIME *);
#define RegCreateKeyEx RegCreateKeyExW
#define RegOpenKeyEx RegOpenKeyExW
#define RegDeleteKey RegDeleteKeyW
#define RegDeleteValue RegDeleteValueW
#define RegSetValueEx RegSetValueExW
#define RegQueryValueEx RegQueryValueExW
#define RegEnumKeyEx RegEnumKeyExW

// ---------- misc ----------

inline int lstrlen(LPCWSTR s) { return (int)wcslen(s); }
inline int lstrlenW(LPCWSTR s) { return (int)wcslen(s); }
inline LPWSTR lstrcat(LPWSTR d, LPCWSTR s) { return wcscat(d, s); }
#define ERROR_INVALID_DATA EILSEQ
#define ERROR_INVALID_NAME EINVAL
#define INVALID_FILE_ATTRIBUTES ((DWORD)0xFFFFFFFF)
#define INVALID_HANDLE_VALUE ((HANDLE)(LONG_PTR)-1)
#ifndef INFINITE
#define INFINITE 0xFFFFFFFF
#endif
void ShellExecute(HWND h, LPCWSTR verb, LPCWSTR file, LPCWSTR params, LPCWSTR dir, int show);
void *CoTaskMemAlloc(size_t size);
void CoTaskMemFree(void *p);

int LoadStringW(HINSTANCE inst, UINT id, LPWSTR buf, int maxCount);
#define PRIMARYLANGID(l) ((WORD)(l) & 0x3ff)
#define SUBLANGID(l) ((WORD)(l) >> 10)
#define MAKELANGID(p, s) ((LANGID)((((WORD)(s)) << 10) | (WORD)(p)))

#define IN
inline HMENU GetSystemMenu(HWND, BOOL) { return NULL; }
#define KEY_WRITE 0x20006
LANGID GetUserDefaultLangID();
LANGID GetSystemDefaultLangID();
typedef struct { HBITMAP hbmImage, hbmMask; int Unused1, Unused2; RECT rcImage; } IMAGEINFO;
int ImageList_ReplaceIcon(HIMAGELIST h, int i, HICON icon);
BOOL CloseHandle(HANDLE h);
BOOL ImageList_Remove(HIMAGELIST h, int i);
#define ImageList_RemoveAll(h) ImageList_Remove(h, -1)
inline HICON ImageList_ExtractIcon(HINSTANCE, HIMAGELIST, int) { return NULL; }
inline HICON ImageList_GetIcon(HIMAGELIST, int, UINT) { return NULL; }
BOOL ImageList_GetIconSize(HIMAGELIST h, int *cx, int *cy);
inline BOOL ImageList_SetIconSize(HIMAGELIST, int, int) { return FALSE; }
#undef ImageList_GetImageInfo
inline BOOL ImageList_GetImageInfo(HIMAGELIST, int, IMAGEINFO *) { return FALSE; }
typedef struct
{
  LONG lfHeight, lfWidth, lfWeight;
  BYTE lfCharSet, lfOutPrecision, lfClipPrecision, lfQuality, lfPitchAndFamily;
  WCHAR lfFaceName[32];
} LOGFONTW, LOGFONT;
enum { FW_DONTCARE = 0, DEFAULT_CHARSET = 1, OUT_DEFAULT_PRECIS = 0, CLIP_DEFAULT_PRECIS = 0, DEFAULT_QUALITY = 0, FIXED_PITCH = 1 };
HFONT CreateFontIndirect(const LOGFONT *f);

extern HINSTANCE g_hInstance;
void Sleep(DWORD milliseconds);
BOOL GetCursorPos(LPPOINT p);
BOOL GetUserNameW(LPWSTR s, LPDWORD size);
DWORD ExpandEnvironmentStringsW(LPCWSTR src, LPWSTR dest, DWORD size);
UINT ExtractIconExW(LPCWSTR path, int index, HICON *largeIcon, HICON *smallIcon, UINT num);
enum { DM_SETDEFID = WM_USER + 1, BM_SETSTYLE = 0xF4, ICON_SMALL = 0, ICON_BIG = 1, LVKF_ALT = 1, LVKF_CONTROL = 2, LVKF_SHIFT = 4 };

// ---------- shell: only declarations that are required by the shared code ----------

struct ITEMIDLIST__;
typedef ITEMIDLIST__ *LPITEMIDLIST;
typedef const ITEMIDLIST__ *LPCITEMIDLIST;
struct BROWSEINFOW;
typedef BROWSEINFOW *LPBROWSEINFO;
typedef struct { DWORD x, y; } POINTL;

struct IBindCtx: public IUnknown {};
struct IDataObject: public IUnknown {};
typedef IDataObject *LPDATAOBJECT;
struct IDropTarget: public IUnknown {};
struct IShellFolder: public IUnknown {};
enum { CSIDL_PERSONAL = 5, CSIDL_DRIVES = 0x11, CSIDL_NETWORK = 0x12 };
#define GetVersion() ((DWORD)10)

static const GUID IID_IShellExtInit = { 0x000214E8, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
struct IShellExtInit: public IUnknown
{
  STDMETHOD(Initialize)(LPCITEMIDLIST pidlFolder, LPDATAOBJECT dataObject, HKEY hkeyProgID) = 0;
};

typedef struct
{
  DWORD cbSize;
  DWORD fMask;
  HWND hwnd;
  LPCSTR lpVerb;
  LPCSTR lpParameters;
  LPCSTR lpDirectory;
  int nShow;
  DWORD dwHotKey;
  HANDLE hIcon;
} CMINVOKECOMMANDINFO, *LPCMINVOKECOMMANDINFO;

enum { CMF_NORMAL = 0, CMF_DEFAULTONLY = 1, CMF_VERBSONLY = 2, CMF_EXPLORE = 4, CMF_EXTENDEDVERBS = 0x100 };
#define CMF_EXTENDEDVERBS 0x100
enum { GCS_VERBA = 0, GCS_HELPTEXTA = 1, GCS_VALIDATEA = 2, GCS_VERBW = 4, GCS_HELPTEXTW = 5, GCS_VALIDATEW = 6, GCS_UNICODE = 4 };
#define GUID_NULL GUID()

static const GUID IID_IContextMenu = { 0x000214E4, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
struct IContextMenu: public IUnknown
{
  STDMETHOD(QueryContextMenu)(HMENU hmenu, UINT indexMenu, UINT idCmdFirst, UINT idCmdLast, UINT uFlags) = 0;
  STDMETHOD(InvokeCommand)(LPCMINVOKECOMMANDINFO lpici) = 0;
  STDMETHOD(GetCommandString)(UINT_PTR idCmd, UINT uType, UINT *pwReserved, LPSTR pszName, UINT cchMax) = 0;
};

typedef enum { TBPF_NOPROGRESS = 0, TBPF_INDETERMINATE = 1, TBPF_NORMAL = 2, TBPF_ERROR = 4, TBPF_PAUSED = 8 } TBPFLAG;
#define __ITaskbarList3_INTERFACE_DEFINED__
struct ITaskbarList3: public IUnknown
{
  STDMETHOD(HrInit)() = 0;
  STDMETHOD(SetProgressValue)(HWND hwnd, ULONGLONG completed, ULONGLONG total) = 0;
  STDMETHOD(SetProgressState)(HWND hwnd, TBPFLAG flags) = 0;
};
// it shows progress in the dock (Ubuntu Dock, KDE Plasma) with com.canonical.Unity.LauncherEntry
ITaskbarList3 *Qw_CreateTaskbarList();

// ---------- shell icons ----------

typedef struct { HICON hIcon; int iIcon; DWORD dwAttributes; } SHFILEINFOW, SHFILEINFO;
enum { SHGFI_ICON = 0x100, SHGFI_SYSICONINDEX = 0x4000, SHGFI_LARGEICON = 0, SHGFI_SMALLICON = 1, SHGFI_SHELLICONSIZE = 4, SHGFI_PIDL = 8, SHGFI_USEFILEATTRIBUTES = 0x10 };
DWORD_PTR SHGetFileInfoW(LPCWSTR path, DWORD attrib, SHFILEINFOW *info, UINT size, UINT flags);
#define SHGetFileInfo SHGetFileInfoW
HRESULT SHGetSpecialFolderLocation(HWND h, int csidl, LPITEMIDLIST *pidl);
enum { SHCNE_ASSOCCHANGED = 0x08000000, SHCNF_IDLIST = 0 };
void SHChangeNotify(LONG id, UINT flags, LPCVOID p1, LPCVOID p2);

HRESULT RegisterDragDrop(HWND h, IDropTarget *target);
HRESULT RevokeDragDrop(HWND h);

// ---------- additions that exist only in the Linux version ----------

#include "../Common/MyString.h"

// command line arguments without the name of program
void Qw_GetCommandArgs(UStringVector &args);
int Qw_RunMessageLoop();
// calls func(param) in the GUI thread and waits for the result
void Qw_CallInGuiThread(void (*func)(void *), void *param);
/* It's called from the GUI thread, when that thread waits for another thread.
   It processes only the calls that were forwarded from another threads. */
void Qw_ProcessCallsFromThreads(unsigned waitMilliseconds);
void Qw_SetBackgroundPriority(bool background);
void Qw_GetDocumentsPath(UString &path);
// opens a file, folder or URL with the default application of the desktop
bool Qw_OpenWithDesktop(const wchar_t *path);
// asks user, and moves files to the trash of the desktop
void Qw_MoveToTrash_Ask(HWND parent, const UStringVector &paths);
// menu with items of desktop: "Open", "Open with", "Properties"
HRESULT Qw_CreateShellContextMenu(HWND parent, const UStringVector &paths, IContextMenu **menu);

#endif
