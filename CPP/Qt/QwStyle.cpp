// QwStyle.cpp : fonts, colors and drawing of standard elements in the style of Windows 10

#include <QtGui/QFontDatabase>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtWidgets/QApplication>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QProxyStyle>
#include <QtWidgets/QStyleFactory>
#include <QtWidgets/QStyleOption>
#include <QtWidgets/QToolTip>

#include "QwImpl.h"
#include "QwControls.h"
#include "QwTheme.h"

bool g_QwShowMnemonics = false;
bool g_QwShowFocus = false;

static const QColor k_Accent(0x00, 0x78, 0xD7);
static const QColor k_Face(0xF0, 0xF0, 0xF0);
static const QColor k_GrayText(0x83, 0x83, 0x83);

static QString g_UiFamily;
static QString g_DialogFamily;

static QString LoadFamily(const char * const *systemNames, const QString &resource)
{
  // the original fonts are used, if user has installed them
  for (; *systemNames; systemNames++)
    if (QFontDatabase::families().contains(QLatin1String(*systemNames)))
      return QLatin1String(*systemNames);
  const int id = QFontDatabase::addApplicationFont(resource);
  const QStringList f = QFontDatabase::applicationFontFamilies(id);
  return f.isEmpty() ? QStringLiteral("Sans Serif") : f[0];
}

static QFont MakeFont(const QString &family)
{
  QFont f(family);
  f.setPixelSize(family.contains(QLatin1String("Tahoma")) ? 11 : 12);
  f.setHintingPreference(QFont::PreferVerticalHinting);
  f.setKerning(false); // GDI does not use kerning
  return f;
}

static QFont MakeNativeFont(const QString &family, double size)
{
  QFont f(family);
  f.setPointSizeF(size);
  return f;
}

QFont Qw_FontUi() { return g_QwTheme.Native ? MakeNativeFont(g_QwTheme.UiFamily, g_QwTheme.UiSize) : MakeFont(g_UiFamily); }
QFont Qw_FontDialog() { return g_QwTheme.Native ? MakeNativeFont(g_QwTheme.UiFamily, Qw_DialogFontSize()) : MakeFont(g_DialogFamily); }

QFont Qw_FontFixed()
{
  if (g_QwTheme.Native)
    return MakeNativeFont(g_QwTheme.FixedFamily, g_QwTheme.FixedSize);
  QFont f = QFontDatabase::systemFont(QFontDatabase::FixedFont);
  f.setPixelSize(12);
  return f;
}

HFONT CreateFontIndirect(const LOGFONT *lf)
{
  QFont *f = new QFont(Qw_FontFixed());
  const QString name = Qw_Str(lf->lfFaceName);
  if (!name.isEmpty() && QFontDatabase::families().contains(name))
    f->setFamily(name);
  const int size = qAbs((int)lf->lfHeight);
  if (size > 0 && !g_QwTheme.Native)
    f->setPixelSize(size);
  return (HFONT)f;
}

void Qw_DrawFocusRect(QPainter *p, const QRect &r)
{
  if (r.width() < 2 || r.height() < 2)
    return;
  if (g_QwTheme.Native)
  {
    Qw_NativeFocus(p, r, 4);
    return;
  }
  const QColor color(0x60, 0x60, 0x60);
  for (int x = r.left(); x <= r.right(); x += 2)
    p->fillRect(x, r.top(), 1, 1, color);
  for (int y = r.top(); y <= r.bottom(); y += 2)
    p->fillRect(r.left(), y, 1, 1, color);
  for (int x = r.left() + ((r.height() - 1) & 1); x <= r.right(); x += 2)
    p->fillRect(x, r.bottom(), 1, 1, color);
  for (int y = r.top() + ((r.width() - 1) & 1); y <= r.bottom(); y += 2)
    p->fillRect(r.right(), y, 1, 1, color);
}

