#include "ImageDisplayWidget.h"
#include "StereoVision.h"
#include <QApplication>
#include <QDialog>
#include <QHBoxLayout>
#include <QImage>
#include <QPushButton>
#include <QScreen>
#include <QStatusBar>
#include <QVBoxLayout>

ImageDisplayWidget::ImageDisplayWidget(QWidget *parent)
    : QLabel(parent), m_currentScale(1.0), m_drawingLine(false),
      m_currentImageId(0), m_stereoVision(nullptr) {
  setMouseTracking(true);
  setScaledContents(false);
  setAlignment(Qt::AlignCenter);
}

void ImageDisplayWidget::setImages(const cv::Mat &image1,
                                   const cv::Mat &image2) {
  m_image1Original = image1.clone();
  m_image2Original = image2.clone();
  updateDisplayImage();
}

cv::Mat ImageDisplayWidget::getCombinedImage() {
  if (m_image1Original.empty() || m_image2Original.empty()) {
    return cv::Mat();
  }

  cv::Mat img1 = m_image1Original.clone();
  cv::Mat img2 = m_image2Original.clone();

  // Convert grayscale to BGR for consistent drawing
  if (img1.channels() == 1) {
    cv::cvtColor(img1, img1, cv::COLOR_GRAY2BGR);
  }
  if (img2.channels() == 1) {
    cv::cvtColor(img2, img2, cv::COLOR_GRAY2BGR);
  }

  // Draw selected points and epilines if stereo vision is available
  if (m_stereoVision) {
    // Draw points on image1 and epilines on image2
    for (const QPointF &p : m_stereoVision->selectedPointsImage1) {
      cv::circle(img1,
                 cv::Point(static_cast<int>(p.x()), static_cast<int>(p.y())), 5,
                 cv::Scalar(0, 255, 0), -1);
      if (!m_stereoVision->F().empty()) {
        m_stereoVision->drawEpiline(img2, m_stereoVision->F(), p);
      }
    }

    // Draw lines on image1
    for (const auto &line : m_stereoVision->selectedLinesImage1) {
      cv::line(img1,
               cv::Point(static_cast<int>(line.first.x()),
                         static_cast<int>(line.first.y())),
               cv::Point(static_cast<int>(line.second.x()),
                         static_cast<int>(line.second.y())),
               cv::Scalar(0, 255, 0), 2);
    }

    // Draw points on image2 and epilines on image1
    for (const QPointF &p : m_stereoVision->selectedPointsImage2) {
      cv::circle(img2,
                 cv::Point(static_cast<int>(p.x()), static_cast<int>(p.y())), 5,
                 cv::Scalar(0, 0, 255), -1);
      if (!m_stereoVision->F().empty()) {
        m_stereoVision->drawEpiline(img1, m_stereoVision->F().t(), p,
                                    cv::Scalar(0, 0, 255));
      }
    }

    // Draw lines on image2
    for (const auto &line : m_stereoVision->selectedLinesImage2) {
      cv::line(img2,
               cv::Point(static_cast<int>(line.first.x()),
                         static_cast<int>(line.first.y())),
               cv::Point(static_cast<int>(line.second.x()),
                         static_cast<int>(line.second.y())),
               cv::Scalar(0, 0, 255), 2);
    }
  }

  // Draw temporary line
  if (m_drawingLine && !m_lineStartPoint.isNull()) {
    cv::Mat &targetImg = (m_currentImageId == 1) ? img1 : img2;
    cv::line(targetImg,
             cv::Point(static_cast<int>(m_lineStartPoint.x()),
                       static_cast<int>(m_lineStartPoint.y())),
             cv::Point(static_cast<int>(m_tempLineEndPoint.x()),
                       static_cast<int>(m_tempLineEndPoint.y())),
             cv::Scalar(255, 255, 0), 2);
  }

  // Combine images side by side
  int h1 = img1.rows, w1 = img1.cols;
  int h2 = img2.rows, w2 = img2.cols;
  int maxH = std::max(h1, h2);
  int totalW = w1 + GAP_WIDTH + w2;

  cv::Mat combined(maxH, totalW, CV_8UC3, cv::Scalar(50, 50, 50));
  img1.copyTo(combined(cv::Rect(0, 0, w1, h1)));
  img2.copyTo(combined(cv::Rect(w1 + GAP_WIDTH, 0, w2, h2)));

  return combined;
}

