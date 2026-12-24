// QwDesktop.cpp : applications and MIME types of the desktop

#include <atomic>
#include <string.h>

#include <QGuiApplication>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QHash>
#include <QtCore/QLocale>
#include <QtCore/QMimeDatabase>
#include <QtCore/QSaveFile>
#include <QtCore/QStandardPaths>
#include <QtCore/QUrl>

#include <mutex>

#include <errno.h>
#include <signal.h>
#include <spawn.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

#include "QwDesktop.h"

extern char **environ;

// ---------- files with groups: .desktop, mimeapps.list, mimeinfo.cache ----------

typedef QHash<QString, QString> CGroup;

static bool ReadGroup(const QString &path, const QString &groupName, CGroup &group)
{
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly))
    return false;
  const QString header = '[' + groupName + ']';
  bool isOurGroup = false;
  bool found = false;
  while (!f.atEnd())
  {
    const QString line = QString::fromUtf8(f.readLine()).trimmed();
    if (line.isEmpty() || line[0] == '#')
      continue;
    if (line[0] == '[')
    {
      isOurGroup = (line == header);
      found |= isOurGroup;
      continue;
    }
    if (!isOurGroup)
      continue;
    const int pos = line.indexOf('=');
    if (pos <= 0)
      continue;
    const QString key = line.left(pos).trimmed();
    if (!group.contains(key))
      group.insert(key, line.mid(pos + 1).trimmed());
  }
  return found;
}

static QString UnescapeValue(const QString &s)
{
  QString r;
  for (int i = 0; i < s.size(); i++)
  {
    if (s[i] != '\\' || i + 1 >= s.size())
    {
      r += s[i];
      continue;
    }
    i++;
    switch (s[i].unicode())
    {
      case 's': r += ' '; break;
      case 'n': r += '\n'; break;
      case 't': r += '\t'; break;
      case 'r': r += '\r'; break;
      case '\\': r += '\\'; break;
      default: r += '\\'; r += s[i];
    }
  }
  return r;
}

static QString LocalizedValue(const CGroup &group, const QString &key)
{
  const QString lang = QLocale().name(); // "pt_BR"
  for (const QString &name : { lang, lang.section('_', 0, 0) })
  {
    const auto it = group.constFind(key + '[' + name + ']');
    if (it != group.constEnd())
      return UnescapeValue(*it);
  }
  return UnescapeValue(group.value(key));
}

// ---------- applications ----------

static QStringList GetAppDirs()
{
  return QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation);
}

bool Desktop_LoadApp(const QString &id, CDesktopApp &app)
{
  if (id.isEmpty() || id.contains('/'))
    return false;
  QString path;
  for (const QString &dir : GetAppDirs())
  {
    // the character '-' in id can be the separator of the path
    QString name = id;
    for (;;)
    {
      if (QFile::exists(dir + '/' + name))
      {
        path = dir + '/' + name;
        break;
      }
      const int pos = name.indexOf('-');
      if (pos < 0)
        break;
      name[pos] = '/';
    }
    if (!path.isEmpty())
      break;
  }
  if (path.isEmpty())
    return false;
  CGroup g;
  if (!ReadGroup(path, "Desktop Entry", g))
    return false;
  app.Id = id;
  app.FilePath = path;
  app.Name = LocalizedValue(g, "Name");
  app.Icon = LocalizedValue(g, "Icon");
  app.Exec = UnescapeValue(g.value("Exec"));
  app.WorkDir = UnescapeValue(g.value("Path"));
  app.Terminal = (g.value("Terminal") == "true");
  app.Hidden = (g.value("Hidden") == "true");
  const QString tryExec = UnescapeValue(g.value("TryExec"));
  if (!tryExec.isEmpty() && QStandardPaths::findExecutable(tryExec).isEmpty())
    return false;
  return !app.Hidden && !app.Exec.isEmpty();
}

QString Desktop_GetMimeType(const QString &path)
{
  return QMimeDatabase().mimeTypeForFile(path).name();
}

QString Desktop_GetMimeForExt(const QString &ext)
{
  const QMimeType t = QMimeDatabase().mimeTypeForFile("a." + ext, QMimeDatabase::MatchExtension);
  return t.isDefault() ? QString() : t.name();
}

static QStringList GetListPaths()
{
  QStringList prefixes;
  for (const QString &s : QString::fromLocal8Bit(qgetenv("XDG_CURRENT_DESKTOP")).split(':', Qt::SkipEmptyParts))
    prefixes += s.toLower() + '-';
  prefixes += QString();
  QStringList dirs = QStandardPaths::standardLocations(QStandardPaths::GenericConfigLocation);
  dirs += GetAppDirs();
  QStringList res;
  for (const QString &dir : dirs)
    for (const QString &prefix : prefixes)
    {
      const QString path = dir + '/' + prefix + "mimeapps.list";
      if (QFile::exists(path))
        res += path;
    }
  return res;
}

