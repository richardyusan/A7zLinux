// QwControls.cpp : controls of the dialogs

#include <QtCore/QTimer>
#include <QtGui/QKeyEvent>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtGui/QTextLayout>
#include <QtGui/QValidator>
#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QAbstractItemView>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPlainTextEdit>
#include <QtWidgets/QScrollBar>

#include "QwImpl.h"
#include "QwControls.h"
#include "QwTheme.h"

static int MnemonicFlag(bool noPrefix)
{
  return noPrefix ? 0 : g_QwShowMnemonics ? Qt::TextShowMnemonic : Qt::TextHideMnemonic;
}

static const QColor k_Accent(0x00, 0x78, 0xD7);
static const QColor k_GrayText(0x83, 0x83, 0x83);

// ---------- button ----------

CQwButton::CQwButton(QWidget *parent, unsigned style): QAbstractButton(parent), Type(style & 0xF), IsMultiLine((style & BS_MULTILINE) != 0)
{
  setAttribute(Qt::WA_Hover);
  setCheckable(Type == BS_AUTOCHECKBOX || Type == BS_AUTORADIOBUTTON);
  if (Type == BS_DEFPUSHBUTTON)
  {
    Type = BS_PUSHBUTTON;
    IsDefault = true;
  }
  // tab key must select the checked button of the group
  connect(this, &QAbstractButton::clicked, this, [this]() { OnClick(); });
}

void CQwButton::OnClick()
{
  if (Type == BS_AUTORADIOBUTTON)
    SelectRadio();
  Qw_Command(Qw_FromWidget(this), BN_CLICKED);
}

QList<CQwButton *> CQwButton::RadioGroup() const
{
  QList<CQwButton *> res;
  HWND h = Qw_FromWidget(this);
  if (!h || !h->Parent)
    return res;
  const QList<HWND> &items = h->Parent->Children;
  const int pos = (int)items.indexOf(h);
  int start = pos;
  while (start > 0 && !(items[start]->Style & WS_GROUP))
    start--;
  for (int i = start; i < items.size(); i++)
  {
    if (i > start && (items[i]->Style & WS_GROUP))
      break;
    if (items[i]->Kind == kQw_Button)
    {
      CQwButton *b = static_cast<CQwButton *>(items[i]->W.data());
      if (b && b->Type == BS_AUTORADIOBUTTON)
        res.append(b);
    }
  }
  return res;
}

void CQwButton::SelectRadio()
{
  for (CQwButton *b: RadioGroup())
    if (b != this)
      b->setChecked(false);
  setChecked(true);
}

void CQwButton::nextCheckState()
{
  if (Type == BS_AUTORADIOBUTTON)
    setChecked(true);
  else
    QAbstractButton::nextCheckState();
}

bool CQwButton::hitButton(const QPoint &pos) const { return Type != BS_GROUPBOX && rect().contains(pos); }

void CQwButton::keyPressEvent(QKeyEvent *e)
{
  const int k = e->key();
  if (k == Qt::Key_Up || k == Qt::Key_Down || k == Qt::Key_Left || k == Qt::Key_Right)
  {
    const bool back = (k == Qt::Key_Up || k == Qt::Key_Left);
    if (Type == BS_AUTORADIOBUTTON)
    {
      const QList<CQwButton *> g = RadioGroup();
      const int pos = (int)g.indexOf(this);
      const int n = (int)g.size();
      for (int i = 1; i < n; i++)
      {
        CQwButton *b = g[(pos + (back ? n - i : i)) % n];
        if (b->isEnabled() && b->isVisible())
        {
          b->setFocus(Qt::OtherFocusReason);
          b->click();
          break;
        }
      }
    }
    else
      focusNextPrevChild(!back);
    return;
  }
  if (k == Qt::Key_Return || k == Qt::Key_Enter)
  {
    e->ignore();
    return;
  }
  QAbstractButton::keyPressEvent(e);
}

void CQwButton::focusInEvent(QFocusEvent *e)
{
  QAbstractButton::focusInEvent(e);
  Qw_UpdateDefaultButtons(this);
}

void CQwButton::focusOutEvent(QFocusEvent *e)
{
  QAbstractButton::focusOutEvent(e);
  Qw_UpdateDefaultButtons(this);
}

