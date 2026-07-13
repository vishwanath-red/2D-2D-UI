#include "TrackingWidget.h"
#include "MedicalStyle.h"
#include "WorkflowManager.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QTemporaryFile>
#include <QVBoxLayout>
#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

// DCMTK for DICOM support
#include <dcmtk/dcmdata/dctk.h>
#include <dcmtk/dcmimgle/dcmimage.h>

TrackingWidget::TrackingWidget(WorkflowManager *workflow, QWidget *parent)
    : QWidget(parent), m_workflow(workflow),
      m_overlay(new TrackingOverlay(this)),
      m_tracker(new AtracsysTracker(this)),
      m_stlModelPath("") {  // Empty: STL only rendered when user explicitly selects a file
  setupUI();

  // Connect workflow signals
  connect(m_workflow, &WorkflowManager::workflowDataChanged, this,
          &TrackingWidget::onWorkflowDataChanged);

  // Connect tracker signals
  connect(m_tracker, &AtracsysTracker::trackerDataReceived, this,
          &TrackingWidget::onTrackerDataReceived);
  connect(m_tracker, &AtracsysTracker::markersDetected, this,
          &TrackingWidget::onMarkersDetected);
  connect(m_tracker, &AtracsysTracker::connectionError, this,
          &TrackingWidget::onConnectionError);

  m_fpsTimer.start();
}

TrackingWidget::~TrackingWidget() {
  if (m_tracker) {
    m_tracker->stopTracking();
  }
}

