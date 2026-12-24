#!/usr/bin/env python3
"""Converts the original 7-Zip resource scripts (.rc) to a C++ table.

The dialogs keep the exact dialog units, control order, styles and texts of
the Windows version, because everything is read from the same .rc files.

usage: rc2cpp.py <CPP dir> <output.cpp>
"""
import re, subprocess, sys, os

root, out = sys.argv[1], sys.argv[2]
here = os.path.dirname(os.path.abspath(__file__))
rcinc = os.path.join(here, '..', 'rcinc')
files = ['7zip/UI/FileManager/resource.rc', '7zip/UI/GUI/resource.rc']

TOK = re.compile(r'L?"(?:[^"]|"")*"|[A-Za-z_]\w*|0[xX][0-9a-fA-F]+|\d+|<<|>>|[-+*/|(),{}~&:.]')
CTRL = {'LTEXT', 'RTEXT', 'CTEXT', 'PUSHBUTTON', 'DEFPUSHBUTTON', 'EDITTEXT',
        'COMBOBOX', 'GROUPBOX', 'ICON', 'CONTROL'}

dialogs, strings, menus = {}, {}, {}

def cstr(t):
    if t.startswith('L'):
        t = t[1:]
    return 'L"' + t[1:-1].replace('""', '\\"') + '"'

def split_args(toks):
    args, cur, depth = [], [], 0
    for t in toks:
        if t == '(':
            depth += 1
        if t == ')':
            depth -= 1
        if t == ',' and depth == 0:
            args.append(cur); cur = []
        else:
            cur.append(t)
    args.append(cur)
    return args

def expr(a):
    return ' '.join(a) if a else '0'

def is_open(t): return t in ('BEGIN', '{')
def is_close(t): return t in ('END', '}')

def parse_dialog(toks, i, did):
    # header: x, y, xs, ys STYLE ... FONT 8, "..." CAPTION "..."
    j = i
    while not is_open(toks[j]):
        j += 1
    head = toks[i:j]
    k = 0
    while k < len(head) and head[k] not in ('STYLE', 'FONT', 'CAPTION', 'LANGUAGE'):
        k += 1
    pos = split_args(head[:k])
    style, caption = ['0'], 'L""'
    m = k
    while m < len(head):
        if head[m] == 'STYLE':
            n = m + 1
            while n < len(head) and head[n] not in ('FONT', 'CAPTION', 'STYLE'):
                n += 1
            style = head[m+1:n]; m = n
        elif head[m] == 'CAPTION':
            caption = cstr(head[m+1]); m += 2
        else:
            m += 1
    items, j = [], j + 1
    while not is_close(toks[j]):
        kw = toks[j]
        assert kw in CTRL, (did, kw, toks[j:j+10])
        n = j + 1
        while not (toks[n] in CTRL and toks[n-1] not in ('|', ',')) and not is_close(toks[n]):
            n += 1
        args = split_args(toks[j+1:n])
        text, cls, st = 'L""', None, ['0']
        if kw == 'CONTROL':
            text = cstr(args[0][0]) if args[0][0][-1] == '"' else 'L""'
            idc, clsname, st = args[1], args[2][0], args[3]
            cls = cstr(clsname)
            rect = args[4:8]
        elif kw in ('EDITTEXT', 'COMBOBOX'):
            idc, rect, st = args[0], args[1:5], (args[5] if len(args) > 5 else ['0'])
            cls = 'L"Edit"' if kw == 'EDITTEXT' else 'L"ComboBox"'
            if kw == 'EDITTEXT':
                st = st + ['|', 'WS_TABSTOP', '|', 'WS_BORDER']
        else:
            text = cstr(args[0][0]) if args[0][0][-1] == '"' else 'L""'
            idc, rect = args[1], args[2:6]
            st = args[6] if len(args) > 6 else ['0']
            cls = {'GROUPBOX': 'L"Button"', 'PUSHBUTTON': 'L"Button"',
                   'DEFPUSHBUTTON': 'L"Button"'}.get(kw, 'L"Static"')
            extra = {'LTEXT': 'SS_LEFT', 'RTEXT': 'SS_RIGHT', 'CTEXT': 'SS_CENTER',
                     'ICON': 'SS_ICON', 'GROUPBOX': 'BS_GROUPBOX',
                     'PUSHBUTTON': 'BS_PUSHBUTTON | WS_TABSTOP',
                     'DEFPUSHBUTTON': 'BS_DEFPUSHBUTTON | WS_TABSTOP'}[kw]
            st = st + ['|', extra]
        e = lambda a: '(short)(' + expr(a) + ')'
        items.append('  { %s, %s, (int)(%s), %s, %s, %s, %s, (UINT)(%s) },' % (
            cls, text, expr(idc), e(rect[0]), e(rect[1]), e(rect[2]), e(rect[3]), expr(st)))
        j = n
    dialogs[did] = (caption, expr(pos[2]), expr(pos[3]), expr(style), items)
    return j + 1