void CQwButton::PaintNative(QPainter &p, bool enabled, bool hot, bool down)
{
  const CQwTheme &t = g_QwTheme;
  const QColor textColor = enabled ? t.Text : t.Gray;
  const QString s = text();

  if (Type == BS_PUSHBUTTON)
  {
    // the default button of the dialog has accent color. IsDefault doesn't depend from the focus
    const bool suggested = IsDefault && enabled;
    QColor face = !enabled ? t.Hot : down ? t.ButtonDown : hot ? t.ButtonHot : t.Button;
    if (suggested)
      face = down ? Qw_Mix(t.Accent, Qt::black, 0.18) : hot ? Qw_Mix(t.Accent, Qt::white, 0.12) : t.Accent;
    const QRect r = rect();
    Qw_NativeBox(&p, r, face, QColor());
    p.setPen(suggested ? t.AccentText : textColor);
    p.drawText(r, Qt::AlignCenter | Qt::TextSingleLine | MnemonicFlag(false), s);
    if (hasFocus() && g_QwShowFocus)
    {
      if (suggested)
        Qw_NativeBox(&p, r.adjusted(2, 2, -2, -2), QColor(), t.AccentText, kQw_Radius - 2, 1);
      else
        Qw_NativeFocus(&p, r);
    }
    return;
  }

  if (Type == BS_GROUPBOX)
  {
    const QFontMetrics fm = fontMetrics();
    const int half = fm.height() / 2;
    const QRect box(0, half, width(), height() - half);
    const int textWidth = s.isEmpty() ? 0 : fm.size(Qt::TextSingleLine | MnemonicFlag(false), s).width();
    p.save();
    if (textWidth != 0)
      p.setClipRegion(QRegion(rect()) - QRect(9, 0, textWidth + 8, fm.height()));
    Qw_NativeBox(&p, box, QColor(), t.Line, 8);
    p.restore();
    p.setPen(textColor);
    p.drawText(QRect(13, 0, textWidth + 2, fm.height()), Qt::AlignLeft | Qt::TextSingleLine | MnemonicFlag(false), s);
    return;
  }

  const int size = qBound(14, fontMetrics().height() - 1, 20);
  const QRect textRect(size + 6, 0, width() - size - 6, height());
  const int flags = (IsMultiLine ? Qt::TextWordWrap : Qt::TextSingleLine) | Qt::AlignLeft | Qt::AlignVCenter | MnemonicFlag(false);
  const QRect bound = p.boundingRect(textRect, flags, s);
  int y = (height() - size) / 2;
  if (IsMultiLine && bound.height() > fontMetrics().lineSpacing() * 3 / 2)
    y = qMax(bound.top() + (fontMetrics().height() - size) / 2, 0);
  const QRect b(0, y, size, size);
  Qw_NativeCheck(&p, b, Type == BS_AUTORADIOBUTTON, isChecked(), enabled, hot, down);
  p.setPen(textColor);
  p.drawText(textRect, flags, s);
  if (hasFocus() && g_QwShowFocus)
    Qw_NativeFocus(&p, s.isEmpty() ? b : bound.adjusted(-3, 0, 3, 0) & rect(), 4);
}

void CQwButton::paintEvent(QPaintEvent *)
{
  QPainter p(this);
  const bool enabled = isEnabled();
  const bool hot = enabled && underMouse();
  const bool down = isDown();
  const QColor textColor = enabled ? QColor(Qt::black) : k_GrayText;
  p.setPen(textColor);
  if (g_QwTheme.Native)
  {
    PaintNative(p, enabled, hot, down);
    return;
  }

  if (Type == BS_PUSHBUTTON)
  {
    QColor face(0xE1, 0xE1, 0xE1), border(0xAD, 0xAD, 0xAD);
    int width = 1;
    if (!enabled)      { face = QColor(0xCC, 0xCC, 0xCC); border = QColor(0xBF, 0xBF, 0xBF); }
    else if (down)     { face = QColor(0xCC, 0xE4, 0xF7); border = QColor(0x00, 0x54, 0x99); }
    else if (hot)      { face = QColor(0xE5, 0xF1, 0xFB); border = k_Accent; }
    else if (LooksDefault) { border = k_Accent; width = 2; }
    // there is transparent margin around the button in Windows
    const QRect r = rect().adjusted(1, 1, -1, -1);
    p.fillRect(r, border);
    p.fillRect(r.adjusted(width, width, -width, -width), face);
    p.drawText(r, Qt::AlignCenter | Qt::TextSingleLine | MnemonicFlag(false), text());
    if (hasFocus() && g_QwShowFocus)
      Qw_DrawFocusRect(&p, r.adjusted(3, 3, -3, -3));
    return;
  }

  if (Type == BS_GROUPBOX)
  {
    const QFontMetrics fm = fontMetrics();
    const int half = fm.height() / 2;
    const QRect box(0, half, width() - 1, height() - half - 1);
    p.setPen(QColor(0xDC, 0xDC, 0xDC));
    const QString s = text();
    if (s.isEmpty())
    {
      p.drawRect(box);
      return;
    }
    const int textWidth = fm.size(Qt::TextSingleLine | MnemonicFlag(false), s).width();
    p.save();
    QRegion clip(rect());
    clip -= QRect(7, 0, textWidth + 4, fm.height());
    p.setClipRegion(clip);
    p.drawRect(box);
    p.restore();
    p.setPen(textColor);
    p.drawText(QRect(9, 0, textWidth + 2, fm.height()), Qt::AlignLeft | Qt::TextSingleLine | MnemonicFlag(false), s);
    return;
  }

  const int size = 13;
  const QRect textRect(size + 4, 0, width() - size - 4, height());
  const int flags = (IsMultiLine ? Qt::TextWordWrap : Qt::TextSingleLine) | Qt::AlignLeft | Qt::AlignVCenter | MnemonicFlag(false);
  int y = (height() - size) / 2;
  QRect bound = p.boundingRect(textRect, flags, text());
  if (IsMultiLine && bound.height() > fontMetrics().lineSpacing() * 3 / 2)
    y = qMax(bound.top() + (fontMetrics().height() - size) / 2, 0);
  const QRect b(0, y, size, size);
  QColor border(0x33, 0x33, 0x33), face(Qt::white), mark(0x21, 0x21, 0x21);
  if (!enabled)  { border = mark = QColor(0xCC, 0xCC, 0xCC); }
  else if (down) { border = mark = QColor(0x00, 0x54, 0x99); face = QColor(0xCC, 0xE4, 0xF7); }
  else if (hot)  { border = mark = k_Accent; }

  if (Type == BS_AUTORADIOBUTTON)
  {
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(border);
    p.setBrush(face);
    p.drawEllipse(QRectF(b).adjusted(0.5, 0.5, -0.5, -0.5));
    if (isChecked())
    {
      p.setPen(Qt::NoPen);
      p.setBrush(mark);
      p.drawEllipse(QRectF(b).adjusted(3, 3, -3, -3));
    }
    p.setRenderHint(QPainter::Antialiasing, false);
  }
  else
  {
    p.fillRect(b, border);
    p.fillRect(b.adjusted(1, 1, -1, -1), face);
    if (isChecked())
    {
      p.setRenderHint(QPainter::Antialiasing);
      QPainterPath path;
      path.moveTo(b.x() + 2.8, b.y() + 6.5);
      path.lineTo(b.x() + 5.3, b.y() + 9.2);
      path.lineTo(b.x() + 10.4, b.y() + 3.8);
      p.setPen(QPen(mark, 1.4));
      p.setBrush(Qt::NoBrush);
      p.drawPath(path);
      p.setRenderHint(QPainter::Antialiasing, false);
    }
  }
  p.setPen(textColor);
  p.setBrush(Qt::NoBrush);
  p.drawText(textRect, flags, text());
  if (hasFocus() && g_QwShowFocus && !text().isEmpty())
    Qw_DrawFocusRect(&p, bound.adjusted(-2, 0, 2, 0) & rect());
}

