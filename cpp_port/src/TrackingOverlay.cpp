#include "TrackingOverlay.h"
#include <QBrush>
#include <QDebug>
#include <QPainter>
#include <QWheelEvent>
#include <QPainterPath>
#include <QPen>
#include <QTransform>
#include <algorithm>
#include <cmath>
#include <limits>

TrackingOverlay::TrackingOverlay(QWidget *parent)
    : QWidget(parent), m_hasPose(false), m_lateralOffset(0),
      m_pointPickingEnabled(false), m_hasAPPoint(false),
      m_hasLateralPoint(false), m_isDragging(false), m_draggingAP(false),
      m_draggingLateral(false), m_currentAngle(0.0) {

  setMinimumSize(800, 600);
  setAttribute(Qt::WA_OpaquePaintEvent);
  setMouseTracking(false);
}

TrackingOverlay::~TrackingOverlay() {}

QImage TrackingOverlay::applyBrightnessContrast(const QImage &src) const {
  if (m_brightness == 0 && qFuzzyCompare(m_contrast, 1.0f))
    return src;

  QImage result = src.convertToFormat(QImage::Format_ARGB32);
  int w = result.width();
  int h = result.height();

  for (int y = 0; y < h; ++y) {
    QRgb *line = reinterpret_cast<QRgb *>(result.scanLine(y));
    for (int x = 0; x < w; ++x) {
      int r = qRed(line[x]);
      int g = qGreen(line[x]);
      int b = qBlue(line[x]);
      int a = qAlpha(line[x]);

      r = qBound(0, static_cast<int>(m_contrast * r + m_brightness), 255);
      g = qBound(0, static_cast<int>(m_contrast * g + m_brightness), 255);
      b = qBound(0, static_cast<int>(m_contrast * b + m_brightness), 255);

      line[x] = qRgba(r, g, b, a);
    }
  }
  return result;
}

void TrackingOverlay::setAPImage(const QImage &image) {
  m_apImage = image;
  update();
}

void TrackingOverlay::setLateralImage(const QImage &image) {
  m_lateralImage = image;
  update();
}

void TrackingOverlay::setAPProjectionMatrix(const QMatrix4x4 &P) { m_P_AP = P; }

void TrackingOverlay::setLateralProjectionMatrix(const QMatrix4x4 &P) {
  m_P_Lateral = P;
}

bool TrackingOverlay::loadToolModel(const QString &stlPath) {
  bool success = m_stlLoader.loadSTL(stlPath);
  if (success) {
    // Detect the STL's dominant axis (longest bounding-box extent) so different
    // STL orientations (X-, Y-, or Z-aligned shaft) all render along the tool's
    // actual shaft direction at draw time.
    m_stlShaftAxis = 0;
    if (m_stlLoader.getTriangleCount() > 0) {
      float minX =  std::numeric_limits<float>::infinity();
      float maxX = -std::numeric_limits<float>::infinity();
      float minY =  std::numeric_limits<float>::infinity();
      float maxY = -std::numeric_limits<float>::infinity();
      float minZ =  std::numeric_limits<float>::infinity();
      float maxZ = -std::numeric_limits<float>::infinity();
      for (const auto &tri : m_stlLoader.getTriangles()) {
        for (int i = 0; i < 3; ++i) {
          const QVector3D &v = tri.vertices[i];
          minX = std::min(minX, v.x()); maxX = std::max(maxX, v.x());
          minY = std::min(minY, v.y()); maxY = std::max(maxY, v.y());
          minZ = std::min(minZ, v.z()); maxZ = std::max(maxZ, v.z());
        }
      }
      float ex = maxX - minX;
      float ey = maxY - minY;
      float ez = maxZ - minZ;
      if (ex >= ey && ex >= ez)      m_stlShaftAxis = 0;
      else if (ey >= ez)              m_stlShaftAxis = 1;
      else                            m_stlShaftAxis = 2;
    }
    update();
  }
  return success;
}

void TrackingOverlay::clearToolModel() {
  m_stlLoader.loadSTL("");
  update();
}

void TrackingOverlay::updateToolPose(const AtracsysTracker::ToolPose &pose,
                                     double angle) {
  m_currentPose = pose;
  m_hasPose = pose.valid;
  m_currentAngle = angle;
  update(); // Trigger repaint
}

void TrackingOverlay::rotateAPImage() {
  m_apRotation = (m_apRotation + 90) % 360;
  update();
}

void TrackingOverlay::rotateLateralImage() {
  m_lateralRotation = (m_lateralRotation + 90) % 360;
  update();
}

void TrackingOverlay::enablePointPicking(bool enable) {
  m_pointPickingEnabled = enable;
  if (enable) {
    setCursor(Qt::ArrowCursor);
    setMouseTracking(true);
  } else {
    setCursor(Qt::ArrowCursor);
    setMouseTracking(false);
  }
  update();
}

