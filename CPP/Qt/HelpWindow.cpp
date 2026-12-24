// HelpWindow.cpp : it shows the pages of 7-zip.chm. It replaces 7zip/UI/FileManager/HelpUtils.cpp

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QPointer>
#include <QtCore/QRegularExpression>
#include <QtCore/QUrl>
#include <QtGui/QCloseEvent>
#include <QtGui/QShortcut>
#include <QtWidgets/QApplication>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSplitter>
#include <QtWidgets/QTextBrowser>
#include <QtWidgets/QTreeWidget>
#include <QtWidgets/QVBoxLayout>

#include "QwImpl.h"
#include "QwTheme.h"

#include "../Common/StringConvert.h"
#include "../Windows/DLL.h"
#include "../7zip/UI/FileManager/HelpUtils.h"

namespace {

QString GetHelpDir()
{
  return Qw_PathToQt(fs2us(NWindows::NDLL::GetModuleDirPrefix())) + "Help";
}

QString ReadPage(const QString &path)
{
  QFile f(GetHelpDir() + '/' + path.toLower());
  return f.open(QIODevice::ReadOnly) ? QString::fromLatin1(f.readAll()) : QString();
}

class CBrowser: public QTextBrowser
{
protected:
  QVariant loadResource(int, const QUrl &url) override
  {
    const QUrl full = source().isEmpty() ? url : source().resolved(url);
    QString s = ReadPage(QDir::cleanPath(full.path()));
    if (full.path().endsWith(QLatin1String(".css")))
    {
      s += "\nbody { font-size: 13px; }";
      if (g_QwTheme.Native)
        s += QString("\nbody, p, td, th, li, dt, dd, h1, h2, h3, h4, pre { color: %1; background-color: %2; }\ndiv { background-color: %4; }\na, a:link, a:visited { color: %3; }")
            .arg(g_QwTheme.Text.name(), g_QwTheme.Base.name(), g_QwTheme.Link.name(), g_QwTheme.Button.name());
    }
    return s;
  }
};

class CHelpWindow: public QWidget
{
  CBrowser *Browser;
  QTreeWidget *Tree;

  void ReadContents()
  {
    // sitemap format of HTML Help Workshop
    static const QRegularExpression re("<(/?UL)|<param\\s+name=\"(Name|Local)\"\\s+value=\"([^\"]*)\"",
        QRegularExpression::CaseInsensitiveOption);
    const QString s = ReadPage("7zip.hhc");
    QList<QTreeWidgetItem *> stack;
    QTreeWidgetItem *last = Tree->invisibleRootItem();
    auto it = re.globalMatch(s);
    while (it.hasNext())
    {
      const QRegularExpressionMatch m = it.next();
      const QString tag = m.captured(1).toLower();
      if (tag == "ul")
        stack += last;
      else if (tag == "/ul")
      {
        if (!stack.isEmpty())
          last = stack.takeLast();
      }
      else if (m.captured(2).toLower() == "name")
      {
        last = new QTreeWidgetItem(stack.isEmpty() ? Tree->invisibleRootItem() : stack.last());
        last->setText(0, m.captured(3));
      }
      else if (last)
        last->setData(0, Qt::UserRole, m.captured(3).toLower());
    }
  }

public:
  CHelpWindow(QWidget *parent): QWidget(parent, Qt::Window)
  {
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle("7-Zip Help");
    setWindowIcon(Qw_AppIcon());
    setFont(Qw_FontUi());
    Browser = new CBrowser;
    Browser->setOpenLinks(false);
    Tree = new QTreeWidget;
    Tree->setHeaderHidden(true);
    ReadContents();

    QHBoxLayout *bar = new QHBoxLayout;
    QPushButton *back = new QPushButton("Back");
    QPushButton *forward = new QPushButton("Forward");
    QPushButton *home = new QPushButton("Home");
    for (QPushButton *b : { back, forward, home })
    {
      b->setAutoDefault(false);
      b->setFocusPolicy(Qt::NoFocus);
      bar->addWidget(b);
    }
    back->setEnabled(false);
    forward->setEnabled(false);
    bar->addStretch();
    QSplitter *split = new QSplitter;
    split->addWidget(Tree);
    split->addWidget(Browser);
    split->setStretchFactor(1, 1);
    split->setSizes({ 250, 650 });
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->addLayout(bar);
    layout->addWidget(split, 1);
    resize(900, 640);

    connect(back, &QPushButton::clicked, Browser, &QTextBrowser::backward);
    connect(forward, &QPushButton::clicked, Browser, &QTextBrowser::forward);
    connect(home, &QPushButton::clicked, this, [this]() { ShowPage("start.htm"); });
    connect(Browser, &QTextBrowser::backwardAvailable, back, &QWidget::setEnabled);
    connect(Browser, &QTextBrowser::forwardAvailable, forward, &QWidget::setEnabled);
    connect(Browser, &QTextBrowser::anchorClicked, this, [this](const QUrl &url)
    {
      if (!url.scheme().isEmpty())
        Qw_OpenWithDesktop(Qw_UStr(url.toString()));
      else
        Browser->setSource(Browser->source().resolved(url), QTextDocument::HtmlResource);
    });
    connect(Browser, &QTextBrowser::sourceChanged, this, [this](const QUrl &url) { SelectItem(url.path().toLower()); });
    connect(Tree, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem *item) { ShowItem(item); });
    connect(Tree, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem *item) { ShowItem(item); });
    connect(new QShortcut(QKeySequence(Qt::Key_Escape), this), &QShortcut::activated, this, &QWidget::close);
    connect(new QShortcut(QKeySequence(Qt::ALT | Qt::Key_Left), this), &QShortcut::activated, Browser, &QTextBrowser::backward);
    connect(new QShortcut(QKeySequence(Qt::ALT | Qt::Key_Right), this), &QShortcut::activated, Browser, &QTextBrowser::forward);
  }

  void ShowItem(QTreeWidgetItem *item)
  {
    const QString s = item->data(0, Qt::UserRole).toString();
    if (!s.isEmpty())
      ShowPage(s);
  }

  void SelectItem(const QString &path)
  {
    for (QTreeWidgetItemIterator it(Tree); *it; ++it)
      if ((*it)->data(0, Qt::UserRole).toString() == path)
      {
        Tree->setCurrentItem(*it);
        return;
      }
  }

  void ShowPage(const QString &topic)
  {
    const QUrl url(topic.section('#', 0, 0).toLower() + (topic.contains('#') ? '#' + topic.section('#', 1) : QString()));
    Browser->setSource(url, QTextDocument::HtmlResource);
  }
};

QPointer<CHelpWindow> g_HelpWindow;

}

void ShowHelpWindow(LPCSTR topicFile)
{
  // the window must work, if there is some modal dialog
  QWidget *modal = QApplication::activeModalWidget();
  if (g_HelpWindow && modal && g_HelpWindow->parentWidget() != modal)
    delete g_HelpWindow.data();
  if (!g_HelpWindow)
    g_HelpWindow = new CHelpWindow(modal);
  g_HelpWindow->ShowPage(QString::fromLatin1(topicFile));
  g_HelpWindow->show();
  g_HelpWindow->raise();
  g_HelpWindow->activateWindow();
}
