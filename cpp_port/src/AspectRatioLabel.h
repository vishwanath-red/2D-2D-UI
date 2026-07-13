#ifndef ASPECTRATIOLABEL_H
#define ASPECTRATIOLABEL_H

#include <QLabel>
#include <QMouseEvent>
#include <QPixmap>
#include <QResizeEvent>

/**
 * A custom QLabel that scales its pixmap to fill available space
 * while maintaining aspect ratio.
 */
class AspectRatioLabel : public QLabel {
  Q_OBJECT

public:
  explicit AspectRatioLabel(const QString &text = "",
                            QWidget *parent = nullptr);

  void setPixmap(const QPixmap &pixmap);
  QPixmap scaledPixmap() const;
  const QPixmap &originalPixmap() const { return m_pixmap; }

signals:
  void doubleClicked();

protected:
  void resizeEvent(QResizeEvent *event) override;
  void mouseDoubleClickEvent(QMouseEvent *event) override;
  void enterEvent(QEnterEvent *event) override;
  void leaveEvent(QEvent *event) override;

private:
  QPixmap m_pixmap;
  bool m_hovered = false;
};

#endif // ASPECTRATIOLABEL_H
