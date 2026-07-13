#ifndef TRACKINGOVERLAY_H
#define TRACKINGOVERLAY_H

#include "AtracsysTracker.h"
#include "STLLoader.h"
#include <QBrush>
#include <QImage>
#include <QMatrix4x4>
#include <QMouseEvent>
#include <QObject>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPointF>
#include <QVector3D>
#include <QVector>
#include <QWidget>

/**
 * Widget for displaying X-ray images with real-time tool overlay
 * Projects 3D tool model onto 2D images using projection matrices
 */
class TrackingOverlay : public QWidget {
  Q_OBJECT

public:
  explicit TrackingOverlay(QWidget *parent = nullptr);
  ~TrackingOverlay();

  // Set image data
  void setAPImage(const QImage &image);
  void setLateralImage(const QImage &image);

  // Set projection matrices (3x4)
  void setAPProjectionMatrix(const QMatrix4x4 &P);
  void setLateralProjectionMatrix(const QMatrix4x4 &P);

  // Set tool model
  bool loadToolModel(const QString &stlPath);
  void clearToolModel();

  // Update tool pose (call repeatedly for real-time tracking)
  void updateToolPose(const AtracsysTracker::ToolPose &pose,
                      double angle = 0.0);

  // Point picking for accuracy calculation
  void enablePointPicking(bool enable);
  void clearSelectedPoints();
  void initializeSelection();
  QPointF getAPPoint() const { return m_apSelectedPoint; }
  QPointF getLateralPoint() const { return m_lateralSelectedPoint; }

  // New helper to get points in original image coordinates
  QPointF getImagePoint(bool isAP) const;

  // Helper to convert screen click to image coordinates
  QPointF screenToImage(const QPointF &screenPt, bool isAP) const;

  bool hasAPPoint() const { return m_hasAPPoint; }
  bool hasLateralPoint() const { return m_hasLateralPoint; }

signals:
  void apPointSelected(QPointF point);
  void lateralPointSelected(QPointF point);

protected:
  void paintEvent(QPaintEvent *event) override;
  void mousePressEvent(QMouseEvent *event) override;
  void mouseMoveEvent(QMouseEvent *event) override;
  void mouseReleaseEvent(QMouseEvent *event) override;
  void wheelEvent(QWheelEvent *event) override;

private:
  struct ProjectedPolygon {
    QVector<QPointF> points;
  };

  QVector<ProjectedPolygon> projectToolMesh(const QMatrix4x4 &P_matrix,
                                            float scaleX, float scaleY,
                                            float offsetX);
  QVector<QPointF> projectMarkers(const QMatrix4x4 &P_matrix, int imageWidth);

  // Draw prediction line extending from tool tip
  void drawPredictionLine(QPainter &painter, const QMatrix4x4 &P_matrix,
                          float scaleX, float scaleY, float offsetX);

  // Draw tool visualization (Tip, Axis, etc.)
  void drawToolVisualization(QPainter &painter, const QMatrix4x4 &P_matrix,
                             float scaleX, float scaleY, float offsetX, float offsetY);

  QImage m_apImage;
  QImage m_lateralImage;
  QMatrix4x4 m_P_AP;      // 3x4 projection matrix for AP
  QMatrix4x4 m_P_Lateral; // 3x4 projection matrix for Lateral

  STLLoader m_stlLoader;
  // Detected dominant axis of the STL bounding box (0=X, 1=Y, 2=Z).
  // Whichever axis has the largest extent is treated as the shaft direction.
  int m_stlShaftAxis = 0;
  AtracsysTracker::ToolPose m_currentPose;
  bool m_hasPose;

  int m_lateralOffset; // X-offset for lateral image

  // Image rotation angles (in degrees, multiples of 90)
  int m_apRotation = 0;
  int m_lateralRotation = 0;

  // Image flip state
  bool m_apFlipH = false;
  bool m_apFlipV = false;
  bool m_latFlipH = false;
  bool m_latFlipV = false;