void Qw_DrawArrow(QPainter *p, const QRect &r, bool down, const QColor &color)
{
  // the size of arrow depends from the height
  const double h = qMin(4.0, r.height() / 4.0);
  const QPointF c(r.x() + r.width() / 2.0, r.y() + r.height() / 2.0);
  const double d = down ? h / 2 : -h / 2;
  QPainterPath path;
  path.moveTo(c.x() - h, c.y() - d);
  path.lineTo(c.x(), c.y() + d);
  path.lineTo(c.x() + h, c.y() - d);
  p->save();
  p->setRenderHint(QPainter::Antialiasing);
  p->setPen(g_QwTheme.Native ? QPen(color, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin) : QPen(color, 1.1));
  p->setBrush(Qt::NoBrush);
  p->drawPath(path);
  p->restore();
}

namespace {

class CStyle: public QProxyStyle
{
public:
  CStyle(): QProxyStyle(QStyleFactory::create(QStringLiteral("Fusion"))) {}

  int pixelMetric(PixelMetric m, const QStyleOption *o, const QWidget *w) const override
  {
    switch (m)
    {
      case PM_ScrollBarExtent: return 17;
      case PM_ScrollBarSliderMin: return 17;
      case PM_DefaultFrameWidth:
        return 1;
      case PM_ComboBoxFrameWidth: return 1;
      case PM_MenuPanelWidth: return 1;
      case PM_MenuHMargin: return 2;
      case PM_MenuVMargin: return 2;
      case PM_MenuBarPanelWidth: return 0;
      case PM_MenuBarHMargin:
      case PM_MenuBarVMargin:
      case PM_MenuBarItemSpacing: return 0;
      case PM_SmallIconSize: return 16;
      case PM_ToolTipLabelFrameWidth: return 3;
      case PM_TabBarTabHSpace: return 13;
      case PM_TabBarTabVSpace: return 6;
      case PM_TabBarTabShiftVertical:
      case PM_TabBarTabShiftHorizontal: return 0;
      case PM_TabBarTabOverlap: return 0;
      case PM_TabBarBaseHeight:
      case PM_TabBarBaseOverlap: return 0;
      case PM_SubMenuOverlap: return -3;
      default: break;
    }
    return QProxyStyle::pixelMetric(m, o, w);
  }

  int styleHint(StyleHint h, const QStyleOption *o, const QWidget *w, QStyleHintReturn *r) const override
  {
    switch (h)
    {
      case SH_UnderlineShortcut: return g_QwShowMnemonics;
      case SH_LineEdit_PasswordCharacter: return '*';
      case SH_LineEdit_PasswordMaskDelay: return 0;
      case SH_ComboBox_Popup: return 0;
      case SH_ComboBox_ListMouseTracking: return 1;
      case SH_ComboBox_PopupFrameStyle: return QFrame::Box | QFrame::Plain;
      case SH_MenuBar_AltKeyNavigation: return 1;
      case SH_MenuBar_MouseTracking:
      case SH_Menu_MouseTracking: return 1;
      case SH_Menu_SubMenuPopupDelay: return 300;
      case SH_Menu_AllowActiveAndDisabled: return 1;
      case SH_ItemView_ShowDecorationSelected: return 1;
      case SH_ToolTipLabel_Opacity: return 255;
      case SH_EtchDisabledText: return 0;
      case SH_ScrollBar_LeftClickAbsolutePosition: return 0;
      case SH_ScrollBar_ContextMenu: return 0;
      case SH_Widget_Animate:
      case SH_Widget_Animation_Duration: return 0;
      default: break;
    }
    return QProxyStyle::styleHint(h, o, w, r);
  }

  QSize sizeFromContents(ContentsType t, const QStyleOption *o, const QSize &s, const QWidget *w) const override
  {
    if (t == CT_MenuItem)
      if (const QStyleOptionMenuItem *m = qstyleoption_cast<const QStyleOptionMenuItem *>(o))
      {
        if (m->menuItemType == QStyleOptionMenuItem::Separator)
          return QSize(10, 7);
        int width = s.width() + 34 + 22;
        if (m->text.contains(QLatin1Char('\t')))
          width += 18;
        return QSize(width, qMax(22, s.height() - 4));
      }
    if (t == CT_MenuBarItem)
      return QSize(s.width() + 15, QFontMetrics(w ? w->font() : QFont()).height() + 4);
    return QProxyStyle::sizeFromContents(t, o, s, w);
  }

