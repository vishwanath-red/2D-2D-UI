#include "CaptureWidget.h"
#include "DicomLoader.h"
#include "MedicalStyle.h"
#include "WorkflowManager.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDateTime>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QMouseEvent>
#include <QNetworkRequest>
#include <QProcess>
#include <QScreen>
#include <QUrl>
#include <QVBoxLayout>

CaptureWidget::CaptureWidget(WorkflowManager *workflow, QWidget *parent)
    : QWidget(parent), m_workflow(workflow), m_onlineMode(false),
      m_apReady(false), m_lpReady(false), m_captureInProgress(false),
      m_currentReply(nullptr) {
  m_networkManager = new QNetworkAccessManager(this);
  connect(m_networkManager, &QNetworkAccessManager::finished, this,
          &CaptureWidget::onCameraDataReceived);

  // Debounce timer to prevent rapid capture clicks from glitching
  m_captureDebounce = new QTimer(this);
  m_captureDebounce->setSingleShot(true);
  m_captureDebounce->setInterval(500); // 500ms cooldown between captures

  setupUI();

  // Install event filter for double-click zoom on previews
  m_apPreview->installEventFilter(this);
  m_lpPreview->installEventFilter(this);
}

void CaptureWidget::setupUI() {
  QVBoxLayout *mainLayout = new QVBoxLayout(this);
  mainLayout->setSpacing(8);
  mainLayout->setContentsMargins(10, 10, 10, 10);

  // Header with status
  QWidget *header = new QWidget(this);
  header->setStyleSheet(MedicalStyle::getHeaderStyleSheet());
  QHBoxLayout *headerLayout = new QHBoxLayout(header);

  QLabel *titleLabel = new QLabel("IMAGE CAPTURE", this);
  titleLabel->setStyleSheet(MedicalStyle::getTitleStyleSheet());
  headerLayout->addWidget(titleLabel);

  headerLayout->addStretch();

  // Status label - initially Not Connected
  m_connectionStatus = new QLabel(QString::fromUtf8("🔌 Not Connected"), this);
  m_connectionStatus->setStyleSheet(MedicalStyle::getStatusTextStyleSheet());
  headerLayout->addWidget(m_connectionStatus);

  mainLayout->addWidget(header);

  // Configuration
  QWidget *configBar = new QWidget(this);
  configBar->setStyleSheet(MedicalStyle::getConfigBarStyleSheet());
  QHBoxLayout *configLayout = new QHBoxLayout(configBar);
  configLayout->setContentsMargins(12, 8, 12, 8);
  configLayout->setSpacing(10);

  QLabel *configTitle = new QLabel("CONFIGURATION", this);
  configTitle->setStyleSheet(MedicalStyle::getSectionTitleStyleSheet());
  configLayout->addWidget(configTitle);

  configLayout->addSpacing(15);

  // Tracker URL
  QLabel *urlLabel = new QLabel("Tracker URL:", this);
  urlLabel->setStyleSheet(MedicalStyle::getMutedLabelStyleSheet());
  configLayout->addWidget(urlLabel);

  m_trackerUrlEdit =
      new QLineEdit("http://127.0.0.1:8081/GetCameraData", this);
  m_trackerUrlEdit->setMinimumWidth(300);
  m_trackerUrlEdit->setStyleSheet(MedicalStyle::getCompactInputStyleSheet());
  configLayout->addWidget(m_trackerUrlEdit);

  // Tool ID
  QLabel *toolLabel = new QLabel("Tool ID:", this);
  toolLabel->setStyleSheet(MedicalStyle::getMutedLabelStyleSheet());
  configLayout->addWidget(toolLabel);

  m_toolIdEdit = new QLineEdit("11001", this);
  m_toolIdEdit->setFixedWidth(70);
  m_toolIdEdit->setStyleSheet(MedicalStyle::getCompactInputStyleSheet());
  configLayout->addWidget(m_toolIdEdit);

  // Ref ID
  QLabel *refLabel = new QLabel("Ref ID:", this);
  refLabel->setStyleSheet(MedicalStyle::getMutedLabelStyleSheet());
  configLayout->addWidget(refLabel);

  m_refIdEdit = new QLineEdit("82221", this);
  m_refIdEdit->setFixedWidth(70);
  m_refIdEdit->setStyleSheet(MedicalStyle::getCompactInputStyleSheet());
  configLayout->addWidget(m_refIdEdit);

  // DD Marker ID
  QLabel *ddLabel = new QLabel("DD Marker:", this);
  ddLabel->setStyleSheet(MedicalStyle::getMutedLabelStyleSheet());
  configLayout->addWidget(ddLabel);

  m_ddMarkerIdEdit = new QLineEdit("19301", this);
  m_ddMarkerIdEdit->setFixedWidth(70);
  m_ddMarkerIdEdit->setStyleSheet(MedicalStyle::getCompactInputStyleSheet());
  configLayout->addWidget(m_ddMarkerIdEdit);

  // Connect Button
  m_connectBtn = new QPushButton("CONNECT", this);
  m_connectBtn->setMinimumSize(100, 36);
  m_connectBtn->setCursor(Qt::PointingHandCursor);
  m_connectBtn->setStyleSheet(MedicalStyle::getPrimaryButtonStyleSheet());
  connect(m_connectBtn, &QPushButton::clicked, this, &CaptureWidget::onConnect);
  configLayout->addWidget(m_connectBtn);

  configLayout->addStretch();
  mainLayout->addWidget(configBar);

  // Capture panels
  QHBoxLayout *captureLayout = new QHBoxLayout();
  captureLayout->setSpacing(10);

  // AP Panel
  QWidget *apPanel = new QWidget(this);
  apPanel->setStyleSheet(MedicalStyle::getPanelStyleSheet());
  QVBoxLayout *apLayout = new QVBoxLayout(apPanel);
  apLayout->setSpacing(10);
  apLayout->setContentsMargins(12, 12, 12, 12);

  QLabel *apTitle = new QLabel("AP VIEW", this);
  apTitle->setStyleSheet(MedicalStyle::getSectionTitleStyleSheet());
  apLayout->addWidget(apTitle);

  QFrame *apSep = new QFrame(this);
  apSep->setFrameShape(QFrame::HLine);
  apSep->setStyleSheet("color: #252525; margin-bottom: 8px;");
  apLayout->addWidget(apSep);

  m_apPreview = new QLabel(this);
  m_apPreview->setMinimumSize(200, 200);
  m_apPreview->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  m_apPreview->setAlignment(Qt::AlignCenter);
  m_apPreview->setScaledContents(false);
  m_apPreview->setText("NO IMAGE");
  m_apPreview->setStyleSheet(MedicalStyle::getPreviewPlaceholderStyleSheet());
  apLayout->addWidget(m_apPreview, 1);

  m_apStatusLabel = new QLabel("Waiting for capture", this);
  m_apStatusLabel->setAlignment(Qt::AlignCenter);
  m_apStatusLabel->setStyleSheet(
      QString("color: %1; font-size: 13px; font-weight: bold;").arg(MedicalStyle::TEXT_MUTED));
  apLayout->addWidget(m_apStatusLabel);

  QHBoxLayout *apBtnLayout = new QHBoxLayout();
  apBtnLayout->setSpacing(10);

  m_captureApBtn = new QPushButton("CAPTURE", this);
  m_captureApBtn->setFixedHeight(40);
  m_captureApBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  m_captureApBtn->setCursor(Qt::PointingHandCursor);
  m_captureApBtn->setStyleSheet(MedicalStyle::getPrimaryButtonStyleSheet());
  connect(m_captureApBtn, &QPushButton::clicked, this,
          &CaptureWidget::onCaptureAP);
  apBtnLayout->addWidget(m_captureApBtn);

  m_importApBtn = new QPushButton("IMPORT", this);
  m_importApBtn->setFixedHeight(40);
  m_importApBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  m_importApBtn->setCursor(Qt::PointingHandCursor);
  m_importApBtn->setStyleSheet(MedicalStyle::getSecondaryButtonStyleSheet());
  connect(m_importApBtn, &QPushButton::clicked, this,
          &CaptureWidget::onImportAP);
  apBtnLayout->addWidget(m_importApBtn);

  m_registerApBtn = new QPushButton("REGISTER", this);
  m_registerApBtn->setFixedHeight(40);
  m_registerApBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  m_registerApBtn->setCursor(Qt::PointingHandCursor);
  m_registerApBtn->setStyleSheet(MedicalStyle::getWarningButtonStyleSheet());
  connect(m_registerApBtn, &QPushButton::clicked, this,
          &CaptureWidget::onRegisterAP);
  apBtnLayout->addWidget(m_registerApBtn);

  m_clearApBtn = new QPushButton("CLEAR", this);
  m_clearApBtn->setFixedHeight(40);
  m_clearApBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  m_clearApBtn->setCursor(Qt::PointingHandCursor);
  m_clearApBtn->setStyleSheet("QPushButton { background-color: #333333; color: white; border: 1px solid #555555; border-radius: 4px; font-weight: bold; } QPushButton:hover { background-color: #444444; border-color: #777777; }");
  connect(m_clearApBtn, &QPushButton::clicked, this, &CaptureWidget::onClearAP);
  apBtnLayout->addWidget(m_clearApBtn);

  apLayout->addLayout(apBtnLayout);
  captureLayout->addWidget(apPanel, 1);

  // LP Panel
  QWidget *lpPanel = new QWidget(this);
  lpPanel->setStyleSheet(MedicalStyle::getPanelStyleSheet());
  QVBoxLayout *lpLayout = new QVBoxLayout(lpPanel);
  lpLayout->setSpacing(10);
  lpLayout->setContentsMargins(12, 12, 12, 12);

  QLabel *lpTitle = new QLabel("LP VIEW", this);
  lpTitle->setStyleSheet(MedicalStyle::getSectionTitleStyleSheet());
  lpLayout->addWidget(lpTitle);

  QFrame *lpSep = new QFrame(this);
  lpSep->setFrameShape(QFrame::HLine);
  lpSep->setStyleSheet("color: #252525; margin-bottom: 8px;");
  lpLayout->addWidget(lpSep);

  m_lpPreview = new QLabel(this);
  m_lpPreview->setMinimumSize(200, 200);
  m_lpPreview->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  m_lpPreview->setAlignment(Qt::AlignCenter);
  m_lpPreview->setScaledContents(false);
  m_lpPreview->setText("NO IMAGE");
  m_lpPreview->setStyleSheet(MedicalStyle::getPreviewPlaceholderStyleSheet());
  lpLayout->addWidget(m_lpPreview, 1);

  m_lpStatusLabel = new QLabel("Waiting for capture", this);
  m_lpStatusLabel->setAlignment(Qt::AlignCenter);
  m_lpStatusLabel->setStyleSheet(
      QString("color: %1; font-size: 13px; font-weight: bold;").arg(MedicalStyle::TEXT_MUTED));
  lpLayout->addWidget(m_lpStatusLabel);

  QHBoxLayout *lpBtnLayout = new QHBoxLayout();
  lpBtnLayout->setSpacing(10);

  m_captureLpBtn = new QPushButton("CAPTURE", this);
  m_captureLpBtn->setFixedHeight(40);
  m_captureLpBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  m_captureLpBtn->setCursor(Qt::PointingHandCursor);
  m_captureLpBtn->setStyleSheet(MedicalStyle::getPrimaryButtonStyleSheet());
  connect(m_captureLpBtn, &QPushButton::clicked, this,
          &CaptureWidget::onCaptureLp);
  lpBtnLayout->addWidget(m_captureLpBtn);

  m_importLpBtn = new QPushButton("IMPORT", this);
  m_importLpBtn->setFixedHeight(40);
  m_importLpBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  m_importLpBtn->setCursor(Qt::PointingHandCursor);
  m_importLpBtn->setStyleSheet(MedicalStyle::getSecondaryButtonStyleSheet());
  connect(m_importLpBtn, &QPushButton::clicked, this,
          &CaptureWidget::onImportLP);
  lpBtnLayout->addWidget(m_importLpBtn);

  m_registerLpBtn = new QPushButton("REGISTER", this);
  m_registerLpBtn->setFixedHeight(40);
  m_registerLpBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  m_registerLpBtn->setCursor(Qt::PointingHandCursor);
  m_registerLpBtn->setStyleSheet(MedicalStyle::getWarningButtonStyleSheet());
  connect(m_registerLpBtn, &QPushButton::clicked, this,
          &CaptureWidget::onRegisterLP);
  lpBtnLayout->addWidget(m_registerLpBtn);

  m_clearLpBtn = new QPushButton("CLEAR", this);
  m_clearLpBtn->setFixedHeight(40);
  m_clearLpBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  m_clearLpBtn->setCursor(Qt::PointingHandCursor);
  m_clearLpBtn->setStyleSheet("QPushButton { background-color: #333333; color: white; border: 1px solid #555555; border-radius: 4px; font-weight: bold; } QPushButton:hover { background-color: #444444; border-color: #777777; }");
  connect(m_clearLpBtn, &QPushButton::clicked, this, &CaptureWidget::onClearLP);
  lpBtnLayout->addWidget(m_clearLpBtn);

  lpLayout->addLayout(lpBtnLayout);
  captureLayout->addWidget(lpPanel, 1);

  mainLayout->addLayout(captureLayout, 3);

  // Log Panel REMOVED per user request

  // Initial logs removed
}