// ---------- static ----------

namespace {

class CStaticText: public QWidget
{
public:
  QString Text;
  QPixmap Icon;
  HICON IconHandle;
  unsigned Style;
  CStaticText(QWidget *parent, unsigned style): QWidget(parent), IconHandle(NULL), Style(style)
    { setAttribute(Qt::WA_TransparentForMouseEvents); }
protected:
  void paintEvent(QPaintEvent *) override
  {
    QPainter p(this);
    const unsigned type = Style & 0x1F;
    if (type == SS_ICON)
    {
      if (IconHandle)
        IconHandle->Icon.paint(&p, QRect(0, 0, qMin(32, width()), qMin(32, height())), Qt::AlignLeft | Qt::AlignTop);
      else if (!Icon.isNull())
        p.drawPixmap(0, 0, Icon);
      return;
    }
    if (type == SS_ETCHEDHORZ)
    {
      p.fillRect(QRect(0, 0, width(), 1), g_QwTheme.Native ? g_QwTheme.Line : QColor(0xA0, 0xA0, 0xA0));
      return;
    }
    int flags = MnemonicFlag((Style & SS_NOPREFIX) != 0) | Qt::TextExpandTabs | Qt::AlignTop;
    if (type == SS_LEFTNOWORDWRAP)
      flags |= Qt::AlignLeft;
    else
      flags |= Qt::TextWordWrap | (type == SS_CENTER ? Qt::AlignHCenter : type == SS_RIGHT ? Qt::AlignRight : Qt::AlignLeft);
    if (g_QwTheme.Native)
      p.setPen(isEnabled() ? g_QwTheme.Text : g_QwTheme.Gray);
    else
      p.setPen(isEnabled() ? QColor(Qt::black) : k_GrayText);
    if (DrawLines(p, type))
      return;
    p.drawText(rect(), flags, Text);
  }

