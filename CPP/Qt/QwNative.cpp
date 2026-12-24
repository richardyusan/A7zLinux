// QwNative.cpp : drawing of standard elements in the style of Linux desktop (Yaru / Adwaita)

#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMenu>
#include <QtWidgets/QProxyStyle>
#include <QtWidgets/QStyleFactory>
#include <QtWidgets/QStyleOption>

#include "QwImpl.h"
#include "QwControls.h"
#include "QwTheme.h"

static const int k_ScrollBarSize = 14;
static const int k_MenuTextPos = 34;

void Qw_NativeBox(QPainter *p, const QRectF &r, const QColor &fill, const QColor &border, double radius, double borderWidth)
{
  p->save();
  p->setRenderHint(QPainter::Antialiasing);
  if (border.isValid())
  {
    const double d = borderWidth / 2;
    p->setPen(QPen(border, borderWidth));
    p->setBrush(fill.isValid() ? QBrush(fill) : QBrush(Qt::NoBrush));
    p->drawRoundedRect(r.adjusted(d, d, -d, -d), radius - d, radius - d);
  }
  else
  {
    p->setPen(Qt::NoPen);
    p->setBrush(fill);
    p->drawRoundedRect(r, radius, radius);
  }
  p->restore();
}

void Qw_NativeFocus(QPainter *p, const QRect &r, double radius)
{
  QColor c = g_QwTheme.Accent;
  c.setAlphaF(0.7f);
  Qw_NativeBox(p, r, QColor(), c, radius, 2);
}

void Qw_NativeField(QPainter *p, const QRect &r, bool enabled, bool focus, bool readOnly)
{
  const CQwTheme &t = g_QwTheme;
  const QColor fill = enabled && !readOnly ? t.Base : t.Window;
  if (focus)
    Qw_NativeBox(p, r, fill, t.Accent, kQw_Radius, 2);
  else
    Qw_NativeBox(p, r, fill, enabled ? Qw_Mix(t.Window, t.Text, 0.22) : t.Line);
}