void TrackingWidget::setupUI() {
  QVBoxLayout *mainLayout = new QVBoxLayout(this);
  mainLayout->setSpacing(4);
  mainLayout->setContentsMargins(10, 10, 10, 10);

  // Header
  QWidget *header = new QWidget(this);
  header->setStyleSheet(MedicalStyle::getHeaderStyleSheet());
  QHBoxLayout *headerLayout = new QHBoxLayout(header);
  headerLayout->setContentsMargins(10, 5, 10, 5); // Minimal internal margins

  QLabel *titleLabel = new QLabel("REAL-TIME TRACKING", this);
  titleLabel->setStyleSheet(MedicalStyle::getTitleStyleSheet());
  headerLayout->addWidget(titleLabel);

  headerLayout->addStretch();

  m_fpsLabel = new QLabel("FPS: --", this);
  m_fpsLabel->setStyleSheet(
      QString("color: %1; font-size: 12px; font-weight: bold;")
          .arg(MedicalStyle::TEXT_MUTED));
  headerLayout->addWidget(m_fpsLabel);

  m_statusLabel = new QLabel("IDLE", this);
  m_statusLabel->setStyleSheet(
      QString(
          "color: %1; font-size: 11px; font-weight: bold; padding: 2px 8px; "
          "background-color: %2; border-radius: 4px;")
          .arg(MedicalStyle::TEXT_DIM, MedicalStyle::BORDER_DARK));
  headerLayout->addWidget(m_statusLabel);

  QPushButton *hideBtn = new QPushButton("Hide Details", this);
  hideBtn->setCheckable(true);
  hideBtn->setMinimumSize(100, 28);
  hideBtn->setCursor(Qt::PointingHandCursor);
  hideBtn->setStyleSheet(MedicalStyle::getToggleButtonStyleSheet());
  headerLayout->addWidget(hideBtn);

  mainLayout->addWidget(header, 0);

  // ── Top Connection Bar (Compact) ────────────────────────────────────
  QWidget *topBar = new QWidget(this);
  topBar->setStyleSheet(MedicalStyle::getPanelStyleSheet());
  topBar->setFixedHeight(66);
  QHBoxLayout *topLayout = new QHBoxLayout(topBar);
  topLayout->setContentsMargins(10, 4, 10, 4);
  topLayout->setSpacing(8);

  QLabel *urlLbl = new QLabel("URL:", topBar);
  urlLbl->setStyleSheet(MedicalStyle::getMutedLabelStyleSheet());
  topLayout->addWidget(urlLbl);
  
  m_trackerUrlEdit = new QLineEdit("http://127.0.0.1:8081/GetCameraData", topBar);
  m_trackerUrlEdit->setFixedHeight(36);
  m_trackerUrlEdit->setStyleSheet(MedicalStyle::getCompactInputStyleSheet());
  topLayout->addWidget(m_trackerUrlEdit, 1);

  QFrame *vSep1 = new QFrame(topBar); vSep1->setFrameShape(QFrame::VLine); vSep1->setStyleSheet("color: #252525;");
  topLayout->addWidget(vSep1);

  QLabel *toolLbl = new QLabel("Tool:", topBar);
  toolLbl->setStyleSheet(MedicalStyle::getMutedLabelStyleSheet());
  topLayout->addWidget(toolLbl);

  m_toolIdEdit = new QLineEdit("11001", topBar);
  m_toolIdEdit->setFixedHeight(36); m_toolIdEdit->setFixedWidth(80);
  m_toolIdEdit->setStyleSheet(MedicalStyle::getCompactInputStyleSheet());
  m_toolIdEdit->setPlaceholderText("Tool ID");
  topLayout->addWidget(m_toolIdEdit);

  QLabel *refLbl = new QLabel("Ref:", topBar);
  refLbl->setStyleSheet(MedicalStyle::getMutedLabelStyleSheet());
  topLayout->addWidget(refLbl);

  m_refIdEdit = new QLineEdit("54320", topBar);
  m_refIdEdit->setFixedHeight(36); m_refIdEdit->setFixedWidth(80);
  m_refIdEdit->setStyleSheet(MedicalStyle::getCompactInputStyleSheet());
  m_refIdEdit->setPlaceholderText("Ref ID");
  topLayout->addWidget(m_refIdEdit);

  QFrame *vSep2 = new QFrame(topBar); vSep2->setFrameShape(QFrame::VLine); vSep2->setStyleSheet("color: #252525;");
  topLayout->addWidget(vSep2);

  m_selectSTLBtn = new QPushButton(QString::fromUtf8("⬡ STL"), topBar);
  m_selectSTLBtn->setFixedSize(60, 36); m_selectSTLBtn->setCursor(Qt::PointingHandCursor);
  m_selectSTLBtn->setStyleSheet(MedicalStyle::getSecondaryButtonStyleSheet());
  connect(m_selectSTLBtn, &QPushButton::clicked, this, &TrackingWidget::onSelectSTLModel);
  topLayout->addWidget(m_selectSTLBtn);

  m_clearSTLBtn = new QPushButton(QString::fromUtf8("✕ STL"), topBar);
  m_clearSTLBtn->setFixedSize(60, 36); m_clearSTLBtn->setCursor(Qt::PointingHandCursor);
  m_clearSTLBtn->setStyleSheet(MedicalStyle::getSecondaryButtonStyleSheet());
  connect(m_clearSTLBtn, &QPushButton::clicked, this, &TrackingWidget::onClearSTLModel);
  topLayout->addWidget(m_clearSTLBtn);

  m_loadFolderBtn = new QPushButton(QString::fromUtf8("📂 Folder"), topBar);
  m_loadFolderBtn->setFixedSize(90, 36); m_loadFolderBtn->setCursor(Qt::PointingHandCursor);
  m_loadFolderBtn->setStyleSheet(MedicalStyle::getSecondaryButtonStyleSheet());
  connect(m_loadFolderBtn, &QPushButton::clicked, this, &TrackingWidget::onLoadOutputFolder);
  topLayout->addWidget(m_loadFolderBtn);

  mainLayout->addWidget(topBar, 0);

  // ── Body: sidebar (left) + overlay (right) ────────────────────────────
  QWidget *body = new QWidget(this);
  QHBoxLayout *bodyLayout = new QHBoxLayout(body);
  bodyLayout->setSpacing(8);
  bodyLayout->setContentsMargins(0, 0, 0, 0);

  // ── Left Sidebar (~220px) ────────────────────────────────────────────
  m_controlBar = new QWidget(body);
  m_controlBar->setFixedWidth(220);
  m_controlBar->setStyleSheet(MedicalStyle::getPanelStyleSheet());
  bodyLayout->addWidget(m_controlBar);

  m_overlay->setMinimumHeight(300);
  m_overlay->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  m_overlay->setStyleSheet(
      "background-color: #080808; border: 1px solid #1a1a1a; border-radius: 10px;");
  bodyLayout->addWidget(m_overlay, 1);
  
  mainLayout->addWidget(body, 1);

  QVBoxLayout *controlLayout = new QVBoxLayout(m_controlBar);
  controlLayout->setContentsMargins(12, 12, 12, 12);
  controlLayout->setSpacing(8);

  auto mkBtn = [&](const QString &t) -> QPushButton * {
    auto *b = new QPushButton(t, m_controlBar);
    b->setFixedHeight(32);
    b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    b->setCursor(Qt::PointingHandCursor);
    b->setStyleSheet(MedicalStyle::getSecondaryButtonStyleSheet());
    return b;
  };
  auto mkSep = [&]() -> QFrame * {
    auto *f = new QFrame(m_controlBar);
    f->setFrameShape(QFrame::HLine);
    f->setStyleSheet("color: #252525; margin: 6px 0;");
    return f;
  };
  auto mkLbl = [&](const QString &t) -> QLabel * {
    auto *l = new QLabel(t, m_controlBar);
    l->setStyleSheet("color: #555; font-size: 10px; font-weight: 700; letter-spacing: 1px;");
    return l;
  };

  // ── Block 2: Actions ──
  m_startBtn = new QPushButton(QString::fromUtf8("▶ START TRACKING"), m_controlBar);
  m_startBtn->setFixedHeight(40); m_startBtn->setCursor(Qt::PointingHandCursor);
  m_startBtn->setStyleSheet(MedicalStyle::getPrimaryButtonStyleSheet());
  connect(m_startBtn, &QPushButton::clicked, this, &TrackingWidget::onStartTracking);
  controlLayout->addWidget(m_startBtn);

  m_stopBtn = new QPushButton(QString::fromUtf8("■ STOP TRACKING"), m_controlBar);
  m_stopBtn->setFixedHeight(32); m_stopBtn->setCursor(Qt::PointingHandCursor);
  m_stopBtn->setEnabled(false); m_stopBtn->setStyleSheet(MedicalStyle::getDangerButtonStyleSheet());
  connect(m_stopBtn, &QPushButton::clicked, this, &TrackingWidget::onStopTracking);
  controlLayout->addWidget(m_stopBtn);

  m_markersLabel = new QLabel("Markers: --", m_controlBar);
  m_markersLabel->setAlignment(Qt::AlignCenter);
  m_markersLabel->setStyleSheet(QString("color: %1; font-size: 11px; font-weight: bold; margin-top: 4px;").arg(MedicalStyle::TEXT_DARKER));
  controlLayout->addWidget(m_markersLabel);

  controlLayout->addWidget(mkSep());

  // ── Block 3: View Tools ──
  controlLayout->addWidget(mkLbl("VIEW CONTROLS"));

  // Rotate row
  QHBoxLayout *rotLayout = new QHBoxLayout(); rotLayout->setSpacing(4);
  auto *rotAP = mkBtn(QString::fromUtf8("⟳ AP"));
  connect(rotAP, &QPushButton::clicked, m_overlay, &TrackingOverlay::rotateAPImage);
  rotLayout->addWidget(rotAP);
  auto *rotLP = mkBtn(QString::fromUtf8("⟳ LP"));
  connect(rotLP, &QPushButton::clicked, m_overlay, &TrackingOverlay::rotateLateralImage);
  rotLayout->addWidget(rotLP);
  controlLayout->addLayout(rotLayout);

  // Flip AP row
  controlLayout->addWidget(mkLbl("FLIP AP"));
  QHBoxLayout *flipAPLayout = new QHBoxLayout(); flipAPLayout->setSpacing(4);
  auto *flipAPH = mkBtn(QString::fromUtf8("↔ Horiz"));
  connect(flipAPH, &QPushButton::clicked, m_overlay, &TrackingOverlay::flipAPHorizontal);
  flipAPLayout->addWidget(flipAPH);
  auto *flipAPV = mkBtn(QString::fromUtf8("↕ Vert"));
  connect(flipAPV, &QPushButton::clicked, m_overlay, &TrackingOverlay::flipAPVertical);
  flipAPLayout->addWidget(flipAPV);
  controlLayout->addLayout(flipAPLayout);

  // Flip LP row
  controlLayout->addWidget(mkLbl("FLIP LP"));
  QHBoxLayout *flipLPLayout = new QHBoxLayout(); flipLPLayout->setSpacing(4);
  auto *flipLPH = mkBtn(QString::fromUtf8("↔ Horiz"));
  connect(flipLPH, &QPushButton::clicked, m_overlay, &TrackingOverlay::flipLatHorizontal);
  flipLPLayout->addWidget(flipLPH);
  auto *flipLPV = mkBtn(QString::fromUtf8("↕ Vert"));
  connect(flipLPV, &QPushButton::clicked, m_overlay, &TrackingOverlay::flipLatVertical);
  flipLPLayout->addWidget(flipLPV);
  controlLayout->addLayout(flipLPLayout);

  // Clear button — resets all overlays (points, zoom, pan, flip, rotation)
  auto *clearBtn = new QPushButton(QString::fromUtf8("✕  CLEAR ALL"), m_controlBar);
  clearBtn->setFixedHeight(32);
  clearBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  clearBtn->setCursor(Qt::PointingHandCursor);
  clearBtn->setStyleSheet(
      "QPushButton { background-color: #1a0808; border: 1px solid #5a1a1a;"
      "  border-radius: 5px; color: #cc4444; font-size: 10px; font-weight: 700; }"
      "QPushButton:hover { background-color: #280d0d; border-color: #cc4444; color: #ff5555; }"
      "QPushButton:pressed { background-color: #0d0404; }");
  connect(clearBtn, &QPushButton::clicked, m_overlay, &TrackingOverlay::clearAllOverlays);
  controlLayout->addWidget(clearBtn);

  m_pickPointsBtn = new QPushButton("Pick Points", m_controlBar);
  m_pickPointsBtn->setCheckable(true); m_pickPointsBtn->setFixedHeight(32);
  m_pickPointsBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  m_pickPointsBtn->setCursor(Qt::PointingHandCursor);
  m_pickPointsBtn->setStyleSheet(MedicalStyle::getToggleButtonStyleSheet());
  connect(m_pickPointsBtn, &QPushButton::clicked, this, &TrackingWidget::onPickPoints);
  controlLayout->addWidget(m_pickPointsBtn);

  m_calcAccuracyBtn = mkBtn("Calc 2D Accuracy");
  connect(m_calcAccuracyBtn, &QPushButton::clicked, this, &TrackingWidget::onCalculateAccuracy);
  controlLayout->addWidget(m_calcAccuracyBtn);

  QHBoxLayout *tglLayout = new QHBoxLayout(); tglLayout->setSpacing(6);
  auto *projBtn = new QPushButton("Proj", m_controlBar);
  projBtn->setCheckable(true); projBtn->setChecked(true); projBtn->setFixedHeight(32);
  projBtn->setCursor(Qt::PointingHandCursor); projBtn->setStyleSheet(MedicalStyle::getToggleButtonStyleSheet());
  connect(projBtn, &QPushButton::toggled, m_overlay, &TrackingOverlay::setShowProjection);
  tglLayout->addWidget(projBtn);
  auto *rulerBtn = new QPushButton("Scale", m_controlBar);
  rulerBtn->setCheckable(true); rulerBtn->setChecked(false); rulerBtn->setFixedHeight(32);
  rulerBtn->setCursor(Qt::PointingHandCursor); rulerBtn->setStyleSheet(MedicalStyle::getToggleButtonStyleSheet());
  connect(rulerBtn, &QPushButton::toggled, m_overlay, &TrackingOverlay::setShowRuler);
  tglLayout->addWidget(rulerBtn);
  controlLayout->addLayout(tglLayout);

  controlLayout->addWidget(mkSep());

  // ── Block 4: Adjustments ──
  controlLayout->addWidget(mkLbl("IMAGE ADJUST"));

  QHBoxLayout *bLayout = new QHBoxLayout(); bLayout->setSpacing(4);
  auto *bD = mkBtn(QString::fromUtf8("☀−"));
  connect(bD, &QPushButton::clicked, this, [this]() { m_overlay->adjustBrightness(-10);
    m_bcLabel->setText(QString("B:%1 C:%2").arg(m_overlay->brightness()).arg(m_overlay->contrast(),0,'f',1)); });
  bLayout->addWidget(bD);
  auto *bU = mkBtn(QString::fromUtf8("☀+"));
  connect(bU, &QPushButton::clicked, this, [this]() { m_overlay->adjustBrightness(10);
    m_bcLabel->setText(QString("B:%1 C:%2").arg(m_overlay->brightness()).arg(m_overlay->contrast(),0,'f',1)); });
  bLayout->addWidget(bU);
  controlLayout->addLayout(bLayout);

  QHBoxLayout *cLayout = new QHBoxLayout(); cLayout->setSpacing(4);
  auto *cD = mkBtn(QString::fromUtf8("◐−"));
  connect(cD, &QPushButton::clicked, this, [this]() { m_overlay->adjustContrast(-0.1f);
    m_bcLabel->setText(QString("B:%1 C:%2").arg(m_overlay->brightness()).arg(m_overlay->contrast(),0,'f',1)); });
  cLayout->addWidget(cD);
  auto *cU = mkBtn(QString::fromUtf8("◐+"));
  connect(cU, &QPushButton::clicked, this, [this]() { m_overlay->adjustContrast(0.1f);
    m_bcLabel->setText(QString("B:%1 C:%2").arg(m_overlay->brightness()).arg(m_overlay->contrast(),0,'f',1)); });
  cLayout->addWidget(cU);
  controlLayout->addLayout(cLayout);

  auto *bcR = mkBtn(QString::fromUtf8("↺ Reset View"));
  connect(bcR, &QPushButton::clicked, this, [this]() { 
    m_overlay->resetBrightnessContrast(); 
    m_overlay->resetZoom();
    m_bcLabel->setText("B:0 C:1.0"); 
  });
  controlLayout->addWidget(bcR);

  m_bcLabel = new QLabel("B:0 C:1.0", m_controlBar);
  m_bcLabel->setAlignment(Qt::AlignCenter);
  m_bcLabel->setStyleSheet(QString("color: %1; font-size: 10px; margin-top: 2px;").arg(MedicalStyle::TEXT_MUTED));
  controlLayout->addWidget(m_bcLabel);

  controlLayout->addStretch();

  connect(hideBtn, &QPushButton::toggled, this, [this, hideBtn, topBar](bool checked) {
    m_controlBar->setVisible(!checked);
    topBar->setVisible(!checked);
    hideBtn->setText(checked ? "Show Settings" : "Hide Settings");
  });
}