  /* The distance between lines in Windows is (tmHeight) : 13 for Tahoma 8.
     Qt can use smaller value. So we draw the text with several lines here. */
  bool DrawLines(QPainter &p, unsigned type) const
  {
    QString s = Text;
    s.replace('\n', QChar::LineSeparator);
    if (!(Style & SS_NOPREFIX) && s.contains('&'))
    {
      s.replace("&&", QString(QChar(1)));
      s.remove('&');
      s.replace(QChar(1), '&');
    }
    QTextOption option(type == SS_CENTER ? Qt::AlignHCenter : type == SS_RIGHT ? Qt::AlignRight : Qt::AlignLeft);
    option.setWrapMode(type == SS_LEFTNOWORDWRAP ? QTextOption::NoWrap : QTextOption::WordWrap);
    QTextLayout layout(s, font());
    layout.setTextOption(option);
    const int pitch = qMax(fontMetrics().height(), (font().pixelSize() * 6 + 4) / 5);
    int y = 0;
    layout.beginLayout();
    for (;;)
    {
      QTextLine line = layout.createLine();
      if (!line.isValid())
        break;
      line.setLineWidth(width());
      line.setPosition(QPointF(0, y));
      y += pitch;
    }
    layout.endLayout();
    if (layout.lineCount() < 2)
      return false;
    layout.draw(&p, QPointF(0, 0));
    return true;
  }
};

// ---------- edit ----------

class CDigitsValidator: public QValidator
{
public:
  CDigitsValidator(QObject *parent): QValidator(parent) {}
  State validate(QString &s, int &) const override
  {
    for (const QChar c: s)
      if (c < QLatin1Char('0') || c > QLatin1Char('9'))
        return Invalid;
    return Acceptable;
  }
};

class CMemo: public QPlainTextEdit
{
public:
  bool WantReturn;
  CMemo(QWidget *parent): QPlainTextEdit(parent), WantReturn(false) {}
protected:
  void keyPressEvent(QKeyEvent *e) override
  {
    const int k = e->key();
    if (k == Qt::Key_Return || k == Qt::Key_Enter)
      if (!WantReturn || isReadOnly() || (e->modifiers() & Qt::ControlModifier))
      {
        e->ignore();
        return;
      }
    if (k == Qt::Key_Escape)
    {
      e->ignore();
      return;
    }
    QPlainTextEdit::keyPressEvent(e);
  }
};

// ---------- progress ----------

class CProgress: public QWidget
{
public:
  qint64 Min, Max, Pos;
  CProgress(QWidget *parent): QWidget(parent), Min(0), Max(100), Pos(0) {}
protected:
  void paintEvent(QPaintEvent *) override
  {
    QPainter p(this);
    if (g_QwTheme.Native)
    {
      const CQwTheme &t = g_QwTheme;
      const double h = qMin(height(), 10);
      QRectF r(0, (height() - h) / 2, width(), h);
      Qw_NativeBox(&p, r, t.Button, QColor(), h / 2);
      if (Max > Min)
      {
        const double w = r.width() * (double)(qBound(Min, Pos, Max) - Min) / (double)(Max - Min);
        if (w >= 1)
        {
          // short bar is clipped to keep the shape of the ends
          QPainterPath path;
          path.addRoundedRect(r, h / 2, h / 2);
          p.setRenderHint(QPainter::Antialiasing);
          p.setClipPath(path);
          r.setWidth(w);
          Qw_NativeBox(&p, r, t.Accent, QColor(), qMin(h / 2, w / 2));
        }
      }
      return;
    }
    p.fillRect(rect(), QColor(0xBC, 0xBC, 0xBC));
    const QRect r = rect().adjusted(1, 1, -1, -1);
    p.fillRect(r, QColor(0xE6, 0xE6, 0xE6));
    if (Max > Min)
    {
      const qint64 pos = qBound(Min, Pos, Max);
      const int w = (int)((double)r.width() * (double)(pos - Min) / (double)(Max - Min));
      p.fillRect(QRect(r.x(), r.y(), w, r.height()), QColor(0x06, 0xB0, 0x25));
    }
  }
};

// ---------- up-down ----------

class CUpDown: public QWidget
{
public:
  QPointer<QWidget> Buddy;
  int Min, Max, Pos;
  int DownPart; // 0 - none, 1 - up, -1 - down
  QTimer Repeat;

  CUpDown(QWidget *parent): QWidget(parent), Min(0), Max(100), Pos(0), DownPart(0)
  {
    setAttribute(Qt::WA_Hover);
    connect(&Repeat, &QTimer::timeout, this, [this]() { Repeat.setInterval(60); Step(DownPart); });
  }
  void SetBuddy(QWidget *w)
  {
    Buddy = w;
    if (!w)
      return;
    // UDS_ALIGNRIGHT
    const int size = g_QwTheme.Native ? 25 : 17;
    const QRect g = w->geometry();
    w->resize(g.width() - size + 1, g.height());
    setGeometry(g.right() - size + 1, g.y(), size, g.height());
    w->installEventFilter(this);
  }
  int GetPos(bool &ok) const
  {
    if (QLineEdit *e = qobject_cast<QLineEdit *>(Buddy.data()))
    {
      const int v = e->text().toInt(&ok);
      if (v < Min || v > Max)
        ok = false;
      return qBound(Min, v, Max);
    }
    ok = true;
    return Pos;
  }
  void SetPos(int v)
  {
    Pos = qBound(Min, v, Max);
    if (QLineEdit *e = qobject_cast<QLineEdit *>(Buddy.data()))
      e->setText(QString::number(Pos));
  }
  void Step(int d)
  {
    bool ok;
    const int v = GetPos(ok);
    SetPos(v + d);
    if (QLineEdit *e = qobject_cast<QLineEdit *>(Buddy.data()))
      e->selectAll();
  }
protected:
  bool eventFilter(QObject *, QEvent *ev) override
  {
    if (ev->type() == QEvent::KeyPress)
    {
      const int k = static_cast<QKeyEvent *>(ev)->key();
      if (k == Qt::Key_Up || k == Qt::Key_Down)
      {
        Step(k == Qt::Key_Up ? 1 : -1);
        return true;
      }
    }
    else if (ev->type() == QEvent::Wheel && Buddy && Buddy->hasFocus())
    {
      Step(static_cast<QWheelEvent *>(ev)->angleDelta().y() > 0 ? 1 : -1);
      return true;
    }
    else if (ev->type() == QEvent::EnabledChange && Buddy)
      setEnabled(Buddy->isEnabled());
    return false;
  }
  void mousePressEvent(QMouseEvent *e) override
  {
    if (e->button() != Qt::LeftButton)
      return;
    if (Buddy)
      Buddy->setFocus(Qt::MouseFocusReason);
    DownPart = e->position().y() < height() / 2 ? 1 : -1;
    Step(DownPart);
    Repeat.start(400);
    update();
  }
  void mouseReleaseEvent(QMouseEvent *) override
  {
    DownPart = 0;
    Repeat.stop();
    update();
  }
  void paintEvent(QPaintEvent *) override
  {
    QPainter p(this);
    const QPoint pos = mapFromGlobal(QCursor::pos());
    const int half = height() / 2;
    for (int i = 0; i < 2; i++)
    {
      const QRect r = i == 0 ? QRect(0, 0, width(), half) : QRect(0, half, width(), height() - half);
      const bool hot = isEnabled() && underMouse() && r.contains(pos);
      const bool down = DownPart == (i == 0 ? 1 : -1);
      if (g_QwTheme.Native)
      {
        const CQwTheme &t = g_QwTheme;
        Qw_NativeBox(&p, r.adjusted(2, i == 0 ? 0 : 1, 0, i == 0 ? -1 : 0), !isEnabled() ? t.Hot : down ? t.ButtonDown : hot ? t.ButtonHot : t.Button, QColor(), 4);
        Qw_DrawArrow(&p, r.adjusted(2, 0, 0, 0), i != 0, isEnabled() ? t.Text : t.Gray);
        continue;
      }
      p.fillRect(r, down ? QColor(0x00, 0x54, 0x99) : hot ? k_Accent : QColor(0xAC, 0xAC, 0xAC));
      p.fillRect(r.adjusted(1, 1, -1, -1), down ? QColor(0xCC, 0xE4, 0xF7) : hot ? QColor(0xE5, 0xF1, 0xFB) : QColor(0xF0, 0xF0, 0xF0));
      Qw_DrawArrow(&p, r, i != 0, isEnabled() ? QColor(0x40, 0x40, 0x40) : QColor(0xBF, 0xBF, 0xBF));
    }
  }
};

}