// the type, its aliases and parent types
static QStringList GetMimeNames(const QString &mimeType)
{
  QStringList res (mimeType);
  const QMimeType t = QMimeDatabase().mimeTypeForName(mimeType);
  if (t.isValid())
  {
    if (!res.contains(t.name()))
      res += t.name();
    res += t.aliases();
    for (const QString &s : t.allAncestors())
      if (s != "application/octet-stream")
        res += s;
  }
  return res;
}

static QStringList GetAppIds(const QString &mimeType, bool onlyDefault)
{
  const QStringList lists = GetListPaths();
  QStringList res;
  CDesktopApp app;
  for (const QString &mime : GetMimeNames(mimeType))
  {
    QStringList added, removed;
    for (const QString &path : lists)
    {
      CGroup g;
      ReadGroup(path, "Default Applications", g);
      for (const QString &id : g.value(mime).split(';', Qt::SkipEmptyParts))
        if (!res.contains(id) && Desktop_LoadApp(id, app))
        {
          res += id;
          if (onlyDefault)
            return res;
        }
    }
    for (const QString &path : lists)
    {
      CGroup a, r;
      ReadGroup(path, "Added Associations", a);
      ReadGroup(path, "Removed Associations", r);
      for (const QString &id : a.value(mime).split(';', Qt::SkipEmptyParts))
        if (!removed.contains(id))
          added += id;
      removed += r.value(mime).split(';', Qt::SkipEmptyParts);
    }
    for (const QString &dir : GetAppDirs())
    {
      CGroup g;
      ReadGroup(dir + "/mimeinfo.cache", "MIME Cache", g);
      for (const QString &id : g.value(mime).split(';', Qt::SkipEmptyParts))
        if (!removed.contains(id))
          added += id;
    }
    for (const QString &id : added)
      if (!res.contains(id) && Desktop_LoadApp(id, app))
      {
        res += id;
        if (onlyDefault)
          return res;
      }
  }
  return res;
}

QString Desktop_GetDefaultAppId(const QString &mimeType)
{
  return GetAppIds(mimeType, true).value(0);
}

QList<CDesktopApp> Desktop_GetApps(const QString &mimeType)
{
  QList<CDesktopApp> res;
  for (const QString &id : GetAppIds(mimeType, false))
  {
    CDesktopApp app;
    if (Desktop_LoadApp(id, app))
      res += app;
  }
  return res;
}

// ---------- command line ----------

static bool SplitExec(const QString &exec, QStringList &args)
{
  QString cur;
  bool isArg = false;
  bool isQuoted = false;
  for (int i = 0; i < exec.size(); i++)
  {
    const QChar c = exec[i];
    if (c == '"')
    {
      isQuoted = !isQuoted;
      isArg = true;
    }
    else if (isQuoted && c == '\\' && i + 1 < exec.size())
      cur += exec[++i];
    else if (!isQuoted && (c == ' ' || c == '\t'))
    {
      if (isArg)
        args += cur;
      cur.clear();
      isArg = false;
    }
    else
    {
      cur += c;
      isArg = true;
    }
  }
  if (isArg)
    args += cur;
  return !isQuoted && !args.isEmpty();
}

static bool IsUrl(const QByteArray &s)
{
  return !s.startsWith('/') && s.contains(':');
}

static QByteArray PathToUrl(const QByteArray &s)
{
  return IsUrl(s) ? s : QByteArray("file://") + s.toPercentEncoding("/");
}

QList<QList<QByteArray>> Desktop_GetCommands(const CDesktopApp &app, const QList<QByteArray> &paths)
{
  QList<QList<QByteArray>> res;
  QStringList args;
  if (!SplitExec(app.Exec, args))
    return res;
  const bool isList = app.Exec.contains("%F") || app.Exec.contains("%U");
  for (int start = 0; start < qMax(paths.size(), 1); start += isList ? qMax((int)paths.size(), 1) : 1)
  {
    const QList<QByteArray> items = isList ? paths : paths.mid(start, 1);
    QList<QByteArray> cmd;
    if (app.Terminal)
      cmd << "x-terminal-emulator" << "-e";
    bool wasUsed = false;
    for (const QString &arg : args)
    {
      if (arg == "%F" || arg == "%U")
      {
        for (const QByteArray &p : items)
          cmd += (arg == "%U") ? PathToUrl(p) : p;
        wasUsed = true;
        continue;
      }
      if (arg == "%i")
      {
        if (!app.Icon.isEmpty())
          cmd << "--icon" << app.Icon.toUtf8();
        continue;
      }
      QByteArray r;
      const QByteArray a = arg.toUtf8();
      for (int i = 0; i < a.size(); i++)
      {
        if (a[i] != '%' || i + 1 >= a.size())
        {
          r += a[i];
          continue;
        }
        switch (a[++i])
        {
          case '%': r += '%'; break;
          case 'f': r += items.value(0); wasUsed = true; break;
          case 'u': if (!items.isEmpty()) r += PathToUrl(items[0]); wasUsed = true; break;
          case 'c': r += app.Name.toUtf8(); break;
          case 'k': r += app.FilePath.toUtf8(); break;
        }
      }
      if (!r.isEmpty() || !a.startsWith('%'))
        cmd += r;
    }
    if (!wasUsed)
      cmd += items;
    res += cmd;
  }
  return res;
}