void Qw_NativeCheck(QPainter *p, const QRect &r, bool radio, bool checked, bool enabled, bool hot, bool down)
{
  const CQwTheme &t = g_QwTheme;
  const double radius = radio ? r.height() / 2.0 : 4;
  QColor fill = down ? t.ButtonDown : hot ? t.Hot : t.Base;
  QColor border = Qw_Mix(t.Window, t.Text, 0.35);
  if (checked)
  {
    fill = down ? Qw_Mix(t.Accent, Qt::black, 0.15) : hot ? Qw_Mix(t.Accent, Qt::white, 0.12) : t.Accent;
    border = QColor();
  }
  if (!enabled)
  {
    fill = checked ? Qw_Mix(t.Window, t.Text, 0.25) : t.Window;
    border = checked ? QColor() : t.Line;
  }
  Qw_NativeBox(p, r, fill, border, radius);
  if (!checked)
    return;
  const QColor mark = enabled ? t.AccentText : t.Window;
  const double s = r.height() / 16.0;
  p->save();
  p->setRenderHint(QPainter::Antialiasing);
  p->translate(r.x(), r.y());
  if (radio)
  {
    p->setPen(Qt::NoPen);
    p->setBrush(mark);
    p->drawEllipse(QPointF(8 * s, 8 * s), 3 * s, 3 * s);
  }
  else
  {
    const QPointF pts[3] = { QPointF(4 * s, 8.2 * s), QPointF(7 * s, 11 * s), QPointF(12 * s, 5 * s) };
    p->setPen(QPen(mark, 1.8 * s, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p->setBrush(Qt::NoBrush);
    p->drawPolyline(pts, 3);
  }
  p->restore();
}

namespace {

class CNativeStyle: public QProxyStyle
{
public:
  CNativeStyle(): QProxyStyle(QStyleFactory::create(QStringLiteral("Fusion"))) {}

  int pixelMetric(PixelMetric m, const QStyleOption *o, const QWidget *w) const override
  {
    switch (m)
    {
      case PM_ScrollBarExtent: return k_ScrollBarSize;
      case PM_ScrollBarSliderMin: return 32;
      case PM_DefaultFrameWidth: return qobject_cast<const QLineEdit *>(w) ? 5 : 1;
      case PM_ComboBoxFrameWidth: return 1;
      case PM_MenuPanelWidth: return 1;
      case PM_MenuHMargin:
      case PM_MenuVMargin: return 5;
      case PM_MenuBarPanelWidth: return 0;
      case PM_MenuBarHMargin:
      case PM_MenuBarVMargin: return 3;
      case PM_MenuBarItemSpacing: return 2;
      case PM_SmallIconSize: return 16;
      case PM_ToolTipLabelFrameWidth: return 6;
      case PM_TabBarTabHSpace: return 24;
      case PM_TabBarTabVSpace: return 12;
      case PM_TabBarTabShiftVertical:
      case PM_TabBarTabShiftHorizontal:
      case PM_TabBarTabOverlap:
      case PM_TabBarBaseHeight:
      case PM_TabBarBaseOverlap: return 0;
      case PM_SubMenuOverlap: return -4;
      default: break;
    }
    return QProxyStyle::pixelMetric(m, o, w);
  }

  int styleHint(StyleHint h, const QStyleOption *o, const QWidget *w, QStyleHintReturn *r) const override
  {
    switch (h)
    {
      case SH_UnderlineShortcut: return g_QwShowMnemonics;
      case SH_LineEdit_PasswordMaskDelay: return 0;
      case SH_ComboBox_Popup: return 0;
      case SH_ComboBox_ListMouseTracking: return 1;
      case SH_ComboBox_PopupFrameStyle: return QFrame::Box | QFrame::Plain;
      case SH_MenuBar_AltKeyNavigation:
      case SH_MenuBar_MouseTracking:
      case SH_Menu_MouseTracking: return 1;
      case SH_Menu_SubMenuPopupDelay: return 200;
      case SH_Menu_AllowActiveAndDisabled: return 0;
      case SH_ItemView_ShowDecorationSelected: return 1;
      case SH_ToolTipLabel_Opacity: return 255;
      case SH_EtchDisabledText: return 0;
      case SH_ScrollBar_LeftClickAbsolutePosition: return 1;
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
          return QSize(10, 9);
        int width = s.width() + k_MenuTextPos + 26;
        if (m->text.contains(QLatin1Char('\t')))
          width += 24;
        return QSize(width, m->fontMetrics.height() + 9);
      }
    if (t == CT_MenuBarItem)
      return QSize(s.width() + 18, QFontMetrics(w ? w->font() : QFont()).height() + 8);
    return QProxyStyle::sizeFromContents(t, o, s, w);
  }

  void drawPrimitive(PrimitiveElement e, const QStyleOption *o, QPainter *p, const QWidget *w) const override
  {
    const CQwTheme &t = g_QwTheme;
    const bool enabled = (o->state & State_Enabled) != 0;
    switch (e)
    {
      case PE_PanelLineEdit:
        if (const QStyleOptionFrame *f = qstyleoption_cast<const QStyleOptionFrame *>(o))
        {
          if (f->lineWidth > 0 && !(w && qobject_cast<const QComboBox *>(w->parentWidget())))
            Qw_NativeField(p, o->rect, enabled, enabled && (o->state & State_HasFocus) && !(o->state & State_ReadOnly),
                (o->state & State_ReadOnly) != 0);
          else if (!(w && qobject_cast<const QComboBox *>(w->parentWidget())))
            p->fillRect(o->rect, o->palette.color(QPalette::Base));
        }
        return;
      case PE_FrameLineEdit: return;
      case PE_Frame:
      {
        QColor c = t.Line;
        if (w && w->property("labelEdit").toBool())
          c = t.Accent;
        p->fillRect(o->rect.x(), o->rect.y(), o->rect.width(), 1, c);
        p->fillRect(o->rect.x(), o->rect.bottom(), o->rect.width(), 1, c);
        p->fillRect(o->rect.x(), o->rect.y(), 1, o->rect.height(), c);
        p->fillRect(o->rect.right(), o->rect.y(), 1, o->rect.height(), c);
        return;
      }
      case PE_PanelMenu:
        if (w && w->testAttribute(Qt::WA_TranslucentBackground))
          Qw_NativeBox(p, o->rect, t.Popup, t.Line, 10);
        else
        {
          p->fillRect(o->rect, t.Line);
          p->fillRect(o->rect.adjusted(1, 1, -1, -1), t.Popup);
        }
        return;
      case PE_FrameMenu:
      case PE_PanelMenuBar: return;
      case PE_PanelTipLabel:
        p->fillRect(o->rect, QColor(0x30, 0x30, 0x30));
        return;
      case PE_FrameFocusRect:
        if (g_QwShowFocus)
          Qw_NativeFocus(p, o->rect);
        return;
      case PE_PanelItemViewRow: return;
      case PE_PanelButtonCommand:
        // the buttons of standard Qt dialogs
        Qw_NativeBox(p, o->rect, !enabled ? t.Hot : (o->state & State_Sunken) ? t.ButtonDown
            : (o->state & State_MouseOver) ? t.ButtonHot : t.Button, QColor());
        return;
      default: break;
    }
    QProxyStyle::drawPrimitive(e, o, p, w);
  }

  void drawControl(ControlElement e, const QStyleOption *o, QPainter *p, const QWidget *w) const override
  {
    const CQwTheme &t = g_QwTheme;
    switch (e)
    {
      case CE_MenuBarEmptyArea:
        p->fillRect(o->rect, t.Window);
        return;
      case CE_MenuBarItem:
        if (const QStyleOptionMenuItem *m = qstyleoption_cast<const QStyleOptionMenuItem *>(o))
        {
          p->fillRect(o->rect, t.Window);
          if (o->state & State_Selected)
            Qw_NativeBox(p, o->rect, (o->state & State_Sunken) ? t.Down : t.Hot, QColor());
          p->setPen(t.Text);
          p->drawText(o->rect, Qt::AlignCenter | Qt::TextSingleLine
              | (g_QwShowMnemonics ? Qt::TextShowMnemonic : Qt::TextHideMnemonic), m->text);
        }
        return;
      case CE_MenuItem:
        if (const QStyleOptionMenuItem *m = qstyleoption_cast<const QStyleOptionMenuItem *>(o))
          DrawMenuItem(m, p);
        return;
      case CE_MenuEmptyArea: return;
      case CE_TabBarTabShape:
        if (const QStyleOptionTab *tab = qstyleoption_cast<const QStyleOptionTab *>(o))
        {
          const bool sel = (tab->state & State_Selected) != 0;
          if (!sel && (tab->state & State_MouseOver))
            Qw_NativeBox(p, tab->rect.adjusted(1, 1, -1, -5), t.Hot, QColor());
          if (sel)
            p->fillRect(QRect(tab->rect.x() + 4, tab->rect.bottom() - 2, tab->rect.width() - 8, 3), t.Accent);
        }
        return;
      case CE_TabBarTabLabel:
        if (const QStyleOptionTab *tab = qstyleoption_cast<const QStyleOptionTab *>(o))
        {
          const bool sel = (tab->state & State_Selected) != 0;
          p->setPen(sel ? t.Text : Qw_Mix(t.Text, t.Window, 0.3));
          p->drawText(tab->rect.adjusted(0, 0, 0, -3), Qt::AlignCenter | Qt::TextSingleLine, tab->text);
          if ((tab->state & State_HasFocus) && g_QwShowFocus)
            Qw_NativeFocus(p, tab->rect.adjusted(2, 2, -2, -6));
        }
        return;
      case CE_ComboBoxLabel:
        if (const QStyleOptionComboBox *c = qstyleoption_cast<const QStyleOptionComboBox *>(o))
          if (!c->editable)
          {
            const QRect r = c->rect.adjusted(9, 1, -24, -1);
            p->save();
            p->setPen((c->state & State_Enabled) ? t.Text : t.Gray);
            p->drawText(r, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine,
                p->fontMetrics().elidedText(c->currentText, Qt::ElideRight, r.width()));
            p->restore();
          }
        return;
      default: break;
    }
    QProxyStyle::drawControl(e, o, p, w);
  }

  QRect subControlRect(ComplexControl cc, const QStyleOptionComplex *o, SubControl sc, const QWidget *w) const override
  {
    const QRect r = o->rect;
    if (cc == CC_ComboBox)
      switch (sc)
      {
        case SC_ComboBoxArrow: return QRect(r.right() - 25, r.y(), 26, r.height());
        case SC_ComboBoxEditField: return r.adjusted(6, 2, -26, -2);
        case SC_ComboBoxFrame:
        case SC_ComboBoxListBoxPopup: return r;
        default: break;
      }
    if (cc == CC_ScrollBar)
      if (const QStyleOptionSlider *s = qstyleoption_cast<const QStyleOptionSlider *>(o))
      {
        // there are no buttons with arrows
        const bool vert = (s->orientation == Qt::Vertical);
        const int len = vert ? r.height() : r.width();
        int size = len, pos = 0;
        if (s->maximum > s->minimum)
        {
          const qint64 range = (qint64)s->maximum - s->minimum + s->pageStep;
          size = qBound(qMin(32, len), (int)((qint64)s->pageStep * len / qMax(range, (qint64)1)), len);
          pos = sliderPositionFromValue(s->minimum, s->maximum, s->sliderPosition, len - size, s->upsideDown);
        }
        const auto part = [&](int a, int n) { return vert ? QRect(r.x(), r.y() + a, r.width(), n) : QRect(r.x() + a, r.y(), n, r.height()); };
        switch (sc)
        {
          case SC_ScrollBarGroove: return r;
          case SC_ScrollBarSlider: return part(pos, size);
          case SC_ScrollBarSubPage: return part(0, pos);
          case SC_ScrollBarAddPage: return part(pos + size, len - pos - size);
          default: return QRect();
        }
      }
    return QProxyStyle::subControlRect(cc, o, sc, w);
  }

  void drawComplexControl(ComplexControl cc, const QStyleOptionComplex *o, QPainter *p, const QWidget *w) const override
  {
    const CQwTheme &t = g_QwTheme;
    if (cc == CC_ComboBox)
      if (const QStyleOptionComboBox *c = qstyleoption_cast<const QStyleOptionComboBox *>(o))
      {
        const bool enabled = (c->state & State_Enabled) != 0;
        const bool hot = enabled && (c->state & State_MouseOver);
        const bool open = enabled && (c->state & State_On);
        const bool focus = enabled && (c->state & State_HasFocus);
        const QRect r = c->rect;
        if (c->editable)
          Qw_NativeField(p, r, enabled, focus);
        else
        {
          Qw_NativeBox(p, r, !enabled ? t.Hot : open ? t.ButtonDown : hot ? t.ButtonHot : t.Button, QColor());
          if (focus && g_QwShowFocus)
            Qw_NativeFocus(p, r);
        }
        Qw_DrawArrow(p, QRect(r.right() - 23, r.y(), 18, r.height()), true, enabled ? t.Text : t.Gray);
        return;
      }
    if (cc == CC_ScrollBar)
      if (const QStyleOptionSlider *s = qstyleoption_cast<const QStyleOptionSlider *>(o))
      {
        p->fillRect(s->rect, t.Base);
        if (!(s->state & State_Enabled) || s->maximum <= s->minimum)
          return;
        const bool vert = (s->orientation == Qt::Vertical);
        const bool active = (s->activeSubControls & SC_ScrollBarSlider) != 0;
        const bool down = active && (s->state & State_Sunken);
        QRectF r = subControlRect(CC_ScrollBar, s, SC_ScrollBarSlider, w);
        const double pad = active ? 3 : 4;
        r.adjust(vert ? pad : 2, vert ? 2 : pad, vert ? -pad : -2, vert ? -2 : -pad);
        Qw_NativeBox(p, r, Qw_Mix(t.Base, t.Text, down ? 0.65 : active ? 0.5 : 0.35), QColor(), qMin(r.width(), r.height()) / 2);
        return;
      }
    QProxyStyle::drawComplexControl(cc, o, p, w);
  }

private:
  static void DrawMenuItem(const QStyleOptionMenuItem *m, QPainter *p)
  {
    const CQwTheme &t = g_QwTheme;
    const QRect r = m->rect;
    if (m->menuItemType == QStyleOptionMenuItem::Separator)
    {
      p->fillRect(QRect(r.x() + 4, r.y() + r.height() / 2, r.width() - 8, 1), t.Line);
      return;
    }
    const bool enabled = (m->state & State_Enabled) != 0;
    if (enabled && (m->state & State_Selected))
      Qw_NativeBox(p, r, Qw_Mix(t.Popup, t.Text, 0.10), QColor());
    const QColor color = enabled ? t.Text : t.Gray;
    if (m->checked)
    {
      p->save();
      p->setRenderHint(QPainter::Antialiasing);
      const QPointF c(r.x() + 17, r.y() + r.height() / 2.0);
      if (m->checkType == QStyleOptionMenuItem::Exclusive)
      {
        p->setPen(Qt::NoPen);
        p->setBrush(color);
        p->drawEllipse(c, 3.5, 3.5);
      }
      else
      {
        const QPointF pts[3] = { c + QPointF(-4.5, 0), c + QPointF(-1.5, 3), c + QPointF(4.5, -3.5) };
        p->setPen(QPen(color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p->drawPolyline(pts, 3);
      }
      p->restore();
    }
    else if (!m->icon.isNull())
      m->icon.paint(p, QRect(r.x() + 9, r.y() + (r.height() - 16) / 2, 16, 16));

    p->save();
    p->setFont(m->font);
    p->setPen(color);
    const int flags = Qt::AlignVCenter | Qt::TextSingleLine | Qt::TextDontClip
        | (g_QwShowMnemonics ? Qt::TextShowMnemonic : Qt::TextHideMnemonic);
    const QRect text(r.x() + k_MenuTextPos, r.y(), r.width() - k_MenuTextPos - 18, r.height());
    const int tab = (int)m->text.indexOf(QLatin1Char('\t'));
    p->drawText(text, flags | Qt::AlignLeft, tab >= 0 ? m->text.left(tab) : m->text);
    if (tab >= 0)
    {
      if (enabled)
        p->setPen(Qw_Mix(t.Text, t.Popup, 0.4));
      p->drawText(QRect(text.right() - m->reservedShortcutWidth, text.y(), m->reservedShortcutWidth, text.height()),
          flags | Qt::AlignRight, m->text.mid(tab + 1));
    }
    if (m->menuItemType == QStyleOptionMenuItem::SubMenu)
    {
      const double x = r.right() - 13, y = r.y() + r.height() / 2.0;
      p->setRenderHint(QPainter::Antialiasing);
      const QPointF pts[3] = { QPointF(x, y - 4), QPointF(x + 4, y), QPointF(x, y + 4) };
      p->setPen(QPen(color, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
      p->drawPolyline(pts, 3);
    }
    p->restore();
  }
};

}

QStyle *Qw_CreateNativeStyle() { return new CNativeStyle; }
