#ifndef IMAGEDISPLAYWIDGET_H
#define IMAGEDISPLAYWIDGET_H

#include <QLabel>
#include <QMouseEvent>
#include <QPointF>
#include <opencv2/opencv.hpp>

class StereoVision;

/**
 * Custom QLabel for dual-image display with mouse event handling
 */
class ImageDisplayWidget : public QLabel {
  Q_OBJECT

public:
  explicit ImageDisplayWidget(QWidget *parent = nullptr);

  void setImages(const cv::Mat &image1, const cv::Mat &image2);
  void setStereoVision(StereoVision *sv) { m_stereoVision = sv; }
  void clearAllPoints();

signals:
  void pointSelected(QPointF point, int imageId);
  void lineDrawn(QPointF start, QPointF end, int imageId);

protected:
  void mousePressEvent(QMouseEvent *event) override;
  void mouseMoveEvent(QMouseEvent *event) override;
  void mouseDoubleClickEvent(QMouseEvent *event) override;
  void resizeEvent(QResizeEvent *event) override;

private:
  void updateDisplayImage();
  cv::Mat getCombinedImage();
  QPair<int, int> getScaledCoords(const QPoint &pos);
  void setScaledPixmap();

  cv::Mat m_image1Original;
  cv::Mat m_image2Original;
  QPixmap m_displayPixmap;
  double m_currentScale;

  bool m_drawingLine;
  QPointF m_lineStartPoint;
  QPointF m_tempLineEndPoint;
  int m_currentImageId;

  StereoVision *m_stereoVision;
  static const int GAP_WIDTH = 20;
};

#endif // IMAGEDISPLAYWIDGET_H