// ---------- processes ----------

static std::mutex g_ProcessMutex;
static QHash<int, bool> g_Processes; // pid -> is running

// it must be called to remove zombie processes
static void UpdateProcesses()
{
  for (auto it = g_Processes.begin(); it != g_Processes.end(); ++it)
    if (*it)
    {
      const int res = waitpid(it.key(), NULL, WNOHANG);
      if (res == it.key() || (res < 0 && errno == ECHILD))
        *it = false;
    }
}

extern std::atomic<quint64> g_QwLastInputTime;

int Desktop_StartProcess(const QList<QByteArray> &args, const QByteArray &curDir, int &pid)
{
  pid = 0;
  if (args.isEmpty())
    return EINVAL;
  QList<char *> argv;
  for (const QByteArray &a : args)
    argv += const_cast<char *>(a.constData());
  argv += NULL;

  posix_spawn_file_actions_t actions;
  posix_spawnattr_t attr;
  posix_spawn_file_actions_init(&actions);
  posix_spawnattr_init(&attr);
  if (!curDir.isEmpty())
    posix_spawn_file_actions_addchdir_np(&actions, curDir.constData());
  // the process must not keep our open archives
  posix_spawn_file_actions_addclosefrom_np(&actions, 3);
  sigset_t set;
  sigemptyset(&set);
  posix_spawnattr_setsigmask(&attr, &set);
  // new session: the program works, even if the terminal, where we were started, was closed
  posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSID);

  /* The window manager can show the window of new process behind our window,
     if it doesn't know that the process was started by the user. */
  QList<char *> envp;
  for (char **e = environ; *e; e++)
    if (strncmp(*e, "DESKTOP_STARTUP_ID=", 19) != 0)
      envp += *e;
  QByteArray startupId;
  const quint64 inputTime = g_QwLastInputTime;
  if (inputTime != 0 && QGuiApplication::platformName() == "xcb")
  {
    static std::atomic<unsigned> counter(0);
    startupId = "DESKTOP_STARTUP_ID=a7zlinux-" + QByteArray::number((int)getpid())
        + '-' + QByteArray::number(++counter)
        + "_TIME" + QByteArray::number((quint32)inputTime);
    envp += startupId.data();
  }
  envp += NULL;

  std::lock_guard<std::mutex> lock(g_ProcessMutex);
  UpdateProcesses();
  pid_t pid2 = 0;
  const int res = posix_spawnp(&pid2, argv[0], &actions, &attr, argv.data(), envp.data());
  posix_spawnattr_destroy(&attr);
  posix_spawn_file_actions_destroy(&actions);
  if (res == 0)
  {
    pid = pid2;
    g_Processes[pid2] = true;
  }
  return res;
}

bool Desktop_IsProcessRunning(int pid)
{
  std::lock_guard<std::mutex> lock(g_ProcessMutex);
  UpdateProcesses();
  return g_Processes.value(pid, false);
}

// ---------- mimeapps.list ----------

QString Desktop_GetListPath(bool forAllUsers)
{
  return (forAllUsers ? QString("/etc/xdg") :
      QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation))
      + "/mimeapps.list";
}

static const char * const kDefaultGroup = "Default Applications";

QString Desktop_ReadDefault(const QString &listPath, const QString &mimeType)
{
  CGroup g;
  ReadGroup(listPath, kDefaultGroup, g);
  return g.value(mimeType).section(';', 0, 0, QString::SectionSkipEmpty);
}

int Desktop_WriteDefault(const QString &listPath, const QString &mimeType, const QString &id)
{
  // we keep all another lines of the file
  QStringList lines;
  {
    QFile f(listPath);
    if (f.open(QIODevice::ReadOnly))
    {
      lines = QString::fromUtf8(f.readAll()).split('\n');
      if (!lines.isEmpty() && lines.last().isEmpty())
        lines.removeLast();
    }
    else if (f.exists())
      return EACCES;
  }
  const QString header = QString("[%1]").arg(kDefaultGroup);
  int insertPos = -1;
  bool isOurGroup = false;
  for (int i = 0; i < lines.size(); i++)
  {
    const QString s = lines[i].trimmed();
    if (s.startsWith('['))
    {
      isOurGroup = (s == header);
      if (isOurGroup)
        insertPos = i + 1;
    }
    else if (isOurGroup && s.section('=', 0, 0).trimmed() == mimeType)
      lines.removeAt(i--);
    else if (isOurGroup && !s.isEmpty())
      insertPos = i + 1;
  }
  if (!id.isEmpty())
  {
    if (insertPos < 0)
    {
      if (!lines.isEmpty())
        lines += QString();
      lines += header;
      insertPos = lines.size();
    }
    lines.insert(insertPos, mimeType + '=' + id);
  }
  errno = 0;
  QDir().mkpath(QFileInfo(listPath).path());
  QSaveFile f(listPath);
  f.setDirectWriteFallback(true);
  if (f.open(QIODevice::WriteOnly)
      && f.write((lines.join('\n') + '\n').toUtf8()) >= 0
      && f.commit())
    return 0;
  return errno ? errno : EACCES;
}
