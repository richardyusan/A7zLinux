// QwControls.h : classes of the controls that are used in several files

#ifndef A7Z_QW_CONTROLS_H
#define A7Z_QW_CONTROLS_H

#include <functional>

#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLineEdit>

// push button, check box, radio button and group box
class CQwButton: public QAbstractButton
{
public:
  unsigned Type; // BS_*
  bool IsMultiLine;
  bool IsDefault = false;
  bool LooksDefault = false;
  CQwButton(QWidget *parent, unsigned style);
  void SelectRadio();
protected:
  QList<CQwButton *> RadioGroup() const;
  void OnClick();
  void PaintNative(QPainter &p, bool enabled, bool hot, bool down);
  void nextCheckState() override;
  bool hitButton(const QPoint &pos) const override;
  void keyPressEvent(QKeyEvent *e) override;
  void focusInEvent(QFocusEvent *e) override;
  void focusOutEvent(QFocusEvent *e) override;
  void paintEvent(QPaintEvent *e) override;
};

void Qw_UpdateDefaultButtons(QWidget *w);

class CQwEdit: public QLineEdit
{
public:
  std::function<bool(QKeyEvent *)> OnKey; // it returns true, if the key was processed
  CQwEdit(QWidget *parent);
  void SetReadOnlyLook();
protected:
  void keyPressEvent(QKeyEvent *e) override;
  bool event(QEvent *e) override;
};

class CQwCombo: public QComboBox
{
public:
  bool IsSorted;
  bool TextWasEdited; // there is no selected item, if user has changed the text
  CQwCombo(QWidget *parent, unsigned style);
  void showPopup() override;
  void hidePopup() override;
protected:
  void wheelEvent(QWheelEvent *e) override;
  void keyPressEvent(QKeyEvent *e) override;
};

void Qw_ComboExTextWasSet(HWND h);
void Qw_DrawArrow(QPainter *p, const QRect &r, bool down, const QColor &color);
QPixmap Qw_LogoPixmap();

#endif