void TrackingWidget::onWorkflowDataChanged() {
  // Sync camera/tracker settings from WorkflowManager (set during Capture/SETUP)
  QString wfUrl = m_workflow->trackerUrl();
  if (!wfUrl.isEmpty() && m_trackerUrlEdit->text() != wfUrl) {
    m_trackerUrlEdit->setText(wfUrl);
    appendLog("Tracker URL synced from Setup");
  }
  QString wfToolId = m_workflow->toolId();
  if (!wfToolId.isEmpty() && m_toolIdEdit->text() != wfToolId) {
    m_toolIdEdit->setText(wfToolId);
  }
  QString wfRefId = m_workflow->refId();
  if (!wfRefId.isEmpty() && m_refIdEdit->text() != wfRefId) {
    m_refIdEdit->setText(wfRefId);
  }

  // Get image paths from workflow manager
  QString apPath = m_workflow->registeredApPath();
  QString lpPath = m_workflow->registeredLpPath();
  QString projPath = m_workflow->projectionMatrixPath();

  // Force usage of APIP/LPIP images for tracking (matching MATLAB)
  // even if workflow provided other paths (like APFlip from registration)
  QString folder = m_workflow->studyFolder();
  if (!folder.isEmpty()) {
    // Check for APIP.dcm
    QString outPath = QDir(folder).filePath("Output/AP/IP/APIP.dcm");
    if (QFile::exists(outPath)) {
      apPath = outPath;
    } else if (apPath.isEmpty() || !QFile::exists(apPath)) {
      // Fallback to APFlip if APIP missing and input path invalid
      outPath = QDir(folder).filePath("Output/AP/IP/APFlip.dcm");
      if (QFile::exists(outPath)) {
        apPath = outPath;
      }
    }

    // Check for LPIP.dcm
    outPath = QDir(folder).filePath("Output/LP/IP/LPIP.dcm");
    if (QFile::exists(outPath)) {
      lpPath = outPath;
    } else if (lpPath.isEmpty() || !QFile::exists(lpPath)) {
      // Fallback to LPFlip if LPIP missing and input path invalid
      outPath = QDir(folder).filePath("Output/LP/IP/LPFlip.dcm");
      if (QFile::exists(outPath)) {
        lpPath = outPath;
      }
    }

    if (projPath.isEmpty()) {
      projPath = QDir(folder).filePath("Output");
    }
  }

  if (!apPath.isEmpty() && QFile::exists(apPath) && apPath != m_apImagePath) {
    m_apImagePath = apPath;
    appendLog("AP image loaded: " + QFileInfo(apPath).fileName());
  }
  if (!lpPath.isEmpty() && QFile::exists(lpPath) &&
      lpPath != m_lateralImagePath) {
    m_lateralImagePath = lpPath;
    appendLog("LP image loaded: " + QFileInfo(lpPath).fileName());
  }
  if (!projPath.isEmpty() && projPath != m_projMatrixPath) {
    m_projMatrixPath = projPath;
    appendLog("Projection matrices path: " + projPath);
  }

  // Load images and matrices if at least one image path is set
  if (!m_apImagePath.isEmpty() || !m_lateralImagePath.isEmpty()) {
    loadImages();
  }
  if (!m_projMatrixPath.isEmpty()) {
    loadProjectionMatrices(m_projMatrixPath);
  }
}