CQwEdit::CQwEdit(QWidget *parent): QLineEdit(parent) {}

void CQwEdit::keyPressEvent(QKeyEvent *e)
{
  HWND h = Qw_FromWidget(this);
  if (h && h->Proc != DefWindowProcW)
  {
    // the window procedure was replaced by 7-Zip code
    if (!Qw_SendKey(h, e) || !Qw_SendChar(h, e))
    {
      e->accept();
      return;
    }
  }
  if (OnKey && OnKey(e))
  {
    e->accept();
    return;
  }
  if (e->key() == Qt::Key_Escape)
  {
    e->ignore();
    return;
  }
  QLineEdit::keyPressEvent(e);
}

bool CQwEdit::event(QEvent *e)
{
  if (e->type() == QEvent::KeyPress)
  {
    QKeyEvent *k = static_cast<QKeyEvent *>(e);
    HWND h = Qw_FromWidget(this);
    if ((k->key() == Qt::Key_Tab || k->key() == Qt::Key_Backtab) && h && h->Proc != DefWindowProcW)
    {
      keyPressEvent(k);
      return true;
    }
  }
  return QLineEdit::event(e);
}

void CQwEdit::SetReadOnlyLook()
{
  if (g_QwTheme.Native)
    return; // the style draws it
  QPalette pal = palette();
  pal.setColor(QPalette::Active, QPalette::Base, isReadOnly() ? QColor(0xF0, 0xF0, 0xF0) : QColor(Qt::white));
  pal.setColor(QPalette::Inactive, QPalette::Base, isReadOnly() ? QColor(0xF0, 0xF0, 0xF0) : QColor(Qt::white));
  setPalette(pal);
}

// ---------- combobox ----------

CQwCombo::CQwCombo(QWidget *parent, unsigned style): QComboBox(parent), IsSorted((style & CBS_SORT) != 0), TextWasEdited(false)
{
  setEditable((style & 3) == CBS_DROPDOWN);
  setInsertPolicy(QComboBox::NoInsert);
  setMaxVisibleItems(30);
  setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
  setAttribute(Qt::WA_Hover);
  if (isEditable())
  {
    setCompleter(NULL);
    connect(lineEdit(), &QLineEdit::textEdited, this, [this]()
    {
      TextWasEdited = true;
      Qw_Command(Qw_FromWidget(this), CBN_EDITCHANGE);
    });
  }
  connect(this, &QComboBox::activated, this, [this](int)
  {
    TextWasEdited = false;
    HWND h = Qw_FromWidget(this);
    Qw_Command(h, CBN_SELENDOK);
    Qw_Command(h, CBN_SELCHANGE);
  });
}

void CQwCombo::showPopup()
{
  Qw_Command(Qw_FromWidget(this), CBN_DROPDOWN);
  QComboBox::showPopup();
}

void CQwCombo::hidePopup()
{
  QComboBox::hidePopup();
  Qw_Command(Qw_FromWidget(this), CBN_CLOSEUP);
}

void CQwCombo::wheelEvent(QWheelEvent *e)
{
  if (hasFocus())
    QComboBox::wheelEvent(e);
  else
    e->ignore();
}

void CQwCombo::keyPressEvent(QKeyEvent *e)
{
  if (e->key() == Qt::Key_F4 && !(e->modifiers() & Qt::AltModifier))
  {
    showPopup();
    return;
  }
  if (e->key() == Qt::Key_Escape || e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter)
  {
    e->ignore();
    return;
  }
  QComboBox::keyPressEvent(e);
}

