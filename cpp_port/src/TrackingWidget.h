#ifndef TRACKINGWIDGET_H
#define TRACKINGWIDGET_H

#include "AccuracyCalculator.h"
#include "AtracsysTracker.h"
#include "TrackingOverlay.h"
#include <QDateTime>
#include <QElapsedTimer>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSlider>
#include <QTextEdit>
#include <QWidget>

class WorkflowManager;

/**
 * TrackingWidget - Step 4: Real-time Tool Tracking
 * Embeds the full TrackingOverlay visualization with tracker controls
 */
class TrackingWidget : public QWidget {
  Q_OBJECT

public:
  explicit TrackingWidget(WorkflowManager *workflow, QWidget *parent = nullptr);
  ~TrackingWidget();

public slots:
  void onWorkflowDataChanged();

signals:
  void trackingStarted();
  void trackingStopped();
  void
  accuracyResultAvailable(const AccuracyCalculator::AccuracyResult &result);

private slots:
  void onStartTracking();
  void onStopTracking();
  void onSelectSTLModel();
  void onClearSTLModel();
  void onLoadOutputFolder();
  void onTrackerDataReceived();
  void onMarkersDetected(QStringList markerNames);
  void onConnectionError(QString error);
  void onPickPoints();
  void onCalculateAccuracy();

private:
  void setupUI();
  void loadProjectionMatrices(const QString &path);
  void loadImages();
  void appendLog(const QString &message);

  WorkflowManager *m_workflow;

  // Tracking components
  TrackingOverlay *m_overlay;
  AtracsysTracker *m_tracker;

  // Controls
  QPushButton *m_startBtn;
  QPushButton *m_stopBtn;

  QPushButton *m_pickPointsBtn;
  QPushButton *m_calcAccuracyBtn;
  QPushButton *m_selectSTLBtn;
  QPushButton *m_clearSTLBtn;
  QPushButton *m_loadFolderBtn;
  QLineEdit *m_trackerUrlEdit;
  QLineEdit *m_toolIdEdit;
  QLineEdit *m_refIdEdit;

  // Status display
  QLabel *m_statusLabel;
  QLabel *m_fpsLabel;
  QLabel *m_markersLabel;
  QLabel *m_bcLabel;     // Brightness/contrast readout
  QTextEdit *m_logArea;

  // Control bar (hide-able)
  QWidget *m_controlBar;

  // Image paths from workflow
  QString m_apImagePath;
  QString m_lateralImagePath;
  QString m_projMatrixPath;
  QString m_stlModelPath;
  int m_apHeight = 0;
  int m_lateralHeight = 0;

  QMatrix4x4 m_currentP_AP;
  QMatrix4x4 m_currentP_LP;

  // FPS tracking
  QElapsedTimer m_fpsTimer;
  int m_frameCount = 0;
  bool m_isTracking = false;
  bool m_connectionVerified = false; // True after first successful data received
  qint64 m_lastMarkerLogMs = 0;      // Timestamp of last marker log entry (throttle)
};

#endif // TRACKINGWIDGET_H