void TrackingWidget::loadImages() {
  auto loadDicomOrImage = [](const QString &path) -> QImage {
    if (path.isEmpty())
      return QImage();
    // Try DCMTK first for DICOM files
    DicomImage *dicomImg = new DicomImage(path.toStdString().c_str());
    if (dicomImg && dicomImg->getStatus() == EIS_Normal) {
      int width = dicomImg->getWidth();
      int height = dicomImg->getHeight();

      dicomImg->setMinMaxWindow();
      Uint8 *pixelData = (Uint8 *)dicomImg->getOutputData(8);

      if (pixelData) {
        cv::Mat grayscale(height, width, CV_8UC1, pixelData);
        cv::Mat color;
        cv::cvtColor(grayscale, color, cv::COLOR_GRAY2BGR);
        QImage img(color.data, color.cols, color.rows,
                   static_cast<int>(color.step), QImage::Format_BGR888);
        QImage result = img.copy();
        delete dicomImg;
        return result;
      }
    }
    delete dicomImg;

    // Fallback to OpenCV for regular images
    cv::Mat mat = cv::imread(path.toStdString(), cv::IMREAD_GRAYSCALE);
    if (!mat.empty()) {
      cv::Mat color;
      cv::cvtColor(mat, color, cv::COLOR_GRAY2BGR);
      QImage img(color.data, color.cols, color.rows,
                 static_cast<int>(color.step), QImage::Format_BGR888);
      return img.copy();
    }

    return QImage();
  };

  // Load AP image
  QImage apImage = loadDicomOrImage(m_apImagePath);
  if (!apImage.isNull()) {
    m_apHeight = apImage.height();
    m_overlay->setAPImage(apImage);
    appendLog("AP image displayed");
  }

  // Load Lateral image
  QImage latImage = loadDicomOrImage(m_lateralImagePath);
  if (!latImage.isNull()) {
    m_lateralHeight = latImage.height();
    m_overlay->setLateralImage(latImage);
    appendLog("LP image displayed");
  }
}