void CaptureWidget::onCaptureAP() { captureMarkerData("AP"); }

void CaptureWidget::onCaptureLp() { captureMarkerData("LP"); }

void CaptureWidget::onRegisterAP() { runRegistration("AP"); }

void CaptureWidget::onRegisterLP() { runRegistration("LP"); }

void CaptureWidget::onClearAP() {
  m_apImagePath.clear();
  m_apReady = false;
  m_apPreview->clear();
  m_apPreview->setText("NO IMAGE");
  m_apStatusLabel->setText("Waiting for capture");
  m_apStatusLabel->setStyleSheet(
      QString("color: %1; font-size: 13px; font-weight: bold;").arg(MedicalStyle::TEXT_MUTED));
  appendLog("AP View cleared.");
  checkCompletion();
}

void CaptureWidget::onClearLP() {
  m_lpImagePath.clear();
  m_lpReady = false;
  m_lpPreview->clear();
  m_lpPreview->setText("NO IMAGE");
  m_lpStatusLabel->setText("Waiting for capture");
  m_lpStatusLabel->setStyleSheet(
      QString("color: %1; font-size: 13px; font-weight: bold;").arg(MedicalStyle::TEXT_MUTED));
  appendLog("LP View cleared.");
  checkCompletion();
}

void CaptureWidget::onConnect() {
  // Guard against overlapping requests
  if (m_currentReply) {
    appendLog("Request already in progress...");
    return;
  }

  m_pendingCaptureType = "CONNECTION_CHECK";
  m_connectionStatus->setText("CONNECTING...");
  m_connectionStatus->setStyleSheet("color: #ebdbb2; font-size: 13px; "
                                    "font-weight: bold; letter-spacing: 1px;");

  // Store camera settings in WorkflowManager so TrackingWidget can reuse them
  m_workflow->setTrackerUrl(m_trackerUrlEdit->text());
  m_workflow->setToolId(m_toolIdEdit->text());
  m_workflow->setRefId(m_refIdEdit->text());
  m_workflow->setDdMarkerId(m_ddMarkerIdEdit->text());

  // Send request to camera API
  QUrl url(m_trackerUrlEdit->text());
  if (!url.isValid()) {
    m_connectionStatus->setText("INVALID URL");
    m_connectionStatus->setStyleSheet(
        QString("color: %1;").arg(MedicalStyle::ERROR));
    return;
  }
  QNetworkRequest request(url);
  request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
  request.setTransferTimeout(5000); // 5 second timeout (match AtracsysTracker)
  m_currentReply = m_networkManager->get(request);
}