// ---------- functions ----------

QString Qw_GetText(HWND h)
{
  if (!Qw_IsAlive(h))
    return QString();
  QWidget *w = h->W;
  switch (h->Kind)
  {
    case kQw_Button: return static_cast<CQwButton *>(w)->text();
    case kQw_Static:
    case kQw_Icon: return static_cast<CStaticText *>(w)->Text;
    case kQw_Edit:
      if (CMemo *m = dynamic_cast<CMemo *>(w))
        return m->toPlainText();
      return static_cast<QLineEdit *>(w)->text();
    case kQw_Combo:
    case kQw_ComboEx: return static_cast<QComboBox *>(w)->currentText();
    default: return w->windowTitle();
  }
}

void Qw_SetText(HWND h, const QString &s0)
{
  if (!Qw_IsAlive(h))
    return;
  QString s = s0;
  s.remove(QLatin1Char('\r'));
  QWidget *w = h->W;
  switch (h->Kind)
  {
    case kQw_Button: static_cast<CQwButton *>(w)->setText(s); break;
    case kQw_Static:
    case kQw_Icon:
    {
      CStaticText *t = static_cast<CStaticText *>(w);
      if (t->Text != s)
      {
        t->Text = s;
        t->update();
      }
      break;
    }
    case kQw_Edit:
      if (CMemo *m = dynamic_cast<CMemo *>(w))
        m->setPlainText(s);
      else
      {
        QLineEdit *e = static_cast<QLineEdit *>(w);
        s.replace(QLatin1Char('\n'), QLatin1Char(' '));
        const bool changed = (e->text() != s);
        e->setText(s);
        e->setCursorPosition(0);
        if (!changed)
          Qw_Command(h, EN_CHANGE); // Windows sends it for same text also
      }
      break;
    case kQw_ComboEx:
    {
      QComboBox *c = static_cast<QComboBox *>(w);
      c->setEditText(s);
      Qw_ComboExTextWasSet(h);
      break;
    }
    case kQw_Combo:
    {
      CQwCombo *c = static_cast<CQwCombo *>(w);
      if (c->isEditable())
      {
        c->setEditText(s);
        c->lineEdit()->setCursorPosition(0);
        c->TextWasEdited = (c->currentIndex() < 0 || c->itemText(c->currentIndex()) != s);
      }
      break;
    }
    case kQw_Rebar:
    case kQw_Toolbar:
    case kQw_List:
    case kQw_Status:
      break;
    default: w->setWindowTitle(s);
  }
}

static LRESULT ComboProc(CQwCombo *c, UINT msg, WPARAM w, LPARAM l)
{
  const int i = (int)(INT_PTR)w;
  const bool isGood = i >= 0 && i < c->count();
  switch (msg)
  {
    case CB_ADDSTRING:
    {
      const QString s = Qw_Str((const wchar_t *)l);
      int pos = c->count();
      if (c->IsSorted)
        for (pos = 0; pos < c->count(); pos++)
          if (s.compare(c->itemText(pos), Qt::CaseInsensitive) < 0)
            break;
      const int sel = c->currentIndex();
      const QString text = c->isEditable() ? c->currentText() : QString();
      c->insertItem(pos, s, QVariant((qlonglong)0));
      // Qt selects the first item automatically
      if (sel < 0)
      {
        c->setCurrentIndex(-1);
        if (c->isEditable())
          c->setEditText(text);
      }
      return pos;
    }
    case CB_GETCOUNT: return c->count();
    case CB_GETCURSEL: return c->TextWasEdited ? CB_ERR : c->currentIndex();
    case CB_SETCURSEL:
      c->TextWasEdited = false;
      if (!isGood)
      {
        c->setCurrentIndex(-1);
        if (c->isEditable())
          c->setEditText(QString());
        return CB_ERR;
      }
      c->setCurrentIndex(i);
      if (c->isEditable())
      {
        c->setEditText(c->itemText(i));
        c->lineEdit()->setCursorPosition(0);
      }
      return i;
    case CB_GETLBTEXTLEN: return isGood ? (LRESULT)c->itemText(i).toStdWString().size() : CB_ERR;
    case CB_GETLBTEXT:
    {
      if (!isGood)
        return CB_ERR;
      const QString s = c->itemText(i);
      return Qw_CopyStr(s, (wchar_t *)l, (int)s.toStdWString().size() + 1);
    }
    case CB_RESETCONTENT:
      c->clear();
      if (c->isEditable())
        c->setEditText(QString());
      c->TextWasEdited = false;
      return 0;
    case CB_GETITEMDATA: return isGood ? (LRESULT)c->itemData(i).toLongLong() : CB_ERR;
    case CB_SETITEMDATA:
      if (!isGood)
        return CB_ERR;
      c->setItemData(i, QVariant((qlonglong)l));
      return 0;
    case CB_SHOWDROPDOWN:
      if (w)
        c->showPopup();
      else
        c->hidePopup();
      return TRUE;
  }
  return 0;
}