void TrackingWidget::loadProjectionMatrices(const QString &path) {
  QDir dir(path);
  QString apJsonPath = dir.filePath("AP/outputAP.json");
  QString lpJsonPath = dir.filePath("LP/outputLP.json");

  auto loadMatrixFromJson = [](const QString &jsonPath) -> QMatrix4x4 {
    QMatrix4x4 matrix;
    QFile file(jsonPath);
    if (!file.open(QIODevice::ReadOnly)) {
      return matrix;
    }

    QByteArray data = file.readAll();
    file.close();

    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (!doc.isObject()) {
      return matrix;
    }

    QJsonObject root = doc.object();
    QJsonArray resultMatrix = root["Result_Matrix"].toArray();

    for (int row = 0; row < resultMatrix.size() && row < 4; ++row) {
      QJsonArray rowArray = resultMatrix[row].toArray();
      for (int col = 0; col < rowArray.size() && col < 4; ++col) {
        matrix(row, col) = static_cast<float>(rowArray[col].toDouble());
      }
    }

    return matrix;
  };

  QMatrix4x4 P_AP = loadMatrixFromJson(apJsonPath);
  QMatrix4x4 P_Lateral = loadMatrixFromJson(lpJsonPath);

  // Apply Y-Flip to match MATLAB logic
  if (m_apHeight > 0) {
    QMatrix4x4 flipAP;
    flipAP.setToIdentity();
    // flipAP(1, 1) = -1.0f;
    // flipAP(1, 2) = static_cast<float>(m_apHeight);
    P_AP = flipAP * P_AP;
  }

  if (m_lateralHeight > 0) {
    QMatrix4x4 flipLat;
    flipLat.setToIdentity();
    // flipLat(1, 1) = -1.0f;
    // flipLat(1, 2) = static_cast<float>(m_lateralHeight);
    P_Lateral = flipLat * P_Lateral;
  }

  m_currentP_AP = P_AP;
  m_currentP_LP = P_Lateral;

  m_overlay->setAPProjectionMatrix(P_AP);
  m_overlay->setLateralProjectionMatrix(P_Lateral);
  appendLog("Projection matrices loaded");
}