  void drawPrimitive(PrimitiveElement e, const QStyleOption *o, QPainter *p, const QWidget *w) const override
  {
    switch (e)
    {
      case PE_PanelLineEdit:
        if (const QStyleOptionFrame *f = qstyleoption_cast<const QStyleOptionFrame *>(o))
        {
          p->fillRect(o->rect, (o->state & State_Enabled) ? o->palette.color(QPalette::Base) : k_Face);
          if (f->lineWidth > 0)
            DrawEditFrame(o, p, w);
        }
        return;
      case PE_FrameLineEdit:
        DrawEditFrame(o, p, w);
        return;
      case PE_Frame:
        DrawBorder(p, o->rect, QColor(0x82, 0x87, 0x90));
        return;
      case PE_PanelMenu:
        p->fillRect(o->rect, QColor(0xF2, 0xF2, 0xF2));
        DrawBorder(p, o->rect, QColor(0xCC, 0xCC, 0xCC));
        return;
      case PE_FrameMenu:
        DrawBorder(p, o->rect, QColor(0xCC, 0xCC, 0xCC));
        return;
      case PE_PanelMenuBar:
        return;
      case PE_PanelTipLabel:
        p->fillRect(o->rect, Qt::white);
        DrawBorder(p, o->rect, QColor(0x76, 0x76, 0x76));
        return;
      case PE_FrameFocusRect:
        if (g_QwShowFocus)
          Qw_DrawFocusRect(p, o->rect);
        return;
      case PE_PanelItemViewRow:
        return;
      default: break;
    }
    QProxyStyle::drawPrimitive(e, o, p, w);
  }