void TrackingOverlay::clearSelectedPoints() {
  m_hasAPPoint = false;
  m_hasLateralPoint = false;
  m_apSelectedPoint = QPointF();
  m_lateralSelectedPoint = QPointF();
  update();
}

void TrackingOverlay::initializeSelection() {
  if (!m_apImage.isNull()) {
    m_apSelectedPoint =
        QPointF(m_apImage.width() / 2.0f, m_apImage.height() / 2.0f);
    m_hasAPPoint = true;
    emit apPointSelected(m_apSelectedPoint);
  }
  if (!m_lateralImage.isNull()) {
    m_lateralSelectedPoint =
        QPointF(m_lateralImage.width() / 2.0f, m_lateralImage.height() / 2.0f);
    m_hasLateralPoint = true;
    emit lateralPointSelected(m_lateralSelectedPoint);
  }
  update();
}

// Keeping projectToolMesh for compatibility but not using it for drawing simple
// line
QVector<TrackingOverlay::ProjectedPolygon>
TrackingOverlay::projectToolMesh(const QMatrix4x4 &P_matrix, float scaleX,
                                 float scaleY, float offsetX) {
  return QVector<ProjectedPolygon>();
}

QVector<QPointF> TrackingOverlay::projectMarkers(const QMatrix4x4 &P_matrix,
                                                 int imageWidth) {
  return QVector<QPointF>();
}