void TrackingWidget::onStartTracking() {
  // Load STL model (optional)
  if (!m_stlModelPath.isEmpty()) {
    if (!m_overlay->loadToolModel(m_stlModelPath)) {
      appendLog("WARNING: Could not load STL model. Tracking will proceed without it.");
    }
  } else {
    appendLog("No STL model selected. Proceeding without 3D tool model.");
  }

  // Set tracker URL
  m_tracker->setTrackerUrl(m_trackerUrlEdit->text());

  // Reset connection verified flag - will be set true on first successful data
  m_connectionVerified = false;

  // Start tracking at ~60 FPS
  m_tracker->startTracking(16);

  m_startBtn->setEnabled(false);
  m_stopBtn->setEnabled(true);
  m_isTracking = true;

  // Show CONNECTING state until first successful data received
  m_statusLabel->setText("CONNECTING...");
  m_statusLabel->setStyleSheet(
      "color: #ff9500; font-size: 13px; font-weight: bold; padding: 4px 12px; "
      "background-color: #2a2010; border-radius: 4px;");

  m_frameCount = 0;
  m_fpsTimer.restart();

  appendLog("Connecting to camera...");
}

void TrackingWidget::onStopTracking() {
  m_tracker->stopTracking();

  m_startBtn->setEnabled(true);
  m_stopBtn->setEnabled(false);
  m_isTracking = false;

  m_statusLabel->setText("STOPPED");
  m_statusLabel->setStyleSheet(
      "color: #888888; font-size: 13px; font-weight: bold; padding: 4px 12px; "
      "background-color: #1a1a1a; border-radius: 4px;");

  appendLog("Tracking stopped");
  emit trackingStopped();
}

void TrackingWidget::onSelectSTLModel() {
  QString fileName = QFileDialog::getOpenFileName(
      this, "Select STL Model", "", "STL Files (*.stl);;All Files (*)");

  if (!fileName.isEmpty()) {
    m_stlModelPath = fileName;
    // Load immediately — works whether tracking is running or not
    if (m_overlay->loadToolModel(m_stlModelPath)) {
      appendLog("STL loaded: " + QFileInfo(fileName).fileName());
    } else {
      appendLog("WARNING: STL failed to load: " + QFileInfo(fileName).fileName());
      m_stlModelPath.clear(); // reset so line fallback is used
    }
  }
}

void TrackingWidget::onClearSTLModel() {
  m_stlModelPath = "";
  m_overlay->clearToolModel();
  appendLog("STL model cleared. Using line visualization.");
}