void ImageDisplayWidget::updateDisplayImage() {
  cv::Mat combined = getCombinedImage();
  if (combined.empty())
    return;

  // Convert cv::Mat to QImage
  QImage qimg(combined.data, combined.cols, combined.rows,
              static_cast<int>(combined.step), QImage::Format_BGR888);
  m_displayPixmap = QPixmap::fromImage(qimg.copy());

  setScaledPixmap();
}

void ImageDisplayWidget::setScaledPixmap() {
  if (!m_displayPixmap.isNull()) {
    QPixmap scaled = m_displayPixmap.scaled(size(), Qt::KeepAspectRatio,
                                            Qt::SmoothTransformation);
    setPixmap(scaled);
    m_currentScale =
        static_cast<double>(scaled.width()) / m_displayPixmap.width();
  }
}

void ImageDisplayWidget::resizeEvent(QResizeEvent *event) {
  QLabel::resizeEvent(event);
  setScaledPixmap();
}

QPair<int, int> ImageDisplayWidget::getScaledCoords(const QPoint &pos) {
  if (m_displayPixmap.isNull()) {
    return {-1, -1};
  }

  // Get displayed pixmap size
  QSize displayedSize = pixmap().size();

  // Calculate offset if pixmap is smaller than widget and centered
  double xOffset = (width() - displayedSize.width()) / 2.0;
  double yOffset = (height() - displayedSize.height()) / 2.0;

  // Adjust mouse position by offset
  double adjustedX = pos.x() - xOffset;
  double adjustedY = pos.y() - yOffset;

  // Check if click is within the displayed pixmap area
  if (adjustedX < 0 || adjustedX >= displayedSize.width() || adjustedY < 0 ||
      adjustedY >= displayedSize.height()) {
    return {-1, -1};
  }

  // Scale back to original image coordinates
  int originalX = static_cast<int>(adjustedX / m_currentScale);
  int originalY = static_cast<int>(adjustedY / m_currentScale);

  return {originalX, originalY};
}

void ImageDisplayWidget::mousePressEvent(QMouseEvent *event) {
  if (m_image1Original.empty() || m_image2Original.empty())
    return;

  auto [originalX, originalY] = getScaledCoords(event->pos());
  if (originalX == -1 && originalY == -1)
    return;

  int img1Width = m_image1Original.cols;
  QPointF point;
  int imageId = 0;

  if (originalX < img1Width) {
    point = QPointF(originalX, originalY);
    imageId = 1;
  } else if (originalX > img1Width + GAP_WIDTH) {
    point = QPointF(originalX - (img1Width + GAP_WIDTH), originalY);
    imageId = 2;
  } else {
    return; // Clicked in gap
  }

  if (event->button() == Qt::LeftButton) {
    emit pointSelected(point, imageId);
  } else if (event->button() == Qt::RightButton) {
    if (!m_drawingLine) {
      m_drawingLine = true;
      m_lineStartPoint = point;
      m_tempLineEndPoint = point;
      m_currentImageId = imageId;
    } else {
      m_drawingLine = false;
      emit lineDrawn(m_lineStartPoint, point, m_currentImageId);
      m_lineStartPoint = QPointF();
      m_tempLineEndPoint = QPointF();
      m_currentImageId = 0;
    }
  }

  updateDisplayImage();
}

void ImageDisplayWidget::mouseMoveEvent(QMouseEvent *event) {
  if (!m_drawingLine || m_lineStartPoint.isNull())
    return;

  auto [originalX, originalY] = getScaledCoords(event->pos());
  if (originalX == -1 && originalY == -1)
    return;

  int img1Width = m_image1Original.cols;
  if (m_currentImageId == 2) {
    originalX -= (img1Width + GAP_WIDTH);
  }

  m_tempLineEndPoint = QPointF(originalX, originalY);
  updateDisplayImage();
}

void ImageDisplayWidget::clearAllPoints() {
  if (m_stereoVision) {
    m_stereoVision->selectedPointsImage1.clear();
    m_stereoVision->selectedPointsImage2.clear();
    m_stereoVision->selectedLinesImage1.clear();
    m_stereoVision->selectedLinesImage2.clear();
    m_stereoVision->APPoints.clear();
    m_stereoVision->LPPoints.clear();
  }
  updateDisplayImage();
}

void ImageDisplayWidget::mouseDoubleClickEvent(QMouseEvent *event) {
  // Double-click fullscreen view removed as per user request
  Q_UNUSED(event);
}
