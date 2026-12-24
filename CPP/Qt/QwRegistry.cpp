// QwRegistry.cpp : registry functions. The settings are stored in text file

/*
The file: ~/.config/7-Zip/7-Zip.reg
The format is similar to format of .reg files in Windows, but it's UTF-8:

[HKEY_CURRENT_USER\Software\7-Zip\FM]
"FolderShortcuts"=hex:00,01
"ShowDots"=dword:00000001
"Editor"="/usr/bin/gedit"

Some processes (7zFM, 7zG) can work with that file at same time. So:
  - each reading function checks that the file was not changed by another process,
  - each writing function locks the lock file, reads the file, changes data and replaces the file.
*/

#include <QtCore/QByteArray>
#include <QtCore/QFile>
#include <QtCore/QList>
#include <QtCore/QMap>
#include <QtCore/QString>

#include <mutex>

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

#include "QwImpl.h"

struct HKEY__
{
  QString Path; // without separator at the end
};

namespace {

struct CValue
{
  QString Name;
  DWORD Type;
  QByteArray Data; // strings are stored as wchar_t with zero at the end
};

struct CKeyItem
{
  QString Name; // full path
  QList<CValue> Values;

  int Find(const QString &name) const
  {
    for (int i = 0; i < Values.size(); i++)
      if (Values[i].Name.compare(name, Qt::CaseInsensitive) == 0)
        return i;
    return -1;
  }
};

class CDatabase
{
  QByteArray FilePath;
  struct stat St;
  bool WasRead;

  void Parse(const QByteArray &data);
  QByteArray Print() const;
public:
  std::mutex Mutex;
  QMap<QString, CKeyItem> Keys; // the key is Name in lower case