void TrackingWidget::onLoadOutputFolder() {
  QString startDir = m_projMatrixPath.isEmpty() ? QDir::homePath() : m_projMatrixPath;
  QString selectedFolder = QFileDialog::getExistingDirectory(
      this, "Select Output Folder (with AP and LP subfolders)", startDir,
      QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);

  if (selectedFolder.isEmpty()) {
    return; // User cancelled
  }

  // Check for required files
  QString apImage = QDir(selectedFolder).filePath("AP/IP/APIP.dcm");
  QString lpImage = QDir(selectedFolder).filePath("LP/IP/LPIP.dcm");

  // Try alternate naming convention
  if (!QFileInfo::exists(apImage)) {
    apImage = QDir(selectedFolder).filePath("AP/IP/APFlip.dcm");
  }
  if (!QFileInfo::exists(lpImage)) {
    lpImage = QDir(selectedFolder).filePath("LP/IP/LPFlip.dcm");
  }

  // Check for JSON projection matrix files
  QString apJson = QDir(selectedFolder).filePath("AP/outputAP.json");
  QString lpJson = QDir(selectedFolder).filePath("LP/outputLP.json");

  // Require at least one image and at least one projection matrix
  bool hasAnyImage = QFileInfo::exists(apImage) || QFileInfo::exists(lpImage);
  bool hasAnyJson  = QFileInfo::exists(apJson)  || QFileInfo::exists(lpJson);

  if (!hasAnyImage || !hasAnyJson) {
    QStringList missingFiles;
    if (!QFileInfo::exists(apImage) && !QFileInfo::exists(lpImage))
      missingFiles << "No AP or LP image found (APIP.dcm / APFlip.dcm, LPIP.dcm / LPFlip.dcm)";
    if (!QFileInfo::exists(apJson) && !QFileInfo::exists(lpJson))
      missingFiles << "No projection JSON found (AP/outputAP.json or LP/outputLP.json)";
    QMessageBox::warning(
        this, "Invalid Folder",
        QString("The selected folder is missing required files:\n%1")
            .arg(missingFiles.join("\n")));
    return;
  }

  // Clear paths that don't exist so the overlay shows single-view
  if (!QFileInfo::exists(apImage)) apImage.clear();
  if (!QFileInfo::exists(lpImage)) lpImage.clear();

  // Update paths
  m_apImagePath = apImage;
  m_lateralImagePath = lpImage;
  m_projMatrixPath = selectedFolder;

  // Reload images and projection matrices
  loadImages();
  loadProjectionMatrices(selectedFolder);

  appendLog("Loaded: " + QFileInfo(selectedFolder).fileName());
}

void TrackingWidget::onPickPoints() {
  bool enabled = m_pickPointsBtn->isChecked();
  m_overlay->enablePointPicking(enabled);
  if (enabled) {
    m_statusLabel->setText("PICK POINT");
  } else {
    if (m_isTracking)
      m_statusLabel->setText("TRACKING");
    else
      m_statusLabel->setText("IDLE");
  }
}

void TrackingWidget::onCalculateAccuracy() {
  // 1. Check points selected
  if (!m_overlay->hasAPPoint() || !m_overlay->hasLateralPoint()) {
    QMessageBox::warning(
        this, "Accuracy Test",
        "Please select both AP and Lateral points (click on images).");
    return;
  }

  // 2. Check tracking active
  QString toolId = m_toolIdEdit->text();
  QString refId = m_refIdEdit->text();

  // Check marker data presence (requires tracking running)
  if (!m_tracker->hasMarkerData(toolId) || !m_tracker->hasMarkerData(refId)) {
    QMessageBox::warning(this, "Accuracy Test",
                         "Tracker not tracking tool/reference markers. Ensure "
                         "tracking is active and markers are visible.");
    return;
  }

  // 3. Generate JSON
  QJsonObject json = m_tracker->generateAccuracyJSON(refId, toolId);
  if (json.isEmpty()) {
    QMessageBox::warning(this, "Accuracy Test",
                         "Failed to generate tracker data JSON.");
    return;
  }

  // 4. Save to temp file
  QTemporaryFile tempFile;
  // Set auto remove to false during debugging if needed, but true is better
  tempFile.setAutoRemove(false);
  if (!tempFile.open()) {
    QMessageBox::warning(this, "Error", "Cannot create temporary file.");
    return;
  }
  QJsonDocument doc(json);
  tempFile.write(doc.toJson());
  tempFile.close();

  QString jsonPath = tempFile.fileName();

  // 5. Get Points (Image Coordinates)
  QPointF apPt = m_overlay->getImagePoint(true);
  QPointF lpPt = m_overlay->getImagePoint(false);

  cv::Point2d cvApPt(apPt.x(), apPt.y());
  cv::Point2d cvLpPt(lpPt.x(), lpPt.y());

  // 6. Convert Matrices
  auto toCvMat = [](const QMatrix4x4 &m) -> cv::Mat {
    cv::Mat mat(3, 4, CV_64F);
    for (int r = 0; r < 3; r++) {
      for (int c = 0; c < 4; c++) {
        mat.at<double>(r, c) = m(r, c);
      }
    }
    return mat;
  };

  cv::Mat matAP = toCvMat(m_currentP_AP);
  cv::Mat matLP = toCvMat(m_currentP_LP);

  // 7. Calculate
  AccuracyCalculator::AccuracyResult result =
      AccuracyCalculator::calculateAccuracyEx(jsonPath, cvApPt, cvLpPt, matAP,
                                              matLP);

  // 8. Handle Result
  if (result.success) {
    QString msg = QString("Accuracy Calculation Successful!\n\n"
                          "3D Error: %1 mm\n"
                          "Reprojection Error: %2 px\n"
                          "Angle: %3 degrees (%4)")
                      .arg(result.error3D, 0, 'f', 2)
                      .arg(result.reprojectionError, 0, 'f', 2)
                      .arg(result.angle, 0, 'f', 1)
                      .arg(result.angleCategory);
    QMessageBox::information(this, "Accuracy Result", msg);
    emit accuracyResultAvailable(result);

    // Save result JSON for user reference if desired? No, signal is enough for
    // now.
  } else {
    QMessageBox::critical(this, "Calculation Failed",
                          "Error: " + result.errorMessage);
  }
}