void TrackingOverlay::paintEvent(QPaintEvent *event) {
  Q_UNUSED(event);

  QPainter painter(this);
  painter.setRenderHint(QPainter::Antialiasing);
  painter.setRenderHint(QPainter::SmoothPixmapTransform);

  bool hasAP = !m_apImage.isNull();
  bool hasLat = !m_lateralImage.isNull();

  // ── Dual view: both images present ──────────────────────────────────────
  if (hasAP && hasLat) {
    // Scale images to fit widget
    int totalWidth = width();
    int totalHeight = height();

    // AP on left, Lateral on right - no gap between them
    int halfWidth = totalWidth / 2;

    // Apply rotation before scaling
    QImage rotatedAP = m_apImage;
    if (m_apRotation != 0) {
      QTransform transform;
      transform.rotate(m_apRotation);
      rotatedAP = m_apImage.transformed(transform, Qt::SmoothTransformation);
    }
    if (m_apFlipH || m_apFlipV)
      rotatedAP = rotatedAP.mirrored(m_apFlipH, m_apFlipV);

    QImage rotatedLateral = m_lateralImage;
    if (m_lateralRotation != 0) {
      QTransform transform;
      transform.rotate(m_lateralRotation);
      rotatedLateral =
          m_lateralImage.transformed(transform, Qt::SmoothTransformation);
    }
    if (m_latFlipH || m_latFlipV)
      rotatedLateral = rotatedLateral.mirrored(m_latFlipH, m_latFlipV);

    // Apply brightness / contrast
    rotatedAP = applyBrightnessContrast(rotatedAP);
    rotatedLateral = applyBrightnessContrast(rotatedLateral);

    // Base scale to fit in half-widget
    QImage baseScaledAP = rotatedAP.scaled(
        halfWidth, totalHeight, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QImage baseScaledLat = rotatedLateral.scaled(
        halfWidth, totalHeight, Qt::KeepAspectRatio, Qt::SmoothTransformation);

    // Apply zoom
    int zoomedAPWidth = static_cast<int>(baseScaledAP.width() * m_zoomAP);
    int zoomedAPHeight = static_cast<int>(baseScaledAP.height() * m_zoomAP);
    int zoomedLatWidth = static_cast<int>(baseScaledLat.width() * m_zoomLat);
    int zoomedLatHeight = static_cast<int>(baseScaledLat.height() * m_zoomLat);

    QImage scaledAP = rotatedAP.scaled(zoomedAPWidth, zoomedAPHeight,
                                        Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QImage scaledLateral = rotatedLateral.scaled(zoomedLatWidth, zoomedLatHeight,
                                                  Qt::KeepAspectRatio, Qt::SmoothTransformation);

    // Calculate positions with pan
    // AP image: centered in left half + pan offset
    int apCenterX = halfWidth / 2;
    int apCenterY = totalHeight / 2;
    int apDrawX = apCenterX - scaledAP.width() / 2 + static_cast<int>(m_panAP.x());
    int apDrawY = apCenterY - scaledAP.height() / 2 + static_cast<int>(m_panAP.y());

    // Lateral image: centered in right half + pan offset
    int latCenterX = halfWidth + halfWidth / 2;
    int latCenterY = totalHeight / 2;
    int latDrawX = latCenterX - scaledLateral.width() / 2 + static_cast<int>(m_panLat.x());
    int latDrawY = latCenterY - scaledLateral.height() / 2 + static_cast<int>(m_panLat.y());

    m_lateralOffset = halfWidth; // Boundary between AP and Lateral regions

    // Draw clipped to respective halves
    painter.save();
    painter.setClipRect(QRect(0, 0, halfWidth, totalHeight));
    painter.drawImage(apDrawX, apDrawY, scaledAP);
    painter.restore();

    painter.save();
    painter.setClipRect(QRect(halfWidth, 0, halfWidth, totalHeight));
    painter.drawImage(latDrawX, latDrawY, scaledLateral);
    painter.restore();

    // Calculate scale factors including zoom
    float scaleX_AP = (float)scaledAP.width() / rotatedAP.width();
    float scaleY_AP = (float)scaledAP.height() / rotatedAP.height();
    float scaleX_Lat = (float)scaledLateral.width() / rotatedLateral.width();
    float scaleY_Lat = (float)scaledLateral.height() / rotatedLateral.height();

    // Store for coordinate conversion (includes zoom)
    m_scaleX_AP = scaleX_AP;
    m_scaleY_AP = scaleY_AP;
    m_offsetX_AP = apDrawX;
    m_offsetY_AP = apDrawY;

    m_scaleX_Lat = scaleX_Lat;
    m_scaleY_Lat = scaleY_Lat;
    m_offsetX_Lat = latDrawX;
    m_offsetY_Lat = latDrawY;

    // Project and draw tool overlay if we have valid pose
    if (m_hasPose) {
      // Clip to AP image region
      painter.save();
      painter.setClipRect(QRect(0, 0, halfWidth, totalHeight));

      // Apply rotation transform for AP
      if (m_apRotation != 0) {
        float centerX = apDrawX + scaledAP.width() / 2.0f;
        float centerY = apDrawY + scaledAP.height() / 2.0f;
        painter.translate(centerX, centerY);
        painter.rotate(m_apRotation);
        painter.translate(-centerX, -centerY);
      }
      if (m_apFlipH || m_apFlipV) {
        float centerX = apDrawX + scaledAP.width() / 2.0f;
        float centerY = apDrawY + scaledAP.height() / 2.0f;
        painter.translate(centerX, centerY);
        painter.scale(m_apFlipH ? -1.0 : 1.0, m_apFlipV ? -1.0 : 1.0);
        painter.translate(-centerX, -centerY);
      }

      drawToolVisualization(painter, m_P_AP, scaleX_AP, scaleY_AP, apDrawX, apDrawY);
      painter.restore();

      // Clip to Lateral image region
      painter.save();
      painter.setClipRect(QRect(halfWidth, 0, halfWidth, totalHeight));

      // Apply rotation transform for Lateral
      if (m_lateralRotation != 0) {
        float centerX = latDrawX + scaledLateral.width() / 2.0f;
        float centerY = latDrawY + scaledLateral.height() / 2.0f;
        painter.translate(centerX, centerY);
        painter.rotate(m_lateralRotation);
        painter.translate(-centerX, -centerY);
      }
      if (m_latFlipH || m_latFlipV) {
        float centerX = latDrawX + scaledLateral.width() / 2.0f;
        float centerY = latDrawY + scaledLateral.height() / 2.0f;
        painter.translate(centerX, centerY);
        painter.scale(m_latFlipH ? -1.0 : 1.0, m_latFlipV ? -1.0 : 1.0);
        painter.translate(-centerX, -centerY);
      }

      drawToolVisualization(painter, m_P_Lateral, scaleX_Lat, scaleY_Lat, latDrawX, latDrawY);
      painter.restore();
    }

    // Draw selected points (Always on top, no clipping/rotation for simplicity
    // of UI interaction) Note: The selected points are stored in original image
    // coordinates, so we need to transform them to screen coords

    // Helper to transform point to screen
    auto transformPointToScreen = [&](const QPointF &pt, float offsetX, float offsetY,
                                      float scaleX, float scaleY, int rotation,
                                      bool flipH, bool flipV,
                                      int imgW, int imgH) -> QPointF {
      // 1. Rotation
      float x = pt.x();
      float y = pt.y();
      if (rotation == 90) {
        float tmp = x;
        x = imgH - y;
        y = tmp;
      } else if (rotation == 180) {
        x = imgW - x;
        y = imgH - y;
      } else if (rotation == 270) {
        float tmp = x;
        x = y;
        y = imgW - tmp;
      }

      // 2. Flip (in rotated image space)
      int rotW = (rotation == 90 || rotation == 270) ? imgH : imgW;
      int rotH = (rotation == 90 || rotation == 270) ? imgW : imgH;
      if (flipH) x = rotW - x;
      if (flipV) y = rotH - y;

      // 3. Scale
      x *= scaleX;
      y *= scaleY;

      // 4. Offset
      x += offsetX;
      y += offsetY;

      return QPointF(x, y);
    };

    // Helper to draw clean, minimal point marker for surgical UI
    auto drawPointMarker = [&](const QPointF &screenPt, const QColor &color,
                               const QString &label, bool isSelected) {
      Q_UNUSED(isSelected);

      // Anti-aliased for clean edges
      painter.setRenderHint(QPainter::Antialiasing, true);

      // Simple outer ring - thin and clean
      painter.setPen(QPen(color, 2.0, Qt::SolidLine));
      painter.setBrush(Qt::NoBrush);
      painter.drawEllipse(screenPt, 18, 18);

      // Precise center dot - small for accuracy
      painter.setPen(Qt::NoPen);
      painter.setBrush(color);
      painter.drawEllipse(screenPt, 3, 3);

      // Minimal crosshairs - short, thin, with gap around center
      painter.setPen(QPen(color, 1.5));
      int gap = 22; // Gap from center (outside the ring)
      int len = 12; // Length of each hair
      // Horizontal
      painter.drawLine(screenPt.x() - gap - len, screenPt.y(),
                       screenPt.x() - gap, screenPt.y());
      painter.drawLine(screenPt.x() + gap, screenPt.y(),
                       screenPt.x() + gap + len, screenPt.y());
      // Vertical
      painter.drawLine(screenPt.x(), screenPt.y() - gap - len, screenPt.x(),
                       screenPt.y() - gap);
      painter.drawLine(screenPt.x(), screenPt.y() + gap, screenPt.x(),
                       screenPt.y() + gap + len);

      // Small, unobtrusive label - positioned to the right
      QFont labelFont("Segoe UI", 8);
      painter.setFont(labelFont);
      painter.setPen(color);
      painter.drawText(screenPt.toPoint() + QPoint(28, 4), label);

      painter.setBrush(Qt::NoBrush);
    };

    // Use RED for both markers as requested
    QColor markerRed(255, 50, 50);

    if (m_hasAPPoint) {
      QPointF screenPt = transformPointToScreen(
          m_apSelectedPoint, apDrawX, apDrawY, scaleX_AP, scaleY_AP, m_apRotation,
          m_apFlipH, m_apFlipV, m_apImage.width(), m_apImage.height());
      drawPointMarker(screenPt, markerRed, "AP", true);
    }

    if (m_hasLateralPoint) {
      QPointF screenPt = transformPointToScreen(
          m_lateralSelectedPoint, latDrawX, latDrawY, scaleX_Lat, scaleY_Lat,
          m_lateralRotation, m_latFlipH, m_latFlipV,
          m_lateralImage.width(), m_lateralImage.height());
      drawPointMarker(screenPt, markerRed, "LAT", true);
    }

  // ── Single view: only one image ──────────────────────────────────────────
  } else if (hasAP || hasLat) {
    bool isSingleAP = hasAP; // true = AP, false = Lateral only
    const QImage &srcImage = isSingleAP ? m_apImage : m_lateralImage;
    int rotation = isSingleAP ? m_apRotation : m_lateralRotation;
    float &zoomRef = isSingleAP ? m_zoomAP : m_zoomLat;
    QPointF &panRef = isSingleAP ? m_panAP : m_panLat;

    int totalWidth = width();
    int totalHeight = height();

    QImage rotated = srcImage;
    if (rotation != 0) {
      QTransform transform;
      transform.rotate(rotation);
      rotated = srcImage.transformed(transform, Qt::SmoothTransformation);
    }
    bool flipH = isSingleAP ? m_apFlipH : m_latFlipH;
    bool flipV = isSingleAP ? m_apFlipV : m_latFlipV;
    if (flipH || flipV)
      rotated = rotated.mirrored(flipH, flipV);
    rotated = applyBrightnessContrast(rotated);

    // Scale to fill entire widget
    QImage baseScaled = rotated.scaled(
        totalWidth, totalHeight, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    int zoomedW = static_cast<int>(baseScaled.width() * zoomRef);
    int zoomedH = static_cast<int>(baseScaled.height() * zoomRef);
    QImage scaled = rotated.scaled(zoomedW, zoomedH, Qt::KeepAspectRatio,
                                   Qt::SmoothTransformation);

    int drawX = totalWidth / 2 - scaled.width() / 2 + static_cast<int>(panRef.x());
    int drawY = totalHeight / 2 - scaled.height() / 2 + static_cast<int>(panRef.y());

    painter.drawImage(drawX, drawY, scaled);

    float scaleX = (float)scaled.width() / rotated.width();
    float scaleY = (float)scaled.height() / rotated.height();

    if (isSingleAP) {
      m_scaleX_AP = scaleX;  m_scaleY_AP = scaleY;
      m_offsetX_AP = drawX;  m_offsetY_AP = drawY;
      m_lateralOffset = totalWidth; // All clicks go to AP
    } else {
      m_scaleX_Lat = scaleX; m_scaleY_Lat = scaleY;
      m_offsetX_Lat = drawX; m_offsetY_Lat = drawY;
      m_lateralOffset = 0;   // All clicks go to Lateral
    }

    // Draw tool overlay if pose available
    if (m_hasPose) {
      painter.save();
      if (rotation != 0) {
        float cx = drawX + scaled.width() / 2.0f;
        float cy = drawY + scaled.height() / 2.0f;
        painter.translate(cx, cy);
        painter.rotate(rotation);
        painter.translate(-cx, -cy);
      }
      if (flipH || flipV) {
        float cx = drawX + scaled.width() / 2.0f;
        float cy = drawY + scaled.height() / 2.0f;
        painter.translate(cx, cy);
        painter.scale(flipH ? -1.0 : 1.0, flipV ? -1.0 : 1.0);
        painter.translate(-cx, -cy);
      }
      const QMatrix4x4 &P = isSingleAP ? m_P_AP : m_P_Lateral;
      drawToolVisualization(painter, P, scaleX, scaleY, drawX, drawY);
      painter.restore();
    }

    // Draw selected point marker
    auto drawSingleMarker = [&](const QPointF &pt, const QColor &color,
                                const QString &label, int rot,
                                int imgW, int imgH) {
      float x = pt.x(), y = pt.y();
      if (rot == 90)       { float t = x; x = imgH - y; y = t; }
      else if (rot == 180) { x = imgW - x; y = imgH - y; }
      else if (rot == 270) { float t = x; x = y; y = imgW - t; }
      // Apply flip in rotated image space
      int rotW = (rot == 90 || rot == 270) ? imgH : imgW;
      int rotH = (rot == 90 || rot == 270) ? imgW : imgH;
      if (flipH) x = rotW - x;
      if (flipV) y = rotH - y;
      x = x * scaleX + drawX;
      y = y * scaleY + drawY;
      QPointF screenPt(x, y);

      painter.setRenderHint(QPainter::Antialiasing, true);
      painter.setPen(QPen(color, 2.0, Qt::SolidLine));
      painter.setBrush(Qt::NoBrush);
      painter.drawEllipse(screenPt, 18, 18);
      painter.setPen(Qt::NoPen);
      painter.setBrush(color);
      painter.drawEllipse(screenPt, 3, 3);
      painter.setPen(QPen(color, 1.5));
      int gap = 22, len = 12;
      painter.drawLine(screenPt.x()-gap-len, screenPt.y(), screenPt.x()-gap, screenPt.y());
      painter.drawLine(screenPt.x()+gap, screenPt.y(), screenPt.x()+gap+len, screenPt.y());
      painter.drawLine(screenPt.x(), screenPt.y()-gap-len, screenPt.x(), screenPt.y()-gap);
      painter.drawLine(screenPt.x(), screenPt.y()+gap, screenPt.x(), screenPt.y()+gap+len);
      painter.setFont(QFont("Segoe UI", 8));
      painter.setPen(color);
      painter.drawText(screenPt.toPoint() + QPoint(28, 4), label);
      painter.setBrush(Qt::NoBrush);
    };

    QColor markerRed(255, 50, 50);
    if (isSingleAP && m_hasAPPoint) {
      drawSingleMarker(m_apSelectedPoint, markerRed, "AP", rotation,
                       m_apImage.width(), m_apImage.height());
    } else if (!isSingleAP && m_hasLateralPoint) {
      drawSingleMarker(m_lateralSelectedPoint, markerRed, "LAT", rotation,
                       m_lateralImage.width(), m_lateralImage.height());
    }

    // Label indicating single-view mode
    painter.setPen(QColor(0, 200, 200, 180));
    painter.setFont(QFont("Segoe UI", 9, QFont::Bold));
    QString modeLabel = isSingleAP ? "AP VIEW" : "LP VIEW";
    painter.drawText(QRect(10, 10, 120, 22), Qt::AlignLeft | Qt::AlignVCenter, modeLabel);

  } else {
    // No images - draw placeholder
    painter.fillRect(rect(), Qt::black);
    painter.setPen(Qt::white);
    painter.drawText(rect(), Qt::AlignCenter, "No images loaded");
  }
}

void TrackingOverlay::drawPredictionLine(QPainter &painter,
                                         const QMatrix4x4 &P_matrix,
                                         float scaleX, float scaleY,
                                         float offsetX) {
  // Prediction line logic is embedded in drawToolVisualization for this version
}

void TrackingOverlay::drawToolVisualization(QPainter &painter,
                                            const QMatrix4x4 &P_matrix,
                                            float scaleX, float scaleY,
                                            float offsetX, float offsetY) {
  if (!m_hasPose || !m_currentPose.valid)
    return;

  // Project a 3D world point to 2D screen
  auto project = [&](const QVector3D &p) -> QPointF {
    QVector4D pProj = P_matrix * QVector4D(p, 1.0f);
    if (qAbs(pProj.z()) < 0.001f) return QPointF(0, 0);
    float x = pProj.x() / pProj.z();
    float y = pProj.y() / pProj.z();
    return QPointF((x * scaleX) + offsetX, (y * scaleY) + offsetY);
  };

  // ── Axis: exactly as working backup ──────────────────────────────────────
  // axisVec = (centroid - tooltip).normalized()  →  tip → shaft direction
  bool hasCentroid = !m_currentPose.m1.isNull();
  QVector3D axisVec;
  if (hasCentroid) {
    QVector3D centroid = (m_currentPose.m1 + m_currentPose.m2 +
                          m_currentPose.m3 + m_currentPose.m4) / 4.0f;
    axisVec = (centroid - m_currentPose.tooltip).normalized();
  } else {
    axisVec = -m_currentPose.xtool.normalized();
  }
  if (axisVec.isNull()) axisVec = QVector3D(0, 0, 1);

  QPointF   tip2D   = project(m_currentPose.tooltip);
  QVector3D shaftPt = m_currentPose.tooltip + axisVec * 200.0f;
  QPointF   shaft2D = project(shaftPt);

  // ── Angle colour ──────────────────────────────────────────────────────────
  QColor lineColor;
  if      (m_currentAngle >= 0    && m_currentAngle <  30.0) lineColor = QColor(0,   255,   0, 255);
  else if (m_currentAngle >= 30.0 && m_currentAngle <  60.0) lineColor = QColor(255, 165,   0, 255);
  else if (m_currentAngle >= 60.0 && m_currentAngle <= 90.0) lineColor = QColor(255,   0,   0, 255);
  else                                                        lineColor = QColor(128,   0, 128, 255);

  // ── BRANCH A: STL mesh ────────────────────────────────────────────────────
  if (m_stlLoader.getTriangleCount() > 0) {
    // Map the STL's detected dominant axis (m_stlShaftAxis: 0=X, 1=Y, 2=Z) to
    // the world shaft direction (axisVec). A right-handed orthonormal basis is
    // assembled so the column corresponding to the STL's shaft axis is axisVec,
    // and the remaining two columns are perpendicular tool directions.
    QVector3D shaft = axisVec;
    QVector3D perp  = m_currentPose.ytool;
    perp = (perp - QVector3D::dotProduct(perp, shaft) * shaft).normalized();
    QVector3D third = QVector3D::crossProduct(shaft, perp).normalized();

    QVector3D c0, c1, c2;
    if (m_stlShaftAxis == 0) {
      // X is shaft. X-oriented STLs in this project have the body in the -X
      // direction from the tip, so STL local +X must map to -shaft (i.e. away
      // from the marker centroid). c2 flipped to keep the basis right-handed:
      // c0×c1 = (-shaft)×perp = -third = c2.
      c0 = -shaft; c1 = perp;  c2 = -third;
    } else if (m_stlShaftAxis == 1) {
      // Y is shaft. Need c0×c1 = c2. perp×shaft = -third, so flip c0 sign.
      c0 = -perp; c1 = shaft; c2 = third;
    } else {
      // Z is shaft. c0×c1 = perp×third = shaft = c2. ✓
      c0 = perp;  c1 = third; c2 = shaft;
    }

    QMatrix4x4 poseMat;
    poseMat.setToIdentity();
    poseMat(0,0)=c0.x(); poseMat(0,1)=c1.x(); poseMat(0,2)=c2.x(); poseMat(0,3)=m_currentPose.tooltip.x();
    poseMat(1,0)=c0.y(); poseMat(1,1)=c1.y(); poseMat(1,2)=c2.y(); poseMat(1,3)=m_currentPose.tooltip.y();
    poseMat(2,0)=c0.z(); poseMat(2,1)=c1.z(); poseMat(2,2)=c2.z(); poseMat(2,3)=m_currentPose.tooltip.z();
    QMatrix4x4 fullMat = P_matrix * poseMat;

    // Project + depth-sort triangles back-to-front so overlapping faces render
    // correctly under any rotation/flip (no z-fighting glitches).
    struct ProjTri { QPointF pts[3]; float depth; bool valid; };
    QVector<ProjTri> projected;
    projected.reserve(m_stlLoader.getTriangleCount());
    for (const auto &tri : m_stlLoader.getTriangles()) {
      ProjTri pt;
      pt.valid = true;
      float zsum = 0.0f;
      for (int i = 0; i < 3; ++i) {
        QVector4D v = fullMat * QVector4D(tri.vertices[i], 1.0f);
        if (qAbs(v.z()) < 0.001f) { pt.valid = false; break; }
        pt.pts[i] = QPointF((v.x() / v.z()) * scaleX + offsetX,
                            (v.y() / v.z()) * scaleY + offsetY);
        zsum += v.z();
      }
      if (!pt.valid) continue;
      pt.depth = zsum / 3.0f;
      projected.push_back(pt);
    }
    std::sort(projected.begin(), projected.end(),
              [](const ProjTri &a, const ProjTri &b) { return a.depth > b.depth; });

    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0, 220, 90, 230));
    for (const auto &pt : projected) {
      painter.drawPolygon(pt.pts, 3);
    }
    // No solid line overlay — the STL mesh itself represents the tool shaft.
  }
  // ── BRANCH B: Simple line (matches working backup exactly) ────────────────
  else {
    if (!hasCentroid) return;
    painter.setPen(QPen(lineColor, 5, Qt::SolidLine, Qt::FlatCap));
    painter.drawLine(tip2D, shaft2D);
  }

  // ── Prediction dotted trajectory ──────────────────────────────────────────
  QPointF lineVec = shaft2D - tip2D;
  float   lineLen = std::sqrt(QPointF::dotProduct(lineVec, lineVec));
  if (lineLen < 5.0f) return;
  QPointF lineDir = lineVec / lineLen;
  QPointF trajDir = -lineDir;
  float   pxPerMm = lineLen / 200.0f;
  float   trajLen = 90.0f * pxPerMm;

  if (m_showProjection) {
    for (int i = 0; i < 6; i++) {
      float t1 = float(i) / 6.0f, t2 = float(i+1) / 6.0f;
      int   a  = 255 - int(100 * t1);
      painter.setPen(QPen(QColor(255, 165, 0, a), 3, Qt::DotLine, Qt::RoundCap));
      painter.drawLine(tip2D + trajDir * (trajLen * t1),
                       tip2D + trajDir * (trajLen * t2));
    }
  }

  // ── Ruler ─────────────────────────────────────────────────────────────────
  if (m_showRuler) {
    QPointF perpDir(-lineDir.y(), lineDir.x());
    QColor  rulerColor(255, 255, 255, 200);
    painter.setFont(QFont("Segoe UI", 8));
    for (int d = 0; d <= 90; d += 10) {
      QPointF tickPos = tip2D + trajDir * (d * pxPerMm);
      float   tickLen = (d % 50 == 0) ? 10.0f : 6.0f;
      painter.setPen(QPen(rulerColor, 2));
      painter.drawLine(tickPos + perpDir * 4, tickPos + perpDir * (4 + tickLen));
      painter.setPen(rulerColor);
      painter.drawText(tickPos + perpDir * (4 + tickLen + 2), QString::number(d));
    }
  }
}

void TrackingOverlay::mousePressEvent(QMouseEvent *event) {
  // Middle button or Ctrl+Left for panning
  if (event->button() == Qt::MiddleButton ||
      (event->button() == Qt::LeftButton && event->modifiers() & Qt::ControlModifier)) {
    m_isPanning = true;
    m_lastPanPos = event->pos();
    setCursor(Qt::ClosedHandCursor);
    return;
  }

  if (!m_pointPickingEnabled)
    return;

  // For dragging detection, check if click is near existing point
  auto isNearPoint = [](const QPointF &click, const QPointF &target,
                        float threshold = 30.0f) {
    float dx = click.x() - target.x();
    float dy = click.y() - target.y();
    return (dx * dx + dy * dy) < (threshold * threshold);
  };

  if (event->button() == Qt::LeftButton) {
    // Use m_lateralOffset as the boundary:
    //   dual view  -> halfWidth (== width()/2)
    //   AP-only    -> totalWidth  (m_lateralOffset == width(), so all clicks go AP)
    //   LP-only    -> 0           (m_lateralOffset == 0,      so all clicks go Lateral)
    if (event->pos().x() < m_lateralOffset) {
      // AP Region
      m_apSelectedPoint = screenToImage(event->pos(), true);
      m_hasAPPoint = true;
      m_isDragging = true;
      m_draggingAP = true;
      emit apPointSelected(m_apSelectedPoint);
    } else {
      // Lateral Region
      m_lateralSelectedPoint = screenToImage(event->pos(), false);
      m_hasLateralPoint = true;
      m_isDragging = true;
      m_draggingAP = false;
      emit lateralPointSelected(m_lateralSelectedPoint);
    }
    update();
  }
}

void TrackingOverlay::mouseMoveEvent(QMouseEvent *event) {
  // Handle panning
  if (m_isPanning) {
    QPoint delta = event->pos() - m_lastPanPos;
    m_lastPanPos = event->pos();

    // Use m_lateralOffset boundary (matches click routing & single-view mode)
    if (event->pos().x() < m_lateralOffset) {
      // Panning AP image (or AP-only single view)
      m_panAP += QPointF(delta.x(), delta.y());
    } else {
      // Panning Lateral image (or LP-only single view)
      m_panLat += QPointF(delta.x(), delta.y());
    }
    update();
    return;
  }

  if (!m_pointPickingEnabled)
    return;

  // Enable dragging - update point position while mouse is held
  if (m_isDragging && (event->buttons() & Qt::LeftButton)) {
    if (m_draggingAP) {
      if (event->pos().x() < m_lateralOffset) {
        m_apSelectedPoint = screenToImage(event->pos(), true);
        emit apPointSelected(m_apSelectedPoint);
      }
    } else {
      if (event->pos().x() >= m_lateralOffset) {
        m_lateralSelectedPoint = screenToImage(event->pos(), false);
        emit lateralPointSelected(m_lateralSelectedPoint);
      }
    }
    update();
  }
}

void TrackingOverlay::mouseReleaseEvent(QMouseEvent *event) {
  Q_UNUSED(event);
  if (m_isPanning) {
    m_isPanning = false;
    setCursor(Qt::ArrowCursor);
  }
  m_isDragging = false;
}

QPointF TrackingOverlay::screenToImage(const QPointF &screenPt,
                                       bool isAP) const {
  if (isAP) {
    float x = screenPt.x();
    float y = screenPt.y();

    // 1. Inverse Offset
    x -= m_offsetX_AP;
    y -= m_offsetY_AP;

    // 2. Inverse Scale
    x /= m_scaleX_AP;
    y /= m_scaleY_AP;

    float imgW = m_apImage.width();
    float imgH = m_apImage.height();

    // 3. Inverse Flip (must undo in rotated image space, before inverse-rotation)
    int rotW = (m_apRotation == 90 || m_apRotation == 270) ? (int)imgH : (int)imgW;
    int rotH = (m_apRotation == 90 || m_apRotation == 270) ? (int)imgW : (int)imgH;
    if (m_apFlipH) x = rotW - x;
    if (m_apFlipV) y = rotH - y;

    // 4. Inverse Rotation
    if (m_apRotation == 90) {
      float tmp = x;
      x = y;
      y = imgH - tmp;
    } else if (m_apRotation == 180) {
      x = imgW - x;
      y = imgH - y;
    } else if (m_apRotation == 270) {
      float tmp = x;
      x = imgW - y;
      y = tmp;
    }

    return QPointF(x, y);
  } else {
    float x = screenPt.x();
    float y = screenPt.y();

    // 1. Inverse Offset
    x -= m_offsetX_Lat;
    y -= m_offsetY_Lat;

    // 2. Inverse Scale
    x /= m_scaleX_Lat;
    y /= m_scaleY_Lat;

    float imgW = m_lateralImage.width();
    float imgH = m_lateralImage.height();

    // 3. Inverse Flip (in rotated image space, before inverse-rotation)
    int rotW = (m_lateralRotation == 90 || m_lateralRotation == 270) ? (int)imgH : (int)imgW;
    int rotH = (m_lateralRotation == 90 || m_lateralRotation == 270) ? (int)imgW : (int)imgH;
    if (m_latFlipH) x = rotW - x;
    if (m_latFlipV) y = rotH - y;

    // 4. Inverse Rotation
    if (m_lateralRotation == 90) {
      float tmp = x;
      x = y;
      y = imgH - tmp;
    } else if (m_lateralRotation == 180) {
      x = imgW - x;
      y = imgH - y;
    } else if (m_lateralRotation == 270) {
      float tmp = x;
      x = imgW - y;
      y = tmp;
    }

    return QPointF(x, y);
  }
}

QPointF TrackingOverlay::getImagePoint(bool isAP) const {
  // Now m_apSelectedPoint is stored in IMAGE coordinates, so just return it.
  if (isAP)
    return m_apSelectedPoint;
  return m_lateralSelectedPoint;
}

void TrackingOverlay::wheelEvent(QWheelEvent *event) {
  // Zoom with mouse wheel
  float zoomFactor = 1.1f;
  int halfWidth = width() / 2;
  
  // Determine which image to zoom based on mouse position
  QPointF pos = event->position();
  bool isAP = pos.x() < halfWidth;
  
  if (event->angleDelta().y() > 0) {
    // Zoom in
    if (isAP) {
      m_zoomAP = qMin(m_zoomAP * zoomFactor, 5.0f); // Max 5x zoom
    } else {
      m_zoomLat = qMin(m_zoomLat * zoomFactor, 5.0f);
    }
  } else if (event->angleDelta().y() < 0) {
    // Zoom out
    if (isAP) {
      m_zoomAP = qMax(m_zoomAP / zoomFactor, 0.2f); // Min 0.2x zoom
    } else {
      m_zoomLat = qMax(m_zoomLat / zoomFactor, 0.2f);
    }
  }
  
  update();
  event->accept();
}