def parse_menu(toks, i, rows, level):
    while not is_close(toks[i]):
        kw = toks[i]
        n = i + 1
        stop = ('MENUITEM', 'POPUP', 'BEGIN', 'END', '{', '}')
        while toks[n] not in stop:
            n += 1
        args = split_args(toks[i+1:n])
        text = cstr(args[0][0])
        mid = expr(args[1]) if len(args) > 1 else '0'
        flags = ' | '.join(expr(a) for a in args[2:]) or '0'
        popup = kw == 'POPUP'
        rows.append('  { %d, %s, %s, (int)(%s), (UINT)(%s) },' % (
            level, 'true' if popup else 'false', text, mid, flags))
        i = n
        if popup:
            i = parse_menu(toks, n + 1, rows, level + 1)
    return i + 1

for f in files:
    p = os.path.join(root, f)
    txt = subprocess.run(['cpp', '-P', '-nostdinc', '-undef', '-DRC_INVOKED', '-I', rcinc,
                          '-I', os.path.dirname(p), p], check=True, capture_output=True, text=True).stdout
    toks = TOK.findall(txt)
    i = 0
    while i < len(toks):
        if toks[i] == 'DIALOG':
            i = parse_dialog(toks, i + 1, toks[i-1])
        elif toks[i] == 'STRINGTABLE':
            while not is_open(toks[i]):
                i += 1
            i += 1
            while not is_close(toks[i]):
                strings[toks[i]] = cstr(toks[i+1]); i += 2
            i += 1
        elif toks[i] == 'MENUEX':
            rows = []
            mid = toks[i-1]
            while not is_open(toks[i]):
                i += 1
            i = parse_menu(toks, i + 1, rows, 0)
            menus[mid] = rows
        elif toks[i] == 'VERSIONINFO' or toks[i] == 'ACCELERATORS':
            depth = 0
            while True:
                if is_open(toks[i]): depth += 1
                if is_close(toks[i]):
                    depth -= 1
                    if depth == 0: break
                i += 1
            i += 1
        else:
            i += 1

with open(out, 'w') as o:
    o.write('// Generated by CPP/Qt/tools/rc2cpp.py from the original .rc files. Do not edit.\n\n'
            '#include "../Common/Common.h"\n#include "Resources.h"\n\n')
    for d, (cap, xs, ys, st, items) in dialogs.items():
        o.write('static const CQwDlgItem k_Items_%s[] =\n{\n%s\n  { NULL, NULL, 0, 0, 0, 0, 0, 0 }\n};\n\n' % (d, '\n'.join(items)))
    o.write('const CQwDlgTemplate g_QwDialogs[] =\n{\n')
    for d, (cap, xs, ys, st, items) in dialogs.items():
        o.write('  { %s, %s, (short)(%s), (short)(%s), (UINT)(%s), k_Items_%s },\n' % (d, cap, xs, ys, st, d))
    o.write('  { 0, NULL, 0, 0, 0, NULL }\n};\n\n')
    for m, rows in menus.items():
        o.write('const CQwMenuRow g_QwMainMenu[] =\n{\n%s\n  { -1, false, NULL, 0, 0 }\n};\n\n' % '\n'.join(rows))
    o.write('const CQwString g_QwStrings[] =\n{\n')
    for k, v in strings.items():
        o.write('  { %s, %s },\n' % (k, v))
    o.write('  { 0, NULL }\n};\n')
print(len(dialogs), 'dialogs,', len(strings), 'strings,', {k: len(v) for k, v in menus.items()})
