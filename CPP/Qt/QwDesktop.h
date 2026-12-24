// QwDesktop.h : applications and MIME types of the desktop (freedesktop.org specifications)

#ifndef A7Z_QW_DESKTOP_H
#define A7Z_QW_DESKTOP_H

#include <QtCore/QByteArray>
#include <QtCore/QList>
#include <QtCore/QString>
#include <QtCore/QStringList>

struct CDesktopApp
{
  QString Id;       // "org.gnome.TextEditor.desktop"
  QString FilePath;
  QString Name;
  QString Icon;
  QString Exec;
  QString WorkDir;
  bool Terminal;
  bool Hidden;
};

bool Desktop_LoadApp(const QString &id, CDesktopApp &app);

QString Desktop_GetMimeType(const QString &path);
// MIME type for file extension (without dot)
QString Desktop_GetMimeForExt(const QString &ext);

// it returns desktop id of default application, or empty string
QString Desktop_GetDefaultAppId(const QString &mimeType);
// all applications for that type. The default application is first
QList<CDesktopApp> Desktop_GetApps(const QString &mimeType);

// (paths) are local paths of files (any bytes) or URL
QList<QList<QByteArray>> Desktop_GetCommands(const CDesktopApp &app, const QList<QByteArray> &paths);

// it returns errno code. (pid) is set, if the code is 0
int Desktop_StartProcess(const QList<QByteArray> &args, const QByteArray &curDir, int &pid);
bool Desktop_IsProcessRunning(int pid);

/* default applications of user: ~/.config/mimeapps.list,
   or default applications for all users: /etc/xdg/mimeapps.list */
QString Desktop_GetListPath(bool forAllUsers);
QString Desktop_ReadDefault(const QString &listPath, const QString &mimeType);
// it removes the item, if (id) is empty. It returns errno code
int Desktop_WriteDefault(const QString &listPath, const QString &mimeType, const QString &id);

#define kA7zDesktopId "a7zlinux.desktop"

#endif