void CaptureWidget::captureMarkerData(const QString &captureType) {
  // Guard: debounce rapid clicks
  if (m_captureDebounce->isActive()) {
    appendLog("Please wait before capturing again...");
    return;
  }

  // Guard: don't send overlapping requests
  if (m_currentReply) {
    appendLog("Previous request still in progress...");
    return;
  }

  m_pendingCaptureType = captureType;
  m_captureInProgress = true;
  updateStatus(QString("Capturing %1 marker data...").arg(captureType));
  appendLog(QString("Starting %1 capture...").arg(captureType));

  // Start debounce cooldown
  m_captureDebounce->start();

  // Send request to camera API
  QUrl url(m_trackerUrlEdit->text());
  if (!url.isValid()) {
    updateStatus("Error: Invalid Tracker URL", true);
    m_captureInProgress = false;
    return;
  }
  QNetworkRequest request(url);
  request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
  request.setTransferTimeout(5000); // 5 second timeout (match AtracsysTracker)
  m_currentReply = m_networkManager->get(request);
}

void CaptureWidget::onCameraDataReceived(QNetworkReply *reply) {
  // Clear the active reply pointer
  if (reply == m_currentReply) {
    m_currentReply = nullptr;
  }
  m_captureInProgress = false;

  if (reply->error() != QNetworkReply::NoError) {
    appendLog(QString("Camera error: %1").arg(reply->errorString()));
    m_connectionStatus->setText(QString::fromUtf8("🔌 Camera: Disconnected"));
    m_connectionStatus->setStyleSheet(
        QString("color: %1; padding: 5px;").arg(MedicalStyle::ERROR));
    m_workflow->setCameraConnected(false);
    reply->deleteLater();
    return;
  }

  m_connectionStatus->setText(QString::fromUtf8("🔌 ACTIVE"));
  m_connectionStatus->setStyleSheet(
      QString("color: %1; padding: 5px;").arg(MedicalStyle::SUCCESS));

  QByteArray data = reply->readAll();
  QJsonDocument doc = QJsonDocument::fromJson(data);
  QJsonObject markerData = doc.object();

  // ── Log visible markers ──────────────────────────────────────────────────
  // Parse RegisteredMarkersList and show which IDs the camera can see.
  if (markerData.contains("RegisteredMarkersList")) {
    QJsonArray markerList = markerData["RegisteredMarkersList"].toArray();
    QStringList visibleIds;
    for (const QJsonValue &v : markerList) {
      QString name = v.toObject()["MarkerName"].toString();
      if (!name.isEmpty())
        visibleIds << name;
    }
    if (visibleIds.isEmpty()) {
      appendLog("Visible markers: [none]");
    } else {
      appendLog("Visible markers: " + visibleIds.join("  |  "));
    }
  } else {
    appendLog("Visible markers: [no marker list in response]");
  }
  // ────────────────────────────────────────────────────────────────────────

  if (m_pendingCaptureType.isEmpty()) {
    reply->deleteLater();
    return;
  }

  // Handle connection check response
  if (m_pendingCaptureType == "CONNECTION_CHECK") {
    m_pendingCaptureType.clear();
    m_workflow->setCameraConnected(true);
    appendLog("Camera connected successfully");
    reply->deleteLater();
    return;
  }

  // Ensure reserve folder exists
  QString studyFolder = m_workflow->studyFolder();
  if (studyFolder.isEmpty()) {
    studyFolder = QCoreApplication::applicationDirPath();
    m_workflow->setStudyFolder(studyFolder);
  }
  createRequiredFolders();
  QString reserveFolder = studyFolder + "/reserve";

  // Use imported image path if available, otherwise use a placeholder
  QString imagePath =
      m_pendingCaptureType == "AP" ? m_apImagePath : m_lpImagePath;
  if (imagePath.isEmpty()) {
    // No image imported yet - use placeholder path in reserve
    imagePath = reserveFolder + "/pending_" + m_pendingCaptureType + ".dcm";
  }

  // Create the COMPLETE input JSON (markers + CMM) in one shot
  if (createInputJson(m_pendingCaptureType, markerData, imagePath)) {
    if (m_pendingCaptureType == "AP") {
      m_apStatusLabel->setText(QString::fromUtf8("✓ Captured (markers + CMM)"));
      m_apStatusLabel->setStyleSheet(
          QString("color: %1;").arg(MedicalStyle::SUCCESS));
    } else {
      m_lpStatusLabel->setText(QString::fromUtf8("✓ Captured (markers + CMM)"));
      m_lpStatusLabel->setStyleSheet(
          QString("color: %1;").arg(MedicalStyle::SUCCESS));
    }
    appendLog(QString("%1 complete JSON generated (markers + CMM)")
                  .arg(m_pendingCaptureType));
  }

  m_pendingCaptureType.clear();
  reply->deleteLater();
}