bool Qw_ControlProc(HWND h, UINT msg, WPARAM w, LPARAM l, LRESULT &result)
{
  QWidget *widget = h->W;
  if (msg == WM_SETFONT)
  {
    if (w)
      widget->setFont(*(const QFont *)w);
    return true;
  }
  switch (h->Kind)
  {
    case kQw_Button:
    {
      if (msg == BM_SETSTYLE)
      {
        CQwButton *b = static_cast<CQwButton *>(widget);
        if (b->Type == BS_PUSHBUTTON)
        {
          b->IsDefault = ((w & 0xF) == BS_DEFPUSHBUTTON);
          Qw_UpdateDefaultButtons(b);
        }
        return true;
      }
      break;
    }
    case kQw_Icon:
    case kQw_Static:
    {
      CStaticText *t = static_cast<CStaticText *>(widget);
      if (msg == STM_SETICON || msg == STM_SETIMAGE)
      {
        result = (LRESULT)t->IconHandle;
        t->IconHandle = (HICON)(msg == STM_SETICON ? (LPARAM)w : l);
        t->update();
        return true;
      }
      if (msg == STM_GETICON || msg == STM_GETIMAGE)
      {
        result = (LRESULT)t->IconHandle;
        return true;
      }
      break;
    }
    case kQw_Edit:
    {
      QLineEdit *e = qobject_cast<QLineEdit *>(widget);
      if (msg == EM_SETSEL)
      {
        const int a = (int)(INT_PTR)w;
        const int b = (int)l;
        if (e)
        {
          if (a < 0)
            e->deselect();
          else
            e->setSelection(a, b < 0 ? (int)e->text().size() : b - a);
        }
        else if (CMemo *m = dynamic_cast<CMemo *>(widget))
        {
          if (a >= 0 && b < 0)
            m->selectAll();
          else
          {
            QTextCursor c = m->textCursor();
            c.setPosition(qMax(a, 0));
            c.setPosition(qMax(b, 0), QTextCursor::KeepAnchor);
            m->setTextCursor(c);
          }
        }
        return true;
      }
      if (msg == EM_SETPASSWORDCHAR && e)
      {
        e->setEchoMode(w ? QLineEdit::Password : QLineEdit::Normal);
        return true;
      }
      break;
    }
    case kQw_Combo:
      if (msg >= CB_ADDSTRING && msg <= CB_SETITEMDATA)
      {
        result = ComboProc(static_cast<CQwCombo *>(widget), msg, w, l);
        return true;
      }
      break;
    case kQw_Progress:
    {
      CProgress *p = static_cast<CProgress *>(widget);
      if (msg == PBM_SETPOS)
      {
        result = (LRESULT)p->Pos;
        p->Pos = (int)(unsigned)w;
        p->update();
        return true;
      }
      if (msg == PBM_SETRANGE32)
      {
        p->Min = (int)(unsigned)w;
        p->Max = (int)(unsigned)l;
        p->update();
        return true;
      }
      break;
    }
    case kQw_UpDown:
    {
      CUpDown *u = static_cast<CUpDown *>(widget);
      if (msg == UDM_SETRANGE)
      {
        u->Max = (int)(short)LOWORD(l);
        u->Min = (int)(short)HIWORD(l);
        return true;
      }
      if (msg == UDM_SETPOS)
      {
        result = u->Pos;
        u->SetPos((int)(short)LOWORD(l));
        return true;
      }
      if (msg == UDM_GETPOS)
      {
        bool ok = true;
        const int v = u->GetPos(ok);
        result = MAKELONG(v, ok ? 0 : 1);
        return true;
      }
      break;
    }
    default: break;
  }
  return false;
}