void TrackingWidget::onTrackerDataReceived() {
  // First successful data received - connection verified!
  if (!m_connectionVerified) {
    m_connectionVerified = true;
    m_statusLabel->setText("TRACKING");
    m_statusLabel->setStyleSheet(
        QString("color: %1; font-size: 13px; font-weight: bold; padding: 4px "
                "12px; "
                "background-color: #0a2a25; border-radius: 4px;")
            .arg(MedicalStyle::TEAL));
    appendLog("Camera connected - Tracking active");
    emit trackingStarted();
  }

  // Get tool pose
  AtracsysTracker::ToolPose pose =
      m_tracker->getToolPose(m_toolIdEdit->text(), m_refIdEdit->text());

  double angle = 0.0;
  QString toolId = m_toolIdEdit->text();
  if (m_tracker->hasMarkerData(toolId)) {
    AtracsysTracker::MarkerData m = m_tracker->getMarkerData(toolId);
    angle = m.angle;
  }

  // Update overlay
  m_overlay->updateToolPose(pose, angle);

  // Update FPS
  m_frameCount++;
  qint64 elapsed = m_fpsTimer.elapsed();
  if (elapsed > 1000) {
    double fps = (m_frameCount * 1000.0) / elapsed;
    m_fpsLabel->setText(QString("FPS: %1").arg(fps, 0, 'f', 1));
    m_frameCount = 0;
    m_fpsTimer.restart();
  }
}

void TrackingWidget::onMarkersDetected(QStringList markerNames) {
  // Update the compact markers label (always)
  if (markerNames.isEmpty()) {
    m_markersLabel->setText("Markers: none");
  } else {
    m_markersLabel->setText("Markers: " + markerNames.join(", "));
  }

  // Throttled log: show visible marker IDs in the status bar ~every 2 seconds
  qint64 now = QDateTime::currentMSecsSinceEpoch();
  if (now - m_lastMarkerLogMs >= 2000) {
    m_lastMarkerLogMs = now;
    if (markerNames.isEmpty()) {
      appendLog("Visible markers: [none]");
    } else {
      appendLog("Visible markers: " + markerNames.join("  |  "));
    }
  }
}

void TrackingWidget::onConnectionError(QString error) {
  // Guard against being called multiple times (multiple network requests
  // failing)
  static bool handlingError = false;
  if (handlingError) {
    return; // Already handling an error, ignore subsequent ones
  }
  handlingError = true;

  // Stop tracking first to prevent more errors
  if (m_tracker->isTracking()) {
    m_tracker->stopTracking();
  }

  m_startBtn->setEnabled(true);
  m_stopBtn->setEnabled(false);
  m_isTracking = false;
  m_connectionVerified = false;

  m_statusLabel->setText("CONNECTION ERROR");
  m_statusLabel->setStyleSheet(
      "color: #ef5350; font-size: 13px; font-weight: bold; padding: 4px "
      "12px; "
      "background-color: #2a1515; border-radius: 4px;");

  appendLog("ERROR: " + error);
  QMessageBox::warning(this, "Camera Connection Error",
                       "Could not connect to camera tracker:\n\n" + error +
                           "\n\nPlease check:\n"
                           "• The tracker URL is correct\n"
                           "• The Atracsys tracker is running\n"
                           "• Network connectivity to the tracker");

  handlingError = false; // Reset flag after handling complete
}

void TrackingWidget::appendLog(const QString &message) {
  // Show messages in status label since log area removed
  if (m_statusLabel) {
    m_statusLabel->setText(message);

    // Color based on message content - larger font and bright colors
    if (message.contains("ERROR", Qt::CaseInsensitive) ||
        message.contains("failed", Qt::CaseInsensitive)) {
      m_statusLabel->setStyleSheet(
          "color: #FF3333; font-size: 14px; font-weight: bold;");
    } else if (message.contains("started", Qt::CaseInsensitive) ||
               message.contains("displayed", Qt::CaseInsensitive) ||
               message.contains("loaded", Qt::CaseInsensitive)) {
      m_statusLabel->setStyleSheet(
          "color: #00FF88; font-size: 14px; font-weight: bold;");
    } else {
      m_statusLabel->setStyleSheet("color: #FFFFFF; font-size: 13px;");
    }
  }

  // Also log to debug output
  qDebug() << "[TrackingWidget]" << message;
}