  void drawControl(ControlElement e, const QStyleOption *o, QPainter *p, const QWidget *w) const override
  {
    switch (e)
    {
      case CE_MenuBarEmptyArea:
        p->fillRect(o->rect, Qt::white);
        return;
      case CE_MenuBarItem:
        if (const QStyleOptionMenuItem *m = qstyleoption_cast<const QStyleOptionMenuItem *>(o))
        {
          p->fillRect(o->rect, Qt::white);
          const bool sel = (o->state & State_Selected) != 0;
          const bool down = sel && (o->state & State_Sunken);
          if (sel)
          {
            p->fillRect(o->rect, down ? QColor(0x99, 0xD1, 0xFF) : QColor(0xCC, 0xE8, 0xFF));
            p->fillRect(o->rect.adjusted(1, 1, -1, -1), down ? QColor(0xCC, 0xE8, 0xFF) : QColor(0xE5, 0xF3, 0xFF));
          }
          p->setPen(Qt::black);
          p->drawText(o->rect, Qt::AlignCenter | Qt::TextSingleLine
              | (g_QwShowMnemonics ? Qt::TextShowMnemonic : Qt::TextHideMnemonic), m->text);
        }
        return;
      case CE_MenuItem:
        if (const QStyleOptionMenuItem *m = qstyleoption_cast<const QStyleOptionMenuItem *>(o))
          DrawMenuItem(m, p);
        return;
      case CE_MenuEmptyArea:
        return;
      case CE_TabBarTabShape:
        if (const QStyleOptionTab *t = qstyleoption_cast<const QStyleOptionTab *>(o))
        {
          const bool sel = (t->state & State_Selected) != 0;
          const bool hot = (t->state & State_MouseOver) && !sel;
          QRect r = t->rect;
          if (!sel)
            r.adjust(0, 2, 0, 0);
          p->fillRect(r, sel ? Qt::white : hot ? QColor(0xD8, 0xEA, 0xF9) : k_Face);
          p->setPen(hot ? QColor(0x91, 0xC9, 0xF7) : QColor(0xD9, 0xD9, 0xD9));
          p->drawLine(r.left(), r.top(), r.right(), r.top());
          p->drawLine(r.right(), r.top(), r.right(), r.bottom());
          if (sel || t->position == QStyleOptionTab::Beginning || t->position == QStyleOptionTab::OnlyOneTab)
            p->drawLine(r.left(), r.top(), r.left(), r.bottom());
          if (!sel)
            p->drawLine(r.left(), r.bottom(), r.right(), r.bottom());
        }
        return;
      case CE_TabBarTabLabel:
        if (const QStyleOptionTab *t = qstyleoption_cast<const QStyleOptionTab *>(o))
        {
          p->setPen(Qt::black);
          p->drawText(t->rect.adjusted(0, (t->state & State_Selected) ? 0 : 2, 0, 0), Qt::AlignCenter | Qt::TextSingleLine, t->text);
          if ((t->state & State_HasFocus) && g_QwShowFocus)
            Qw_DrawFocusRect(p, t->rect.adjusted(3, 3, -3, -2));
        }
        return;
      case CE_ComboBoxLabel:
        if (const QStyleOptionComboBox *c = qstyleoption_cast<const QStyleOptionComboBox *>(o))
          if (!c->editable)
          {
            const QRect r = c->rect.adjusted(4, 1, -19, -1);
            p->save();
            p->setClipRect(r);
            p->setPen((c->state & State_Enabled) ? QColor(Qt::black) : k_GrayText);
            p->drawText(r.adjusted(0, 0, 200, 0), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, c->currentText);
            p->restore();
            if ((c->state & State_HasFocus) && g_QwShowFocus)
              Qw_DrawFocusRect(p, c->rect.adjusted(3, 3, -3, -3));
          }
        return;
      default: break;
    }
    QProxyStyle::drawControl(e, o, p, w);
  }

  QRect subControlRect(ComplexControl cc, const QStyleOptionComplex *o, SubControl sc, const QWidget *w) const override
  {
    if (cc == CC_ComboBox)
    {
      const QRect r = o->rect;
      switch (sc)
      {
        case SC_ComboBoxArrow: return QRect(r.right() - 17, r.y(), 18, r.height());
        case SC_ComboBoxEditField: return r.adjusted(2, 1, -18, -1);
        case SC_ComboBoxFrame:
        case SC_ComboBoxListBoxPopup: return r;
        default: break;
      }
    }
    return QProxyStyle::subControlRect(cc, o, sc, w);
  }