void CaptureWidget::onImportAP() {
  if (importImage("AP")) {
    m_apReady = true;
    checkCompletion();
  }
}

void CaptureWidget::onImportLP() {
  if (importImage("LP")) {
    m_lpReady = true;
    checkCompletion();
  }
}

void CaptureWidget::checkCompletion() {
  if (m_apReady && m_lpReady) {
    m_workflow->setStepComplete(WorkflowManager::Capture, true);
    emit captureComplete(true, true);
    // emit readyForRegistration(); // Disabled: User wants to stay on Capture
    // screen
  }
}

bool CaptureWidget::importImage(const QString &captureType) {
  QString filter =
      "Image Files (*.dcm *.bmp *.jpg *.jpeg *.png *.tif);;All Files (*.*)";
  QString imagePath = QFileDialog::getOpenFileName(
      this, QString("Select %1 Image").arg(captureType), QString(), filter);

  if (imagePath.isEmpty()) {
    appendLog(QString("%1 import cancelled").arg(captureType));
    return false;
  }

  // Determine study folder first
  QString studyFolder = m_workflow->studyFolder();
  if (studyFolder.isEmpty()) {
    // If empty, default to application dir
    studyFolder = QCoreApplication::applicationDirPath();
    m_workflow->setStudyFolder(studyFolder);
  }

  // Copy to reserve workflow (MATLAB alignment)
  QString destPath;
  if (!copyToReserve(imagePath, destPath, captureType)) {
    appendLog("Error: Failed to copy image to reserve folder");
    return false;
  }

  // Use the reserved file for valid processing
  QString filename = QFileInfo(destPath).fileName();
  // Image folder is now the reserve folder? No, MATLAB uses study root context
  // often but JSON is usually in root. Wait, MATLAB SpineTrackingGUI.m puts
  // JSON in current dir (application dir/study dir), but points Image to
  // 'reserve/spine_image_...'. Our helper `copyToReserve` returns full path
  // `.../reserve/spine_image_N.dcm`. JSON should be created in `studyFolder`
  // (or root), NOT `reserve` folder. The JSON "Image" field should be relative
  // or absolute? MATLAB uses relative 'reserve/...' in UpdateJsonWithImagePath?
  // Let's check typical usage. MATLAB `updateJsonWithImagePath`:
  // jsonData.Image = imagePath; (where imagePath provided is full local path or
  // relative? In importImage: fullOutputPath = fullfile(currentWorkingDir,
  // outputPath); which is absolute).

  // So we use Absolute path for destPath.

  if (captureType == "AP") {
    m_apImagePath = destPath;
    m_apStatusLabel->setText(QString::fromUtf8("✓ Image imported"));
    m_apStatusLabel->setStyleSheet(
        QString("color: %1;").arg(MedicalStyle::SUCCESS));
    // Show auto-scaled image preview
    updatePreviewImage(m_apPreview, destPath);
  } else {
    m_lpImagePath = destPath;
    m_lpStatusLabel->setText(QString::fromUtf8("✓ Image imported"));
    m_lpStatusLabel->setStyleSheet(
        QString("color: %1;").arg(MedicalStyle::SUCCESS));
    // Show auto-scaled image preview
    updatePreviewImage(m_lpPreview, destPath);
  }

  appendLog(
      QString("%1 image imported to reserve: %2").arg(captureType, filename));

  // Create/Update JSON in the RESERVE FOLDER
  QString reserveFolder = QFileInfo(destPath).absolutePath();
  QString jsonPath =
      QString("%1/input_%2.json").arg(reserveFolder, captureType);

  if (QFile::exists(jsonPath)) {
    // JSON already exists (e.g. from camera capture or previous import)
    // Just update the image path to preserve any captured markers
    QFile file(jsonPath);
    if (file.open(QIODevice::ReadWrite)) {
      QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
      QJsonObject obj = doc.object();

      // Update Image path only (no extra fields)
      obj["Image"] = destPath;

      // Re-serialize preserving order is hard with QJsonObject (alphabetizes).
      // Since we only changed Image, just re-save via QJsonDocument for now.
      file.resize(0);
      file.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
      file.close();
      appendLog(QString("Updated existing %1 with new image path")
                    .arg(QFileInfo(jsonPath).fileName()));
    }
  } else {
    // No existing JSON - create fresh one with CMM data
    QJsonObject cmmData = loadCMMData();
    if (!cmmData.isEmpty()) {
      appendLog("Using CMM points from CMM_Points.json");
    } else {
      appendLog("WARNING - No CMM data found, creating basic JSON");
    }

    createInputJson(captureType, cmmData, destPath);
    appendLog(QString("Created new input_%1.json with CMM data")
                  .arg(captureType));
  }

  // Update workflow paths
  if (captureType == "AP") {
    m_workflow->setApJsonPath(jsonPath);
  } else {
    m_workflow->setLpJsonPath(jsonPath);
  }

  return true;
}