HWND Qw_CreateControl(const QString &className, const QString &text, LONG_PTR style, LONG_PTR,
    const QRect &rect, HWND parent, int id)
{
  QWidget *parentWidget = Qw_IsAlive(parent) ? parent->Client.data() : NULL;
  if (!parentWidget)
    return NULL;
  const unsigned st = (unsigned)style;
  const bool tab = (st & WS_TABSTOP) != 0;
  HWND h = NULL;
  QWidget *w = NULL;
  QRect r = rect;
  EQwKind kind = kQw_Static;

  if (className == QLatin1String("Button"))
  {
    CQwButton *b = new CQwButton(parentWidget, st);
    b->setText(text);
    w = b;
    kind = kQw_Button;
    if (b->Type == BS_GROUPBOX)
    {
      b->setAttribute(Qt::WA_TransparentForMouseEvents);
      b->setFocusPolicy(Qt::NoFocus);
      b->lower();
    }
    else
      // auto radio buttons get WS_TABSTOP in Windows automatically
      b->setFocusPolicy(tab || b->Type == BS_AUTORADIOBUTTON ? Qt::StrongFocus : Qt::ClickFocus);
  }
  else if (className == QLatin1String("Static"))
  {
    CStaticText *t = new CStaticText(parentWidget, st);
    t->Text = text;
    w = t;
    if ((st & 0x1F) == SS_ICON)
    {
      kind = kQw_Icon;
      if (st & SS_REALSIZEIMAGE)
      {
        t->Icon = Qw_LogoPixmap();
        r.setSize(t->Icon.size());
      }
    }
  }
  else if (className == QLatin1String("Edit"))
  {
    kind = kQw_Edit;
    if (st & ES_MULTILINE)
    {
      CMemo *m = new CMemo(parentWidget);
      m->setTabChangesFocus(true);
      m->setReadOnly((st & ES_READONLY) != 0);
      if (st & ES_READONLY)
      {
        QPalette pal = m->palette();
        pal.setColor(QPalette::Base, g_QwTheme.Native ? g_QwTheme.Window : QColor(0xF0, 0xF0, 0xF0));
        m->setPalette(pal);
        m->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
      }
      m->WantReturn = (st & ES_WANTRETURN) != 0;
      m->setLineWrapMode(st & ES_AUTOHSCROLL ? QPlainTextEdit::NoWrap : QPlainTextEdit::WidgetWidth);
      m->setVerticalScrollBarPolicy(st & WS_VSCROLL ? Qt::ScrollBarAlwaysOn : Qt::ScrollBarAlwaysOff);
      m->setHorizontalScrollBarPolicy(st & WS_HSCROLL ? Qt::ScrollBarAlwaysOn : Qt::ScrollBarAlwaysOff);
      m->document()->setDocumentMargin(2);
      m->setPlainText(text);
      w = m;
      QObject::connect(m, &QPlainTextEdit::textChanged, m, [m]() { Qw_Command(Qw_FromWidget(m), EN_CHANGE); });
    }
    else
    {
      CQwEdit *e = new CQwEdit(parentWidget);
      e->setMaxLength(1 << 20);
      e->setReadOnly((st & ES_READONLY) != 0);
      e->setFrame((st & WS_BORDER) != 0);
      e->SetReadOnlyLook();
      if (st & ES_PASSWORD)
        e->setEchoMode(QLineEdit::Password);
      if (st & ES_CENTER)
        e->setAlignment(Qt::AlignCenter);
      if (st & ES_NUMBER)
        e->setValidator(new CDigitsValidator(e));
      e->setText(text);
      w = e;
      QObject::connect(e, &QLineEdit::textChanged, e, [e]() { Qw_Command(Qw_FromWidget(e), EN_CHANGE); });
    }
    w->setFocusPolicy(tab ? Qt::StrongFocus : Qt::ClickFocus);
  }
  else if (className == QLatin1String("ComboBox"))
  {
    kind = kQw_Combo;
    CQwCombo *c = new CQwCombo(parentWidget, st);
    w = c;
    c->setFocusPolicy(tab ? Qt::StrongFocus : Qt::ClickFocus);
    r.setHeight(g_QwTheme.Native ? Qw_UnitsY(14) : c->fontMetrics().height() + 8);
  }
  else if (className == QLatin1String("msctls_progress32"))
  {
    kind = kQw_Progress;
    w = new CProgress(parentWidget);
  }
  else if (className == QLatin1String("msctls_updown32"))
  {
    kind = kQw_UpDown;
    CUpDown *u = new CUpDown(parentWidget);
    w = u;
    HWND buddy = parent->Children.isEmpty() ? NULL : parent->Children.last();
    if (buddy && buddy->Kind == kQw_Edit)
      u->SetBuddy(buddy->W);
    r = u->geometry();
  }
  else if (className == QLatin1String("SysListView32"))
  {
    h = Qw_CreateList(parentWidget, parent, id, style);
    h->W->setGeometry(rect);
    return h;
  }
  else
  {
    qWarning("unknown class: %s", qPrintable(className));
    return NULL;
  }

  h = Qw_NewHandle(kind, w, parent, id, style);
  w->setGeometry(r);
  if (st & WS_DISABLED)
    w->setEnabled(false);
  return h;
}

// the button that has focus is shown as default button in Windows
void Qw_UpdateDefaultButtons(QWidget *w)
{
  const QWidget *top = w->window();
  const QWidget *focus = top->focusWidget();
  const CQwButton *focused = dynamic_cast<const CQwButton *>(focus);
  if (focused && focused->Type != BS_PUSHBUTTON)
    focused = NULL;
  for (QWidget *c: top->findChildren<QWidget *>())
    if (CQwButton *b = dynamic_cast<CQwButton *>(c))
      if (b->Type == BS_PUSHBUTTON)
      {
        const bool look = focused ? (focused == b) : b->IsDefault;
        if (look != b->LooksDefault)
        {
          b->LooksDefault = look;
          b->update();
        }
      }
}

BOOL CheckDlgButton(HWND h, int id, UINT state)
{
  QW_GUI(CheckDlgButton(h, id, state))
  HWND b = GetDlgItem(h, id);
  if (!Qw_IsAlive(b) || b->Kind != kQw_Button)
    return FALSE;
  static_cast<CQwButton *>(b->W.data())->setChecked(state != BST_UNCHECKED);
  return TRUE;
}

UINT IsDlgButtonChecked(HWND h, int id)
{
  QW_GUI(IsDlgButtonChecked(h, id))
  HWND b = GetDlgItem(h, id);
  if (!Qw_IsAlive(b) || b->Kind != kQw_Button)
    return BST_UNCHECKED;
  return static_cast<CQwButton *>(b->W.data())->isChecked() ? BST_CHECKED : BST_UNCHECKED;
}

BOOL CheckRadioButton(HWND h, int first, int last, int check)
{
  QW_GUI(CheckRadioButton(h, first, last, check))
  for (int i = first; i <= last; i++)
    CheckDlgButton(h, i, i == check ? BST_CHECKED : BST_UNCHECKED);
  return TRUE;
}