  void drawComplexControl(ComplexControl cc, const QStyleOptionComplex *o, QPainter *p, const QWidget *w) const override
  {
    if (cc == CC_ComboBox)
      if (const QStyleOptionComboBox *c = qstyleoption_cast<const QStyleOptionComboBox *>(o))
      {
        const bool enabled = (c->state & State_Enabled) != 0;
        const bool hot = enabled && (c->state & State_MouseOver);
        const bool open = enabled && (c->state & State_On);
        const bool focus = enabled && (c->state & State_HasFocus);
        const QRect r = c->rect;
        if (c->editable)
        {
          const QColor border = !enabled ? QColor(0xCC, 0xCC, 0xCC) : (focus || hot || open) ? k_Accent : QColor(0x7A, 0x7A, 0x7A);
          p->fillRect(r, border);
          p->fillRect(r.adjusted(1, 1, -1, -1), enabled ? QColor(Qt::white) : k_Face);
          const QRect b(r.right() - 17, r.y(), 18, r.height());
          if (hot || open)
          {
            p->fillRect(b, open ? QColor(0x00, 0x54, 0x99) : k_Accent);
            p->fillRect(b.adjusted(1, 1, -1, -1), open ? QColor(0xCC, 0xE4, 0xF7) : QColor(0xE5, 0xF1, 0xFB));
          }
        }
        else
        {
          QColor border(0xAD, 0xAD, 0xAD), face(0xE1, 0xE1, 0xE1);
          if (!enabled)  { border = QColor(0xBF, 0xBF, 0xBF); face = QColor(0xCC, 0xCC, 0xCC); }
          else if (open) { border = QColor(0x00, 0x54, 0x99); face = QColor(0xCC, 0xE4, 0xF7); }
          else if (hot)  { border = k_Accent; face = QColor(0xE5, 0xF1, 0xFB); }
          p->fillRect(r, border);
          p->fillRect(r.adjusted(1, 1, -1, -1), face);
        }
        Qw_DrawArrow(p, QRect(r.right() - 17, r.y(), 17, r.height()), true, enabled ? QColor(0x40, 0x40, 0x40) : QColor(0xA0, 0xA0, 0xA0));
        return;
      }
    if (cc == CC_ScrollBar)
      if (const QStyleOptionSlider *s = qstyleoption_cast<const QStyleOptionSlider *>(o))
      {
        DrawScrollBar(s, p, w);
        return;
      }
    QProxyStyle::drawComplexControl(cc, o, p, w);
  }

private:
  static void DrawBorder(QPainter *p, const QRect &r, const QColor &c)
  {
    p->fillRect(r.x(), r.y(), r.width(), 1, c);
    p->fillRect(r.x(), r.bottom(), r.width(), 1, c);
    p->fillRect(r.x(), r.y(), 1, r.height(), c);
    p->fillRect(r.right(), r.y(), 1, r.height(), c);
  }

  static void DrawEditFrame(const QStyleOption *o, QPainter *p, const QWidget *w)
  {
    // the edit control inside of combobox has no frame
    if (w && qobject_cast<const QComboBox *>(w->parentWidget()))
      return;
    QColor c(0x7A, 0x7A, 0x7A);
    if (w && w->property("labelEdit").toBool()) c = QColor(0x64, 0x64, 0x64);
    else if (!(o->state & State_Enabled)) c = QColor(0xCC, 0xCC, 0xCC);
    else if (o->state & State_HasFocus) c = k_Accent;
    else if (o->state & State_MouseOver) c = QColor(0x17, 0x17, 0x17);
    DrawBorder(p, o->rect, c);
  }

  static void DrawMenuItem(const QStyleOptionMenuItem *m, QPainter *p)
  {
    const QRect r = m->rect;
    p->fillRect(r, QColor(0xF2, 0xF2, 0xF2));
    if (m->menuItemType == QStyleOptionMenuItem::Separator)
    {
      p->fillRect(QRect(r.x() + 31, r.y() + r.height() / 2, r.width() - 31, 1), QColor(0x91, 0x91, 0x91));
      return;
    }
    const bool enabled = (m->state & State_Enabled) != 0;
    if (m->state & State_Selected)
      p->fillRect(r, enabled ? QColor(0x91, 0xC9, 0xF7) : QColor(0xE6, 0xE6, 0xE6));
    const QColor color = enabled ? QColor(Qt::black) : QColor(0x6D, 0x6D, 0x6D);
    const QRect mark(r.x(), r.y(), 28, r.height());
    if (m->checked)
    {
      const QRect box(mark.x() + 1, mark.y(), 22, qMin(22, mark.height()));
      if (!(m->state & State_Selected))
        p->fillRect(box, QColor(0x91, 0xC9, 0xF7));
      p->save();
      p->setRenderHint(QPainter::Antialiasing);
      const QPointF c = QRectF(box).center();
      if (m->checkType == QStyleOptionMenuItem::Exclusive)
      {
        p->setPen(Qt::NoPen);
        p->setBrush(color);
        p->drawEllipse(c, 3.2, 3.2);
      }
      else
      {
        const QPointF pts[3] = { c + QPointF(-4.5, 0), c + QPointF(-1.5, 3), c + QPointF(4.5, -3.5) };
        p->setPen(QPen(color, 1.4));
        p->drawPolyline(pts, 3);
      }
      p->restore();
    }
    else if (!m->icon.isNull())
      m->icon.paint(p, QRect(mark.x() + 4, mark.y() + (mark.height() - 16) / 2, 16, 16));

    p->save();
    p->setFont(m->font);
    p->setPen(color);
    const int flags = Qt::AlignVCenter | Qt::TextSingleLine | Qt::TextDontClip
        | (g_QwShowMnemonics ? Qt::TextShowMnemonic : Qt::TextHideMnemonic);
    const QRect text(r.x() + 34, r.y(), r.width() - 34 - 20, r.height());
    const int tab = (int)m->text.indexOf(QLatin1Char('\t'));
    if (tab >= 0)
      p->drawText(QRect(text.right() - m->reservedShortcutWidth, text.y(), m->reservedShortcutWidth, text.height()),
          flags | Qt::AlignLeft, m->text.mid(tab + 1));
    p->drawText(text, flags | Qt::AlignLeft, tab >= 0 ? m->text.left(tab) : m->text);
    if (m->menuItemType == QStyleOptionMenuItem::SubMenu)
    {
      const double x = r.right() - 11, y = r.y() + r.height() / 2.0;
      p->setRenderHint(QPainter::Antialiasing);
      const QPointF pts[3] = { QPointF(x, y - 3.5), QPointF(x + 3.5, y), QPointF(x, y + 3.5) };
      p->setPen(QPen(color, 1.2));
      p->drawPolyline(pts, 3);
    }
    p->restore();
  }

