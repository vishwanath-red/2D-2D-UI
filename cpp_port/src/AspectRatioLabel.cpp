#include "AspectRatioLabel.h"

AspectRatioLabel::AspectRatioLabel(const QString &text, QWidget *parent)
    : QLabel(text, parent) {
  setMinimumSize(400, 400);
  setScaledContents(false);
  setAlignment(Qt::AlignCenter);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void AspectRatioLabel::setPixmap(const QPixmap &pixmap) {
  m_pixmap = pixmap;
  QLabel::setPixmap(scaledPixmap());
}

QPixmap AspectRatioLabel::scaledPixmap() const {
  if (m_pixmap.isNull()) {
    return QPixmap();
  }
  return m_pixmap.scaled(size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
}

void AspectRatioLabel::resizeEvent(QResizeEvent *event) {
  if (!m_pixmap.isNull()) {
    QLabel::setPixmap(scaledPixmap());
  }
  QLabel::resizeEvent(event);
}

void AspectRatioLabel::mouseDoubleClickEvent(QMouseEvent *event) {
  Q_UNUSED(event);
  emit doubleClicked();
}

void AspectRatioLabel::enterEvent(QEnterEvent *event) {
  Q_UNUSED(event);
  m_hovered = true;
  // Update stylesheet to show hover state (teal border)
  QString currentStyle = styleSheet();
  QString newStyle = currentStyle;
  newStyle.replace("border: 2px solid #3E3E3E", "border: 2px solid #00B2A9");
  setStyleSheet(newStyle);
  QLabel::enterEvent(event);
}

void AspectRatioLabel::leaveEvent(QEvent *event) {
  Q_UNUSED(event);
  m_hovered = false;
  // Restore normal state (grey border)
  QString currentStyle = styleSheet();
  QString newStyle = currentStyle;
  newStyle.replace("border: 2px solid #00B2A9", "border: 2px solid #3E3E3E");
  setStyleSheet(newStyle);
  QLabel::leaveEvent(event);
}