bool CaptureWidget::createInputJson(const QString &captureType,
                                    const QJsonObject &markerData,
                                    const QString &imagePath) {
  // Use the image's folder for JSON storage
  QString imageFolder = imagePath.isEmpty()
                            ? m_workflow->studyFolder()
                            : QFileInfo(imagePath).absolutePath();

  if (imageFolder.isEmpty()) {
    // Fallback to temp folder if no folder available
    imageFolder = QDir::tempPath() + "/XRayTemp";
    QDir().mkpath(imageFolder);
  }
  QString jsonPath = QString("%1/input_%2.json").arg(imageFolder, captureType);

  // Manual JSON string construction to guarantee field order
  QString jsonStr = "{\n";

  // 1. Type
  jsonStr += QString("    \"Type\": \"%1\",\n").arg(captureType);

  // 2. Image (Use backslashes for Windows path matching reference)
  QString escapedPath =
      QDir::toNativeSeparators(imagePath).replace("\\", "\\\\");
  jsonStr += QString("    \"Image\": \"%1\",\n").arg(escapedPath);

  // 3. RegistrationType
  jsonStr += "    \"RegistrationType\": \"2D2D\",\n";

  // 4. CropRoi
  jsonStr += "    \"CropRoi\": [\n        0.0,\n        0.0,\n        0.0,\n"
             "        0.0\n    ],\n";

  // Prepare marker data containers
  QJsonObject refMarker;
  QJsonObject ddMarker;
  QJsonObject guardMarker;

  // Initialize all markers to zero defaults
  auto initZeroMarker = [](QJsonObject &m) {
    m["tx"] = 0.0;
    m["ty"] = 0.0;
    m["tz"] = 0.0;
    m["Rotation"] = QJsonArray{0.0, 0.0, 0.0, 0.0};
  };

  initZeroMarker(refMarker);
  initZeroMarker(ddMarker);

  // Guard marker default 0
  guardMarker["tx"] = 0.0;
  guardMarker["ty"] = 0.0;
  guardMarker["tz"] = 0.0;
  guardMarker["Rotation"] = QJsonArray{0.0, 0.0, 0.0, 0.0};

  // Parse marker data
  if (markerData.contains("RegisteredMarkersList")) {
    QJsonArray markers = markerData["RegisteredMarkersList"].toArray();

    for (const QJsonValue &markerVal : markers) {
      QJsonObject marker = markerVal.toObject();
      QString markerName = marker["MarkerName"].toString();

      if (markerName == "82001" || markerName == m_refIdEdit->text()) {
        QJsonObject top = marker["Top"].toObject();
        QJsonObject point = top["point"].toObject();
        QJsonObject rotation = top["rotation"].toObject();

        refMarker["tx"] = point["x"].toDouble();
        refMarker["ty"] = point["y"].toDouble();
        refMarker["tz"] = point["z"].toDouble();
        refMarker["Rotation"] =
            QJsonArray{rotation["x"].toDouble(), rotation["y"].toDouble(),
                       rotation["z"].toDouble(), rotation["w"].toDouble()};
      }

      // DD markers - match by prefix or user-specified DD marker ID
      if (markerName.startsWith("125") || markerName.startsWith("192") ||
          markerName == m_ddMarkerIdEdit->text()) {
        QJsonObject top = marker["Top"].toObject();
        QJsonObject point = top["point"].toObject();
        QJsonObject rotation = top["rotation"].toObject();

        ddMarker["tx"] = point["x"].toDouble();
        ddMarker["ty"] = point["y"].toDouble();
        ddMarker["tz"] = point["z"].toDouble();
        ddMarker["Rotation"] =
            QJsonArray{rotation["x"].toDouble(), rotation["y"].toDouble(),
                       rotation["z"].toDouble(), rotation["w"].toDouble()};
      }
    }
  }

  // Helper to format marker object (tx, ty, tz, Rotation order)
  auto formatMarker = [](const QString &name, const QJsonObject &m) {
    QString s = QString("    \"%1\": {\n").arg(name);
    s += QString("        \"tx\": %1,\n").arg(m["tx"].toDouble());
    s += QString("        \"ty\": %1,\n").arg(m["ty"].toDouble());
    s += QString("        \"tz\": %1,\n").arg(m["tz"].toDouble());
    QJsonArray rot = m["Rotation"].toArray();
    s += QString("        \"Rotation\": [\n            %1,\n            %2,\n  "
                 "          %3,\n            %4\n        ]\n")
             .arg(rot[0].toDouble())
             .arg(rot[1].toDouble())
             .arg(rot[2].toDouble())
             .arg(rot[3].toDouble());
    s += "    },\n";
    return s;
  };

  // 5. Marker_Reference
  jsonStr += formatMarker("Marker_Reference", refMarker);

  // 6. Marker_DD
  jsonStr += formatMarker("Marker_DD", ddMarker);

  // 7. GuardMarker
  jsonStr += formatMarker("GuardMarker", guardMarker);

  // 8. TwoD_Points
  jsonStr += "    \"TwoD_Points\": [],\n";

  // Load CMM data
  QJsonObject cmmData = loadCMMData();

  // 9. CMM_WorldPoints
  jsonStr += "    \"CMM_WorldPoints\": " +
             QString(QJsonDocument(cmmData.contains("CMM_WorldPoints")
                                       ? cmmData["CMM_WorldPoints"].toArray()
                                       : QJsonArray())
                         .toJson(QJsonDocument::Indented))
                 .trimmed()
                 .replace("\n", "\n    ") +
             ",\n";

  // 10. CMM_Dist_pts (last field - no trailing comma)
  jsonStr += "    \"CMM_Dist_pts\": " +
             QString(QJsonDocument(cmmData.contains("CMM_Dist_pts")
                                       ? cmmData["CMM_Dist_pts"].toArray()
                                       : QJsonArray())
                         .toJson(QJsonDocument::Indented))
                 .trimmed()
                 .replace("\n", "\n    ") +
             "\n";

  jsonStr += "}";

  QFile file(jsonPath);
  if (!file.open(QIODevice::WriteOnly)) {
    appendLog(QString("Error: Could not write %1").arg(jsonPath));
    return false;
  }
  file.write(jsonStr.toUtf8());
  file.close();

  // Update workflow
  if (captureType == "AP") {
    m_workflow->setApJsonPath(jsonPath);
  } else {
    m_workflow->setLpJsonPath(jsonPath);
  }

  appendLog(QString("Created %1").arg(jsonPath));
  return true;
}