  void DrawScrollBar(const QStyleOptionSlider *s, QPainter *p, const QWidget *w) const
  {
    p->fillRect(s->rect, k_Face);
    const bool vert = (s->orientation == Qt::Vertical);
    const bool enabled = (s->state & State_Enabled) && s->maximum > s->minimum;
    const SubControl parts[] = { SC_ScrollBarSubLine, SC_ScrollBarAddLine };
    for (int i = 0; i < 2; i++)
    {
      const QRect r = proxy()->subControlRect(CC_ScrollBar, s, parts[i], w);
      const bool active = enabled && (s->activeSubControls & parts[i]);
      const bool down = active && (s->state & State_Sunken);
      if (active)
        p->fillRect(r, down ? QColor(0x60, 0x60, 0x60) : QColor(0xDA, 0xDA, 0xDA));
      const QColor c = !enabled ? QColor(0xBF, 0xBF, 0xBF) : down ? QColor(Qt::white) : QColor(0x60, 0x60, 0x60);
      p->save();
      p->translate(QRectF(r).center());
      p->rotate((vert ? 0 : -90) + (i == 0 ? 180 : 0));
      p->setRenderHint(QPainter::Antialiasing);
      p->setPen(QPen(c, 1.6));
      const QPointF pts[3] = { QPointF(-3.5, -1.7), QPointF(0, 1.8), QPointF(3.5, -1.7) };
      p->drawPolyline(pts, 3);
      p->restore();
    }
    if (!enabled)
      return;
    const QRect t = proxy()->subControlRect(CC_ScrollBar, s, SC_ScrollBarSlider, w);
    const bool active = (s->activeSubControls & SC_ScrollBarSlider) != 0;
    const bool down = active && (s->state & State_Sunken);
    p->fillRect(t, down ? QColor(0x60, 0x60, 0x60) : active ? QColor(0xA6, 0xA6, 0xA6) : QColor(0xCD, 0xCD, 0xCD));
  }
};

}

QStyle *Qw_CreateWindowsStyle() { return new CStyle; }