  // Stored scale/offset for coordinate conversion
  float m_scaleX_AP = 1.0f;
  float m_scaleY_AP = 1.0f;
  float m_offsetX_AP = 0.0f;

  float m_scaleX_Lat = 1.0f;
  float m_scaleY_Lat = 1.0f;
  float m_offsetX_Lat = 0.0f;
  float m_offsetY_AP = 0.0f;
  float m_offsetY_Lat = 0.0f;

  // Cached projected points for prediction line (avoid recomputation)
  // Cached projected points for prediction line (avoid recomputation)
  mutable QVector<QPointF> m_cachedProjectedPoints;

  // Point picking for accuracy calculation
  bool m_pointPickingEnabled = false;
  bool m_hasAPPoint = false;
  bool m_hasLateralPoint = false;
  QPointF m_apSelectedPoint;
  QPointF m_lateralSelectedPoint;

  // Dragging state
  bool m_isDragging = false;
  bool m_draggingAP = false;
  bool m_draggingLateral = false;

  // Angle for color coding
  double m_currentAngle = 0.0;

  // Display toggle options
  bool m_showProjection = true;    // Show trajectory projection line
  bool m_showRuler = false;        // Show depth ruler/scaler
  bool m_showSafetyMargin = false; // Show safety margin indicator

  // Brightness and contrast adjustments
  int m_brightness = 0;       // Range: -100 to 100
  float m_contrast = 1.0f;    // Range: 0.5 to 3.0

  // Apply brightness/contrast to an image
  QImage applyBrightnessContrast(const QImage &src) const;

  // Zoom and pan state (per-image)
  float m_zoomAP = 1.0f;
  float m_zoomLat = 1.0f;
  QPointF m_panAP = QPointF(0, 0);
  QPointF m_panLat = QPointF(0, 0);
  bool m_isPanning = false;
  QPoint m_lastPanPos;

public slots:
  void rotateAPImage();
  void rotateLateralImage();

  // Flip slots
  void flipAPHorizontal()   { m_apFlipH  = !m_apFlipH;  update(); }
  void flipAPVertical()     { m_apFlipV  = !m_apFlipV;  update(); }
  void flipLatHorizontal()  { m_latFlipH = !m_latFlipH; update(); }
  void flipLatVertical()    { m_latFlipV = !m_latFlipV; update(); }

  // Clear all overlays (selected points + reset view state)
  void clearAllOverlays() {
    clearSelectedPoints();
    resetZoom();
    m_apRotation = 0; m_lateralRotation = 0;
    m_apFlipH = false; m_apFlipV = false;
    m_latFlipH = false; m_latFlipV = false;
    update();
  }

  // Toggle display options
  void setShowProjection(bool show) {
    m_showProjection = show;
    update();
  }
  void setShowRuler(bool show) {
    m_showRuler = show;
    update();
  }
  void setShowSafetyMargin(bool show) {
    m_showSafetyMargin = show;
    update();
  }

  bool showProjection() const { return m_showProjection; }
  bool showRuler() const { return m_showRuler; }
  bool showSafetyMargin() const { return m_showSafetyMargin; }

  void resetZoom() {
    m_zoomAP = 1.0f;
    m_zoomLat = 1.0f;
    m_panAP = QPointF(0, 0);
    m_panLat = QPointF(0, 0);
    update();
  }

  // Brightness / Contrast adjustments
  void adjustBrightness(int delta) {
    m_brightness = qBound(-100, m_brightness + delta, 100);
    update();
  }
  void adjustContrast(float delta) {
    m_contrast = qBound(0.5f, m_contrast + delta, 3.0f);
    update();
  }
  void resetBrightnessContrast() {
    m_brightness = 0;
    m_contrast = 1.0f;
    update();
  }
  int brightness() const { return m_brightness; }
  float contrast() const { return m_contrast; }
};

#endif // TRACKINGOVERLAY_H