QJsonObject CaptureWidget::loadCMMData() {
  // Try multiple paths for CMM_Points.json
  QStringList searchPaths = {
      QCoreApplication::applicationDirPath() + "/CMM_Points.json",
      QCoreApplication::applicationDirPath() + "/Config/CMM_Points.json",
      QCoreApplication::applicationDirPath() + "/Required/CMM_Points.json",
      QCoreApplication::applicationDirPath() + "/../Config/CMM_Points.json",
      QCoreApplication::applicationDirPath() + "/../../Config/CMM_Points.json",
      "Config/CMM_Points.json",
      "Required/CMM_Points.json",
      "../Config/CMM_Points.json",
      "../../Config/CMM_Points.json",
      "CMM_Points.json",
      "../CMM_Points.json",
      "../../CMM_Points.json"};

  for (const QString &path : searchPaths) {
    QFile file(path);
    if (file.open(QIODevice::ReadOnly)) {
      QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
      file.close();
      appendLog(QString("Loaded CMM data from: %1").arg(path));
      return doc.object();
    }
  }

  appendLog("Warning: CMM_Points.json not found in any search path");
  return QJsonObject();
}

void CaptureWidget::updateStatus(const QString &message, bool isError) {
  // Show status in connection status label
  if (m_connectionStatus) {
    m_connectionStatus->setText(message);
    if (isError) {
      m_connectionStatus->setStyleSheet(
          "color: #FF3333; font-size: 14px; font-weight: bold;");
    } else {
      m_connectionStatus->setStyleSheet(
          "color: #00FF88; font-size: 14px; font-weight: bold;");
    }
  }

  // Show errors as message box
  if (isError) {
    QMessageBox::warning(this, "Error", message);
  }
}

void CaptureWidget::appendLog(const QString &message) {
  // Show important messages in connection status label
  if (m_connectionStatus) {
    m_connectionStatus->setText(message);

    // Color based on message content - larger font and bright colors
    if (message.contains("Error", Qt::CaseInsensitive) ||
        message.contains("failed", Qt::CaseInsensitive)) {
      m_connectionStatus->setStyleSheet(
          "color: #FF3333; font-size: 14px; font-weight: bold;");
    } else if (message.contains("success", Qt::CaseInsensitive) ||
               message.contains("completed", Qt::CaseInsensitive) ||
               message.contains("imported", Qt::CaseInsensitive) ||
               message.contains("captured", Qt::CaseInsensitive)) {
      m_connectionStatus->setStyleSheet(
          "color: #00FF88; font-size: 14px; font-weight: bold;");
    } else {
      m_connectionStatus->setStyleSheet("color: #FFFFFF; font-size: 13px;");
    }
  }

  // Also log to debug output for development
  qDebug() << "[CaptureWidget]" << message;
}

