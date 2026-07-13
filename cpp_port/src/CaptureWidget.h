#ifndef CAPTUREWIDGET_H
#define CAPTUREWIDGET_H

#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPushButton>
#include <QTextEdit>
#include <QTimer>
#include <QWidget>

class WorkflowManager;

/**
 * CaptureWidget - Step 2: X-Ray Image Capture
 * Capture marker data and import X-ray images
 * Ported from SpineTrackingGUI.m MATLAB code
 */
class CaptureWidget : public QWidget {
  Q_OBJECT

public:
  explicit CaptureWidget(WorkflowManager *workflow, QWidget *parent = nullptr);

public slots:
  void setOnlineMode(bool online); // Set online/offline mode

signals:
  void captureComplete(bool apReady, bool lpReady);
  void readyForRegistration(); // Emitted when both AP/LP are imported
  void registrationOutputReady(const QString &captureType,
                               const QString &outputPath);

private slots:
  void onCaptureAP();
  void onCaptureLp();
  void onImportAP();
  void onImportLP();
  void onRegisterAP();
  void onRegisterLP();
  void onClearAP();
  void onClearLP();
  void onConnect();
  void onCameraDataReceived(QNetworkReply *reply);

private:
  void setupUI();
  void captureMarkerData(const QString &captureType);
  bool importImage(const QString &captureType);
  bool createInputJson(const QString &captureType,
                       const QJsonObject &markerData, const QString &imagePath);
  void runRegistration(const QString &captureType);
  QJsonObject loadCMMData();
  QJsonObject loadOfflineCMMData(); // Load from CMM_Points.json
  void saveCapturedCMMData(
      const QJsonObject &markerData); // Save online captured points
  void updateStatus(const QString &message, bool isError = false);
  void appendLog(const QString &message);
  void checkCompletion();
  void updatePreviewImage(QLabel *label, const QString &imagePath);
  void showFullscreenImage(const QString &imagePath); // Double-click zoom

  // File management helpers (MATLAB Alignment)
  void createRequiredFolders();
  int getNextSerialNumber();
  bool copyToReserve(const QString &sourcePath, QString &destPath,
                     const QString &captureType);

  WorkflowManager *m_workflow;
  QNetworkAccessManager *m_networkManager;
  QString m_pendingCaptureType;
  bool m_onlineMode; // Online/Offline mode

  QPushButton *m_captureApBtn;
  QPushButton *m_importApBtn;
  QPushButton *m_registerApBtn;
  QPushButton *m_clearApBtn;
  QLabel *m_apStatusLabel;
  QLabel *m_apPreview;

  // LP controls
  QPushButton *m_captureLpBtn;
  QPushButton *m_importLpBtn;
  QPushButton *m_registerLpBtn;
  QPushButton *m_clearLpBtn;
  QLabel *m_lpStatusLabel;
  QLabel *m_lpPreview;

  // Status
  QLabel *m_connectionStatus;
  QTextEdit *m_logArea;

  // Configuration
  QLineEdit *m_trackerUrlEdit;
  QLineEdit *m_toolIdEdit;
  QLineEdit *m_refIdEdit;
  QLineEdit *m_ddMarkerIdEdit;
  QPushButton *m_connectBtn;

  // State
  bool m_apReady;
  bool m_lpReady;
  bool m_captureInProgress; // Guard against overlapping capture requests
  QNetworkReply *m_currentReply; // Track active network request
  QTimer *m_captureDebounce; // Debounce rapid capture clicks
  QString m_apImagePath;
  QString m_lpImagePath;

protected:
  bool eventFilter(QObject *watched, QEvent *event) override;
};

#endif // CAPTUREWIDGET_H