static QPalette GetPalette()
{
  const CQwTheme &t = g_QwTheme;
  QPalette pal;
  if (t.Native)
  {
    pal = QPalette(t.Text, t.Button, Qw_Mix(t.Window, Qt::white, 0.2), Qw_Mix(t.Window, Qt::black, 0.3), t.Line,
        t.Text, Qt::white, t.Base, t.Window);
    pal.setColor(QPalette::AlternateBase, Qw_Mix(t.Base, t.Text, 0.03));
    pal.setColor(QPalette::Highlight, t.Accent);
    pal.setColor(QPalette::HighlightedText, t.AccentText);
    pal.setColor(QPalette::ToolTipBase, QColor(0x30, 0x30, 0x30));
    pal.setColor(QPalette::ToolTipText, Qt::white);
    pal.setColor(QPalette::Link, t.Link);
    pal.setColor(QPalette::PlaceholderText, t.Gray);
    for (const QPalette::ColorRole r: { QPalette::Text, QPalette::WindowText, QPalette::ButtonText })
      pal.setColor(QPalette::Disabled, r, t.Gray);
    pal.setColor(QPalette::Disabled, QPalette::Base, t.Window);
    return pal;
  }
  pal.setColor(QPalette::Window, k_Face);
  pal.setColor(QPalette::WindowText, Qt::black);
  pal.setColor(QPalette::Base, Qt::white);
  pal.setColor(QPalette::AlternateBase, QColor(0xF5, 0xF5, 0xF5));
  pal.setColor(QPalette::Text, Qt::black);
  pal.setColor(QPalette::Button, k_Face);
  pal.setColor(QPalette::ButtonText, Qt::black);
  pal.setColor(QPalette::BrightText, Qt::white);
  pal.setColor(QPalette::Highlight, k_Accent);
  pal.setColor(QPalette::HighlightedText, Qt::white);
  pal.setColor(QPalette::ToolTipBase, Qt::white);
  pal.setColor(QPalette::ToolTipText, QColor(0x57, 0x57, 0x57));
  pal.setColor(QPalette::Link, QColor(0x00, 0x66, 0xCC));
  pal.setColor(QPalette::PlaceholderText, QColor(0x80, 0x80, 0x80));
  pal.setColor(QPalette::Light, Qt::white);
  pal.setColor(QPalette::Midlight, QColor(0xE3, 0xE3, 0xE3));
  pal.setColor(QPalette::Mid, QColor(0xA0, 0xA0, 0xA0));
  pal.setColor(QPalette::Dark, QColor(0xA0, 0xA0, 0xA0));
  pal.setColor(QPalette::Shadow, QColor(0x69, 0x69, 0x69));
  const QPalette::ColorRole roles[] = { QPalette::Text, QPalette::WindowText, QPalette::ButtonText };
  for (const QPalette::ColorRole r: roles)
    pal.setColor(QPalette::Disabled, r, k_GrayText);
  pal.setColor(QPalette::Disabled, QPalette::Base, k_Face);
  return pal;
}

void Qw_ApplyStyle()
{
  const QPalette pal = GetPalette();
  static int s_StyleIsNative = -1;
  if (s_StyleIsNative != (int)g_QwTheme.Native)
  {
    s_StyleIsNative = (int)g_QwTheme.Native;
    QApplication::setStyle(g_QwTheme.Native ? Qw_CreateNativeStyle() : Qw_CreateWindowsStyle());
  }
  QApplication::setPalette(pal);
  QToolTip::setPalette(pal);
  QToolTip::setFont(Qw_FontUi());
  QApplication::setFont(Qw_FontUi());
  QApplication::setFont(Qw_FontUi(), "QMenu");
  QApplication::setFont(Qw_FontUi(), "QMenuBar");
}

void Qw_InitStyle()
{
  static const char * const k_Ui[] = { "Segoe UI", NULL };
  static const char * const k_Dialog[] = { "Tahoma", "Microsoft Sans Serif", NULL };
  g_UiFamily = LoadFamily(k_Ui, QStringLiteral(":/fonts/selawk.ttf"));
  g_DialogFamily = LoadFamily(k_Dialog, QStringLiteral(":/fonts/tahoma.ttf"));
  Qw_LoadTheme();
  Qw_ApplyStyle();
  Qw_WatchDesktop();
}