  CDatabase(): WasRead(false) { memset(&St, 0, sizeof(St)); }
  const QByteArray &GetFilePath();
  void Read();
  LONG Write();
};

CDatabase g_Db;

const QByteArray &CDatabase::GetFilePath()
{
  if (FilePath.isEmpty())
  {
    QByteArray dir = qgetenv("XDG_CONFIG_HOME");
    if (!dir.startsWith('/'))
      dir = qgetenv("HOME") + "/.config";
    mkdir(dir.constData(), 0700);
    dir += "/7-Zip";
    mkdir(dir.constData(), 0700);
    FilePath = dir + "/7-Zip.reg";
  }
  return FilePath;
}

QByteArray EscapeStr(const QString &s)
{
  QByteArray r ("\"");
  for (const char c : s.toUtf8())
    switch (c)
    {
      case '\\': r += "\\\\"; break;
      case '"':  r += "\\\""; break;
      case '\n': r += "\\n"; break;
      case '\r': r += "\\r"; break;
      default: r += c;
    }
  return r + '"';
}

// pos : position of first quote
bool ParseStr(const QByteArray &line, int &pos, QString &res)
{
  if (pos >= line.size() || line[pos] != '"')
    return false;
  QByteArray r;
  for (pos++; pos < line.size(); pos++)
  {
    char c = line[pos];
    if (c == '"')
    {
      pos++;
      res = QString::fromUtf8(r);
      return true;
    }
    if (c == '\\')
    {
      if (++pos >= line.size())
        return false;
      c = line[pos];
      if (c == 'n') c = '\n';
      else if (c == 'r') c = '\r';
    }
    r += c;
  }
  return false;
}

QByteArray StrToData(const QString &s)
{
  const std::wstring w = s.toStdWString();
  return QByteArray((const char *)w.c_str(), (int)((w.size() + 1) * sizeof(wchar_t)));
}

QString DataToStr(const QByteArray &data)
{
  QString s = QString::fromWCharArray((const wchar_t *)(const void *)data.constData(), data.size() / (int)sizeof(wchar_t));
  const int pos = s.indexOf(QChar(0));
  if (pos >= 0)
    s.truncate(pos);
  return s;
}

void CDatabase::Parse(const QByteArray &data)
{
  Keys.clear();
  CKeyItem *key = NULL;
  for (QByteArray line : data.split('\n'))
  {
    line = line.trimmed();
    if (line.startsWith('[') && line.endsWith(']'))
    {
      const QString name = QString::fromUtf8(line.mid(1, line.size() - 2));
      key = &Keys[name.toLower()];
      key->Name = name;
      continue;
    }
    if (!key)
      continue;
    CValue v;
    int pos = 0;
    if (line.startsWith('@'))
      pos = 1;
    else if (!ParseStr(line, pos, v.Name))
      continue;
    if (pos >= line.size() || line[pos] != '=')
      continue;
    pos++;
    const QByteArray t = line.mid(pos);
    if (t.startsWith('"'))
    {
      QString s;
      if (!ParseStr(line, pos, s))
        continue;
      v.Type = REG_SZ;
      v.Data = StrToData(s);
    }
    else if (t.startsWith("dword:"))
    {
      v.Type = REG_DWORD;
      const UInt32 val = t.mid(6).toUInt(NULL, 16);
      v.Data = QByteArray((const char *)&val, 4);
    }
    else if (t.startsWith("hex"))
    {
      v.Type = REG_BINARY;
      const int colon = t.indexOf(':');
      if (colon < 0)
        continue;
      if (t[3] == '(')
        v.Type = t.mid(4, colon - 5).toUInt(NULL, 16);
      v.Data = QByteArray::fromHex(t.mid(colon + 1));
    }
    else
      continue;
    const int index = key->Find(v.Name);
    if (index >= 0)
      key->Values[index] = v;
    else
      key->Values.append(v);
  }
}

QByteArray CDatabase::Print() const
{
  QByteArray s ("7-Zip Registry File\n");
  for (const CKeyItem &key : Keys)
  {
    s += "\n[" + key.Name.toUtf8() + "]\n";
    for (const CValue &v : key.Values)
    {
      s += v.Name.isEmpty() ? QByteArray("@") : EscapeStr(v.Name);
      s += '=';
      if (v.Type == REG_SZ)
        s += EscapeStr(DataToStr(v.Data));
      else if (v.Type == REG_DWORD && v.Data.size() == 4)
      {
        UInt32 val;
        memcpy(&val, v.Data.constData(), 4);
        s += "dword:" + QByteArray::number(val, 16).rightJustified(8, '0');
      }
      else
      {
        s += "hex";
        if (v.Type != REG_BINARY)
          s += '(' + QByteArray::number((uint)v.Type, 16) + ')';
        s += ':';
        if (!v.Data.isEmpty())
          s += v.Data.toHex(',');
      }
      s += '\n';
    }
  }
  return s;
}

void CDatabase::Read()
{
  struct stat st;
  memset(&st, 0, sizeof(st));
  const int fd = open(GetFilePath().constData(), O_RDONLY | O_CLOEXEC);
  if (fd < 0 || fstat(fd, &st) != 0)
  {
    if (fd >= 0)
      close(fd);
    if (errno == ENOENT || !WasRead)
      Keys.clear();
    memset(&St, 0, sizeof(St));
    WasRead = true;
    return;
  }
  // the file is replaced for each change. So it has new inode or new time
  if (!WasRead
      || st.st_ino != St.st_ino
      || st.st_size != St.st_size
      || st.st_mtim.tv_sec != St.st_mtim.tv_sec
      || st.st_mtim.tv_nsec != St.st_mtim.tv_nsec)
  {
    QFile f;
    if (f.open(fd, QIODevice::ReadOnly))
      Parse(f.readAll());
    St = st;
    WasRead = true;
  }
  close(fd);
}

LONG CDatabase::Write()
{
  const QByteArray data = Print();
  const QByteArray temp = GetFilePath() + ".tmp";
  const int fd = open(temp.constData(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
  if (fd < 0)
    return errno;
  LONG res = 0;
  int pos = 0;
  while (pos < data.size())
  {
    const ssize_t num = write(fd, data.constData() + pos, (size_t)(data.size() - pos));
    if (num <= 0)
    {
      if (num < 0 && errno == EINTR)
        continue;
      res = num < 0 ? errno : EIO;
      break;
    }
    pos += (int)num;
  }
  struct stat st;
  if (res == 0 && fstat(fd, &st) != 0)
    res = errno;
  if (close(fd) != 0 && res == 0)
    res = errno;
  if (res == 0 && rename(temp.constData(), GetFilePath().constData()) != 0)
    res = errno;
  if (res != 0)
  {
    unlink(temp.constData());
    WasRead = false; // we must read old data again
    return res;
  }
  St = st;
  return 0;
}

class CReadLock
{
  std::lock_guard<std::mutex> Guard;
public:
  CReadLock(): Guard(g_Db.Mutex) { g_Db.Read(); }
};

class CWriteLock
{
  std::lock_guard<std::mutex> Guard;
  int Fd;
public:
  CWriteLock(): Guard(g_Db.Mutex)
  {
    Fd = open((g_Db.GetFilePath() + ".lock").constData(), O_RDWR | O_CREAT | O_CLOEXEC, 0600);
    if (Fd >= 0)
      while (flock(Fd, LOCK_EX) != 0 && errno == EINTR);
    g_Db.Read();
  }
  ~CWriteLock()
  {
    if (Fd >= 0)
      close(Fd);
  }
};

QString GetPath(HKEY parent, LPCWSTR name)
{
  QString s;
  if (parent == HKEY_CURRENT_USER)
    s = QStringLiteral("HKEY_CURRENT_USER");
  else if (parent == HKEY_LOCAL_MACHINE)
    s = QStringLiteral("HKEY_LOCAL_MACHINE");
  else if (parent == HKEY_CLASSES_ROOT)
    s = QStringLiteral("HKEY_CLASSES_ROOT");
  else if (parent)
    s = parent->Path;
  QString n = Qw_Str(name);
  while (n.endsWith('\\'))
    n.chop(1);
  if (!n.isEmpty())
    s += '\\' + n;
  return s;
}

inline bool IsRootKey(HKEY key)
{
  return key == HKEY_CURRENT_USER || key == HKEY_LOCAL_MACHINE || key == HKEY_CLASSES_ROOT;
}

inline bool IsUserPath(const QString &path)
{
  return path.startsWith(QLatin1String("HKEY_CURRENT_USER"));
}

}


LONG RegCreateKeyExW(HKEY parent, LPCWSTR name, DWORD, LPWSTR, DWORD, REGSAM, LPSECURITY_ATTRIBUTES, HKEY *res, LPDWORD disposition)
{
  *res = NULL;
  const QString path = GetPath(parent, name);
  if (!IsUserPath(path))
    return EACCES;
  bool exists;
  {
    CReadLock lock;
    exists = g_Db.Keys.contains(path.toLower());
  }
  if (!exists)
  {
    CWriteLock lock;
    for (int pos = 0; pos >= 0;)
    {
      pos = path.indexOf('\\', pos + 1);
      if (pos >= 0 && !path.left(pos).contains('\\'))
        continue; // it's root key
      const QString s = (pos < 0 ? path : path.left(pos));
      CKeyItem &key = g_Db.Keys[s.toLower()];
      if (key.Name.isEmpty())
        key.Name = s;
    }
    const LONG r = g_Db.Write();
    if (r != 0)
      return r;
  }
  if (disposition)
    *disposition = exists ? 2 : 1;
  *res = new HKEY__ { path };
  return 0;
}

LONG RegOpenKeyExW(HKEY parent, LPCWSTR name, DWORD, REGSAM, HKEY *res)
{
  *res = NULL;
  const QString path = GetPath(parent, name);
  {
    CReadLock lock;
    if (!g_Db.Keys.contains(path.toLower()))
      return ENOENT;
  }
  *res = new HKEY__ { path };
  return 0;
}

LONG RegCloseKey(HKEY key)
{
  if (!IsRootKey(key))
    delete key;
  return 0;
}

LONG RegDeleteKeyW(HKEY key, LPCWSTR name)
{
  const QString path = GetPath(key, name).toLower();
  CWriteLock lock;
  if (g_Db.Keys.remove(path) == 0)
    return ENOENT;
  const QString prefix = path + '\\';
  for (auto it = g_Db.Keys.lowerBound(prefix); it != g_Db.Keys.end() && it.key().startsWith(prefix);)
    it = g_Db.Keys.erase(it);
  return g_Db.Write();
}

LONG RegDeleteValueW(HKEY key, LPCWSTR name)
{
  CWriteLock lock;
  const auto it = g_Db.Keys.find(GetPath(key, NULL).toLower());
  if (it == g_Db.Keys.end())
    return ENOENT;
  const int index = it->Find(Qw_Str(name));
  if (index < 0)
    return ENOENT;
  it->Values.removeAt(index);
  return g_Db.Write();
}

LONG RegSetValueExW(HKEY key, LPCWSTR name, DWORD, DWORD type, const BYTE *data, DWORD size)
{
  CValue v;
  v.Name = Qw_Str(name);
  v.Type = type;
  v.Data = QByteArray((const char *)data, (int)size);
  const QString path = GetPath(key, NULL);
  if (!IsUserPath(path))
    return EACCES;

  const auto isSame = [&](const CKeyItem &k)
  {
    const int index = k.Find(v.Name);
    return index >= 0 && k.Values[index].Type == type && k.Values[index].Data == v.Data;
  };
  {
    // most of the values are not changed usually
    CReadLock lock;
    const auto it = g_Db.Keys.constFind(path.toLower());
    if (it != g_Db.Keys.constEnd() && isSame(*it))
      return 0;
  }
  CWriteLock lock;
  CKeyItem &k = g_Db.Keys[path.toLower()];
  if (k.Name.isEmpty())
    k.Name = path;
  const int index = k.Find(v.Name);
  if (index >= 0)
    k.Values[index] = v;
  else
    k.Values.append(v);
  return g_Db.Write();
}

LONG RegQueryValueExW(HKEY key, LPCWSTR name, LPDWORD, LPDWORD type, LPBYTE data, LPDWORD size)
{
  CReadLock lock;
  const auto it = g_Db.Keys.constFind(GetPath(key, NULL).toLower());
  if (it == g_Db.Keys.constEnd())
    return ENOENT;
  const int index = it->Find(Qw_Str(name));
  if (index < 0)
    return ENOENT;
  const CValue &v = it->Values[index];
  if (type)
    *type = v.Type;
  if (!size)
    return data ? EINVAL : 0;
  const DWORD bufSize = *size;
  *size = (DWORD)v.Data.size();
  if (!data)
    return 0;
  if (bufSize < (DWORD)v.Data.size())
    return ERROR_MORE_DATA;
  memcpy(data, v.Data.constData(), (size_t)v.Data.size());
  return 0;
}

LONG RegEnumKeyExW(HKEY key, DWORD index, LPWSTR name, LPDWORD nameSize, LPDWORD, LPWSTR, LPDWORD, FILETIME *time)
{
  if (time)
    time->dwLowDateTime = time->dwHighDateTime = 0;
  CReadLock lock;
  const QString prefix = GetPath(key, NULL).toLower() + '\\';
  for (auto it = g_Db.Keys.lowerBound(prefix); it != g_Db.Keys.end() && it.key().startsWith(prefix); ++it)
  {
    if (it.key().indexOf('\\', prefix.size()) >= 0)
      continue; // it's not direct subkey
    if (index-- != 0)
      continue;
    const std::wstring w = it->Name.mid(prefix.size()).toStdWString();
    if (w.size() >= *nameSize)
      return ERROR_MORE_DATA;
    wcscpy(name, w.c_str());
    *nameSize = (DWORD)w.size();
    return 0;
  }
  return ERROR_NO_MORE_ITEMS;
}