void CaptureWidget::updatePreviewImage(QLabel *label,
                                       const QString &imagePath) {
  // Load the image using DicomLoader (works for DICOM and regular images)
  QImage image = DicomLoader::loadDicomPreview(imagePath, 0, 0);

  if (image.isNull()) {
    // Try loading as regular image
    image.load(imagePath);
  }

  if (!image.isNull()) {
    // Scale to fit label while maintaining aspect ratio
    QSize labelSize = label->size();
    if (labelSize.width() < 100 || labelSize.height() < 100) {
      labelSize = QSize(300, 250); // Default if label not sized yet
    }

    QPixmap pixmap = QPixmap::fromImage(image);
    QPixmap scaled =
        pixmap.scaled(labelSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    label->setPixmap(scaled);
  } else {
    label->setText(QString("Image: %1").arg(QFileInfo(imagePath).fileName()));
  }
}

bool CaptureWidget::eventFilter(QObject *watched, QEvent *event) {
  if (event->type() == QEvent::MouseButtonDblClick) {
    if (watched == m_apPreview && !m_apImagePath.isEmpty()) {
      showFullscreenImage(m_apImagePath);
      return true;
    } else if (watched == m_lpPreview && !m_lpImagePath.isEmpty()) {
      showFullscreenImage(m_lpImagePath);
      return true;
    }
  }
  return QWidget::eventFilter(watched, event);
}

void CaptureWidget::showFullscreenImage(const QString &imagePath) {
  QImage image = DicomLoader::loadDicomPreview(imagePath, 0, 0);
  if (image.isNull()) {
    image.load(imagePath);
  }

  if (image.isNull()) {
    return;
  }

  QDialog *dialog = new QDialog(this);
  dialog->setWindowTitle(QFileInfo(imagePath).fileName());
  dialog->setWindowFlags(Qt::Window | Qt::WindowCloseButtonHint);
  dialog->setAttribute(Qt::WA_DeleteOnClose);
  dialog->setStyleSheet(QString("QDialog { background-color: %1; }")
                            .arg(MedicalStyle::BACKGROUND));

  QVBoxLayout *layout = new QVBoxLayout(dialog);
  layout->setContentsMargins(10, 10, 10, 10);
  layout->setSpacing(10);

  // Scale image to fit screen (max 90% of available size)
  QSize availableSize = QApplication::primaryScreen()->availableSize() * 0.9;
  QPixmap pixmap = QPixmap::fromImage(image);
  QPixmap scaledPixmap = pixmap.scaled(availableSize, Qt::KeepAspectRatio,
                                       Qt::SmoothTransformation);

  QLabel *imageLabel = new QLabel(dialog);
  imageLabel->setPixmap(scaledPixmap);
  imageLabel->setAlignment(Qt::AlignCenter);
  layout->addWidget(imageLabel);

  // Close button
  QPushButton *closeButton = new QPushButton("CLOSE", dialog);
  closeButton->setFixedSize(120, 40);
  closeButton->setCursor(Qt::PointingHandCursor);
  closeButton->setStyleSheet(
      QString("QPushButton { background-color: %1; color: %2; border: none; "
              "border-radius: 6px; font-weight: bold; font-size: 13px; } "
              "QPushButton:hover { background-color: #ff3333; }")
          .arg(MedicalStyle::ERROR, MedicalStyle::TEXT_PRIMARY));
  connect(closeButton, &QPushButton::clicked, dialog, &QDialog::close);

  QHBoxLayout *buttonLayout = new QHBoxLayout();
  buttonLayout->addStretch();
  buttonLayout->addWidget(closeButton);
  buttonLayout->addStretch();
  layout->addLayout(buttonLayout);

  dialog->adjustSize();
  dialog->show();
}

void CaptureWidget::runRegistration(const QString &captureType) {
  QString imagePath = (captureType == "AP") ? m_apImagePath : m_lpImagePath;

  if (imagePath.isEmpty()) {
    QMessageBox::warning(
        this, "Error",
        QString("No %1 image loaded. Please import an image first.")
            .arg(captureType));
    return;
  }

  // Use the image's folder as the study folder (should be reserve)
  QFileInfo imageInfo(imagePath);
  QString imageFolder = imageInfo.absolutePath();

  // Find input JSON (should be in reserve)
  QString jsonPath = imageFolder + "/input_" + captureType + ".json";
  if (!QFile::exists(jsonPath)) {
    // Create input JSON if it doesn't exist
    QJsonObject emptyMarker;
    if (!createInputJson(captureType, emptyMarker, imagePath)) {
      QMessageBox::warning(this, "Error",
                           "Failed to create input JSON for registration.");
      return;
    }
  }

  // Find the registration executable
  QString appDir = QCoreApplication::applicationDirPath();
  QString parentDir = QFileInfo(appDir).absolutePath();
  QString exeSubPath = "2d_2d-2.0.0-win64/2d_2d.exe";

  QStringList searchPaths = {QDir::currentPath() + "/" + exeSubPath,
                             parentDir + "/" + exeSubPath,
                             appDir + "/" + exeSubPath};

  QString exePath;
  for (const QString &path : searchPaths) {
    if (QFileInfo::exists(path)) {
      exePath = path;
      break;
    }
  }

  if (exePath.isEmpty()) {
    QMessageBox::warning(this, "Error",
                         "Registration executable not found.\n"
                         "Expected: 2d_2d-2.0.0-win64/2d_2d.exe");
    return;
  }

  // Update status
  QLabel *statusLabel =
      (captureType == "AP") ? m_apStatusLabel : m_lpStatusLabel;
  statusLabel->setText("REGISTERING...");
  statusLabel->setStyleSheet(
      "color: #ff9500; font-size: 13px; font-weight: bold;");

  // Run registration in RESERVE folder
  QProcess *process = new QProcess(this);
  process->setWorkingDirectory(imageFolder); // CWD = Reserve

  QFileInfo jsonInfo(jsonPath);
  QStringList args;
  args << jsonInfo.fileName() << captureType; // 2nd arg is capture type (AP/LP)

  connect(
      process,
      static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(
          &QProcess::finished),
      this,
      [this, process, captureType, imageFolder,
       statusLabel](int exitCode, QProcess::ExitStatus /*status*/) {
        if (exitCode == 0) {
          statusLabel->setText("REGISTERED ✓");
          statusLabel->setStyleSheet(
              QString("color: %1; font-size: 13px; font-weight: bold;")
                  .arg(MedicalStyle::TEAL));

          // Check Output: reserve/Output/AP/IP/APIP.dcm
          QString searchPathDcm =
              QString("%1/Output/%2/IP/%2IP.dcm").arg(imageFolder, captureType);

          if (QFile::exists(searchPathDcm)) {
            // Update workflow with registered path
            if (captureType == "AP") {
              m_workflow->setRegisteredApPath(searchPathDcm);
            } else {
              m_workflow->setRegisteredLpPath(searchPathDcm);
            }
            // Update projection matrix path (Output folder)
            m_workflow->setProjectionMatrixPath(imageFolder + "/Output");

            emit registrationOutputReady(captureType, searchPathDcm);
            appendLog(QString("Registration complete (%1)").arg(captureType));
          } else {
            // Fallback to PNGs if DCM not generated
            QString searchPathPng =
                imageFolder + "/" + captureType + "_registered_flip.png";
            if (QFile::exists(searchPathPng)) {
              // Update workflow with registered path
              if (captureType == "AP") {
                m_workflow->setRegisteredApPath(searchPathPng);
              } else {
                m_workflow->setRegisteredLpPath(searchPathPng);
              }
              m_workflow->setProjectionMatrixPath(imageFolder + "/Output");

              emit registrationOutputReady(captureType, searchPathPng);
              appendLog(QString("Registration complete (%1)").arg(captureType));
            } else {
              statusLabel->setText("OUTPUT MISSING");
              statusLabel->setStyleSheet("color: red;");
              appendLog(
                  "Error: Registration exit code 0 but output not found at: " +
                  searchPathDcm);
            }
          }
        } else {
          statusLabel->setText("FAILED");
          statusLabel->setStyleSheet("color: red;");
          appendLog(
              QString("Registration failed. Exit code: %1").arg(exitCode));
        }
        process->deleteLater();
      });

  appendLog(QString("Starting registration in %1 with %2")
                .arg(imageFolder, jsonInfo.fileName()));
  process->start(exePath, args);
}

void CaptureWidget::setOnlineMode(bool online) {
  m_onlineMode = online;
  appendLog(QString("Mode changed to: %1").arg(online ? "ONLINE" : "OFFLINE"));

  // Enable/disable capture buttons based on mode
  if (m_captureApBtn) {
    m_captureApBtn->setEnabled(online);
    m_captureApBtn->setStyleSheet(
        online ? MedicalStyle::getPrimaryButtonStyleSheet()
               : "QPushButton { background-color: #333333; color: #666666; "
                 "border: none; "
                 "border-radius: 6px; font-weight: bold; font-size: 13px; "
                 "letter-spacing: "
                 "1px; }");
  }
  if (m_captureLpBtn) {
    m_captureLpBtn->setEnabled(online);
    m_captureLpBtn->setStyleSheet(
        online ? MedicalStyle::getPrimaryButtonStyleSheet()
               : "QPushButton { background-color: #333333; color: #666666; "
                 "border: none; "
                 "border-radius: 6px; font-weight: bold; font-size: 13px; "
                 "letter-spacing: "
                 "1px; }");
  }
}

QJsonObject CaptureWidget::loadOfflineCMMData() {
  // Load from the static CMM_Points.json - for offline mode / manual entry
  return loadCMMData(); // Same function, uses CMM_Points.json
}

void CaptureWidget::saveCapturedCMMData(const QJsonObject &markerData) {
  // Save captured CMM points from camera to Captured_CMM_Points.json
  QString studyFolder = m_workflow->studyFolder();
  if (studyFolder.isEmpty()) {
    studyFolder = QCoreApplication::applicationDirPath();
  }

  QString capturedPath = studyFolder + "/Captured_CMM_Points.json";

  QJsonObject cmmData;

  // Extract CMM-related points from marker data
  if (markerData.contains("CMM_WorldPoints")) {
    cmmData["CMM_WorldPoints"] = markerData["CMM_WorldPoints"];
  }
  if (markerData.contains("CMM_Dist_pts")) {
    cmmData["CMM_Dist_pts"] = markerData["CMM_Dist_pts"];
  }

  // Add timestamp
  cmmData["CapturedAt"] =
      QDateTime::currentDateTime().toString(Qt::ISODateWithMs);
  cmmData["Mode"] = "ONLINE";

  QFile file(capturedPath);
  if (file.open(QIODevice::WriteOnly)) {
    file.write(QJsonDocument(cmmData).toJson(QJsonDocument::Indented));
    file.close();
    appendLog(QString("Saved captured CMM points to: %1").arg(capturedPath));
  } else {
    appendLog(QString("Error: Could not save captured CMM points to: %1")
                  .arg(capturedPath));
  }
}

void CaptureWidget::createRequiredFolders() {
  QStringList folders = {"reserve",      "Output",    "Output/AP",
                         "Output/AP/IP", "Output/LP", "Output/LP/IP"};
  QString basePath = m_workflow->studyFolder();
  if (basePath.isEmpty()) {
    basePath = QCoreApplication::applicationDirPath();
  }

  for (const QString &folder : folders) {
    QDir dir(basePath);
    if (!dir.exists(folder)) {
      dir.mkpath(folder);
    }
  }

  // Copy dependencies to reserve from the "Required" folder
  // Required/ contains: config.json and meta/0.dcm
  QString reservePath = basePath + "/reserve";

  // Find the Required folder
  QString requiredFolder;
  QStringList requiredSearchPaths = {
      QCoreApplication::applicationDirPath() + "/Required",
      QCoreApplication::applicationDirPath() + "/../Required",
      QCoreApplication::applicationDirPath() + "/../../Required",
      "Required",
      "../Required",
      "../../Required"};

  for (const QString &path : requiredSearchPaths) {
    if (QDir(path).exists()) {
      requiredFolder = QDir(path).absolutePath();
      break;
    }
  }

  if (requiredFolder.isEmpty()) {
    qDebug() << "[CaptureWidget] WARNING: 'Required' folder not found in any "
                "search path";
    return;
  }

  qDebug() << "[CaptureWidget] Using Required folder:" << requiredFolder;

  // 1. Copy config.json to reserve/config.json
  QString configSource = requiredFolder + "/config.json";
  if (QFile::exists(configSource)) {
    QString configDest = reservePath + "/config.json";
    if (!QFile::exists(configDest)) {
      QFile::copy(configSource, configDest);
      qDebug() << "[CaptureWidget] Copied config.json to reserve";
    }
  }

  // 2. Copy meta/ folder (and all files inside) to reserve/meta/
  QString metaSource = requiredFolder + "/meta";
  if (QDir(metaSource).exists()) {
    QString metaDest = reservePath + "/meta";
    QDir destDir(metaDest);
    if (!destDir.exists()) {
      destDir.mkpath(".");
    }
    QDir sourceDir(metaSource);
    QFileInfoList files =
        sourceDir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot);
    for (const QFileInfo &fileInfo : files) {
      QString destFile = destDir.filePath(fileInfo.fileName());
      if (!QFile::exists(destFile)) {
        QFile::copy(fileInfo.absoluteFilePath(), destFile);
        qDebug() << "[CaptureWidget] Copied" << fileInfo.fileName()
                 << "to reserve/meta/";
      }
    }
  }
}

bool CaptureWidget::copyToReserve(const QString &sourcePath,
                                  QString &destPath,
                                  const QString &captureType) {
  if (sourcePath.isEmpty())
    return false;

  if (!QFile::exists(sourcePath))
    return false;

  createRequiredFolders();

  // User requested AP images to be renamed to AP.dcm and LP to LP.dcm
  QString filename = QString("%1.dcm").arg(captureType);

  QString basePath = m_workflow->studyFolder();
  if (basePath.isEmpty()) {
    basePath = QCoreApplication::applicationDirPath();
  }

  destPath = basePath + "/reserve/" + filename;

  // If a file already exists there with the same name, remove it first
  if (QFile::exists(destPath)) {
    QFile::remove(destPath);
  }

  // Ideally we should convert non-DCM images here, but simply copying for now
  // to match structure. This assumes user imports DICOMs mostly or we handle
  // logic later.
  return QFile::copy(sourcePath, destPath);
}
