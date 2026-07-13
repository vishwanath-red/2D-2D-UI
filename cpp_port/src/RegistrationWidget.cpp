#include "RegistrationWidget.h"
#include "DicomLoader.h"
#include "MedicalStyle.h"
#include "NativeUtils.h"
#include "WorkflowManager.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDateTime>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QMouseEvent>
#include <QProcess>
#include <QResizeEvent>
#include <QScreen>
#include <QTimer>
#include <QVBoxLayout>

// DCMTK for DICOM support
#include <dcmtk/dcmdata/dctk.h>
#include <dcmtk/dcmimgle/dcmimage.h>

// OpenCV for image processing
#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

RegistrationWidget::RegistrationWidget(WorkflowManager *workflow,
                                       QWidget *parent)
    : QWidget(parent), m_workflow(workflow), m_registrationDone(false) {
  setupUI();
  connect(m_workflow, &WorkflowManager::workflowDataChanged, this,
          &RegistrationWidget::onWorkflowDataChanged);

  // Install event filter for double-click zoom on previews
  m_inputApLabel->installEventFilter(this);
  m_inputLpLabel->installEventFilter(this);
  m_outputApLabel->installEventFilter(this);
  m_outputLpLabel->installEventFilter(this);
}

void RegistrationWidget::setupUI() {
  QVBoxLayout *mainLayout = new QVBoxLayout(this);
  mainLayout->setSpacing(15);
  mainLayout->setContentsMargins(15, 15, 15, 15);

  // Header
  QWidget *header = new QWidget(this);
  header->setStyleSheet(MedicalStyle::getHeaderStyleSheet());
  QHBoxLayout *headerLayout = new QHBoxLayout(header);

  QLabel *titleLabel = new QLabel("2D-2D REGISTRATION", this);
  titleLabel->setStyleSheet(MedicalStyle::getTitleStyleSheet());
  headerLayout->addWidget(titleLabel);

  headerLayout->addStretch();

  m_statusLabel = new QLabel("Ready", this);
  m_statusLabel->setStyleSheet(MedicalStyle::getStatusTextStyleSheet());
  headerLayout->addWidget(m_statusLabel);

  mainLayout->addWidget(header);

  // Input/Output Grid
  QHBoxLayout *imageLayout = new QHBoxLayout();
  imageLayout->setSpacing(15);

  // Input Panel
  QWidget *inputPanel = new QWidget(this);
  inputPanel->setStyleSheet(MedicalStyle::getPanelStyleSheet());
  QVBoxLayout *inputVLayout = new QVBoxLayout(inputPanel);
  inputVLayout->setSpacing(10);
  inputVLayout->setContentsMargins(15, 15, 15, 15);

  QLabel *inputTitle = new QLabel("INPUT IMAGES", this);
  inputTitle->setStyleSheet(MedicalStyle::getSectionTitleStyleSheet());
  inputVLayout->addWidget(inputTitle);

  QHBoxLayout *inputImgLayout = new QHBoxLayout();
  inputImgLayout->setSpacing(15);

  m_inputApLabel = new QLabel("NO AP\nIMAGE", this);
  m_inputApLabel->setMinimumSize(150, 120);
  m_inputApLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  m_inputApLabel->setAlignment(Qt::AlignCenter);
  m_inputApLabel->setStyleSheet(
      MedicalStyle::getPreviewPlaceholderStyleSheet());
  inputImgLayout->addWidget(m_inputApLabel, 1);

  m_inputLpLabel = new QLabel("NO LP\nIMAGE", this);
  m_inputLpLabel->setMinimumSize(150, 120);
  m_inputLpLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  m_inputLpLabel->setAlignment(Qt::AlignCenter);
  m_inputLpLabel->setStyleSheet(
      MedicalStyle::getPreviewPlaceholderStyleSheet());
  inputImgLayout->addWidget(m_inputLpLabel, 1);

  inputVLayout->addLayout(inputImgLayout, 1);
  imageLayout->addWidget(inputPanel, 1);

  // Output Panel
  QWidget *outputPanel = new QWidget(this);
  outputPanel->setStyleSheet(MedicalStyle::getPanelStyleSheet());
  QVBoxLayout *outputVLayout = new QVBoxLayout(outputPanel);
  outputVLayout->setSpacing(10);
  outputVLayout->setContentsMargins(15, 15, 15, 15);

  QLabel *outputTitle = new QLabel("REGISTERED OUTPUT", this);
  outputTitle->setStyleSheet(MedicalStyle::getSectionTitleStyleSheet());
  outputVLayout->addWidget(outputTitle);

  QHBoxLayout *outputImgLayout = new QHBoxLayout();
  outputImgLayout->setSpacing(15);

  m_outputApLabel = new QLabel("PENDING", this);
  m_outputApLabel->setMinimumSize(150, 120);
  m_outputApLabel->setSizePolicy(QSizePolicy::Expanding,
                                 QSizePolicy::Expanding);
  m_outputApLabel->setAlignment(Qt::AlignCenter);
  m_outputApLabel->setStyleSheet(
      "QLabel { background-color: #080808; border: 2px dashed #404040; "
      "border-radius: 8px; color: #555555; font-size: 13px; letter-spacing: "
      "1px; }");
  outputImgLayout->addWidget(m_outputApLabel, 1);

  m_outputLpLabel = new QLabel("PENDING", this);
  m_outputLpLabel->setMinimumSize(150, 120);
  m_outputLpLabel->setSizePolicy(QSizePolicy::Expanding,
                                 QSizePolicy::Expanding);
  m_outputLpLabel->setAlignment(Qt::AlignCenter);
  m_outputLpLabel->setStyleSheet(
      "QLabel { background-color: #080808; border: 2px dashed #404040; "
      "border-radius: 8px; color: #555555; font-size: 13px; letter-spacing: "
      "1px; }");
  outputImgLayout->addWidget(m_outputLpLabel, 1);

  outputVLayout->addLayout(outputImgLayout, 1);
  imageLayout->addWidget(outputPanel, 1);

  mainLayout->addLayout(imageLayout, 3);

  // Control Bar
  QWidget *controlBar = new QWidget(this);
  controlBar->setStyleSheet(MedicalStyle::getHeaderStyleSheet());
  QHBoxLayout *controlLayout = new QHBoxLayout(controlBar);
  controlLayout->setContentsMargins(20, 15, 20, 15);
  controlLayout->setSpacing(15);

  m_selectFolderBtn = new QPushButton("SELECT FOLDER", this);
  m_selectFolderBtn->setMinimumSize(150, 42);
  m_selectFolderBtn->setCursor(Qt::PointingHandCursor);
  m_selectFolderBtn->setStyleSheet(
      MedicalStyle::getSecondaryButtonStyleSheet());
  connect(m_selectFolderBtn, &QPushButton::clicked, this,
          &RegistrationWidget::onSelectFolder);
  controlLayout->addWidget(m_selectFolderBtn);

  m_runRegistrationBtn = new QPushButton("RUN REGISTRATION", this);
  m_runRegistrationBtn->setMinimumSize(180, 42);
  m_runRegistrationBtn->setCursor(Qt::PointingHandCursor);
  m_runRegistrationBtn->setStyleSheet(
      MedicalStyle::getPrimaryButtonStyleSheet());
  connect(m_runRegistrationBtn, &QPushButton::clicked, this,
          &RegistrationWidget::onRunRegistration);
  controlLayout->addWidget(m_runRegistrationBtn);

  m_progressBar = new QProgressBar(this);
  m_progressBar->setMinimum(0);
  m_progressBar->setMaximum(0);
  m_progressBar->setMinimumWidth(150);
  m_progressBar->setVisible(false);
  m_progressBar->setStyleSheet(
      QString(
          "QProgressBar { background-color: #1a1a1a; border: none; "
          "border-radius: "
          "3px; height: 6px; }"
          "QProgressBar::chunk { background-color: %1; border-radius: 3px; }")
          .arg(MedicalStyle::TEAL));
  controlLayout->addWidget(m_progressBar);

  controlLayout->addStretch();
  mainLayout->addWidget(controlBar);

  // Log Panel REMOVED per user request

  // Log removed
}

void RegistrationWidget::onWorkflowDataChanged() { updateInputPreviews(); }

void RegistrationWidget::onRegistrationOutput(const QString &captureType,
                                              const QString &outputPath) {
  // Called when CaptureWidget completes registration for AP or LP
  if (captureType == "AP" && QFileInfo::exists(outputPath)) {
    m_outputApImagePath = outputPath;
    loadScaledPreview(m_outputApLabel, outputPath);
    appendLog(
        QString("AP registered: %1").arg(QFileInfo(outputPath).fileName()));
  } else if (captureType == "LP" && QFileInfo::exists(outputPath)) {
    m_outputLpImagePath = outputPath;
    loadScaledPreview(m_outputLpLabel, outputPath);
    appendLog(
        QString("LP registered: %1").arg(QFileInfo(outputPath).fileName()));
  }

  // Jump to tracking as soon as ANY single registration succeeds
  bool anyDone = !m_outputApImagePath.isEmpty() || !m_outputLpImagePath.isEmpty();
  if (anyDone) {
    bool bothDone = !m_outputApImagePath.isEmpty() && !m_outputLpImagePath.isEmpty();
    QString statusMsg = bothDone
        ? QString::fromUtf8("✓ AP + LP Registration complete")
        : (captureType == "AP"
               ? QString::fromUtf8("✓ AP Registration complete - Jump to Tracking")
               : QString::fromUtf8("✓ LP Registration complete - Jump to Tracking"));
    m_statusLabel->setText(statusMsg);
    m_statusLabel->setStyleSheet(
        QString("color: %1;").arg(MedicalStyle::TEAL));
    m_registrationDone = true;
    m_workflow->setStepComplete(WorkflowManager::Registration, true);
    emit registrationComplete(true);
  }
}

void RegistrationWidget::updateInputPreviews() {
  QString apJsonPath = m_workflow->apJsonPath();
  QString lpJsonPath = m_workflow->lpJsonPath();

  // Load AP image from JSON
  if (!apJsonPath.isEmpty() && QFileInfo::exists(apJsonPath)) {
    QFile apFile(apJsonPath);
    if (apFile.open(QIODevice::ReadOnly)) {
      QJsonDocument doc = QJsonDocument::fromJson(apFile.readAll());
      apFile.close();
      QString imagePath = doc.object()["Image"].toString();

      if (!imagePath.isEmpty() && QFileInfo::exists(imagePath)) {
        m_inputApImagePath = imagePath; // Store path for auto-scaling
        loadScaledPreview(m_inputApLabel, imagePath);
      } else {
        m_inputApLabel->setText(QString("AP: %1\n(Image not found)")
                                    .arg(QFileInfo(apJsonPath).fileName()));
      }
    }
  }

  // Load LP image from JSON
  if (!lpJsonPath.isEmpty() && QFileInfo::exists(lpJsonPath)) {
    QFile lpFile(lpJsonPath);
    if (lpFile.open(QIODevice::ReadOnly)) {
      QJsonDocument doc = QJsonDocument::fromJson(lpFile.readAll());
      lpFile.close();
      QString imagePath = doc.object()["Image"].toString();

      if (!imagePath.isEmpty() && QFileInfo::exists(imagePath)) {
        m_inputLpImagePath = imagePath; // Store path for auto-scaling
        loadScaledPreview(m_inputLpLabel, imagePath);
      } else {
        m_inputLpLabel->setText(QString("LP: %1\n(Image not found)")
                                    .arg(QFileInfo(lpJsonPath).fileName()));
      }
    }
  }
}

void RegistrationWidget::onRunRegistration() {
  QString apJson = m_workflow->apJsonPath();
  QString lpJson = m_workflow->lpJsonPath();

  // Allow single-view registration: at least one JSON must be present
  bool hasAP = !apJson.isEmpty() && QFileInfo::exists(apJson);
  bool hasLP = !lpJson.isEmpty() && QFileInfo::exists(lpJson);

  if (!hasAP && !hasLP) {
    QMessageBox::warning(this, "Missing Input",
                         "No AP or LP input files found.\nComplete "
                         "the Capture step first.");
    return;
  }

  // Get study folder from workflow, or derive from JSON paths
  QString studyFolder = m_workflow->studyFolder();
  if (studyFolder.isEmpty()) {
    // Derive study folder from whichever JSON is available
    QString refJson = hasAP ? apJson : lpJson;
    studyFolder = QFileInfo(refJson).absolutePath();
    m_workflow->setStudyFolder(studyFolder); // Update workflow
  }

  // Find registration executable
  QString appDir = QCoreApplication::applicationDirPath();
  QString exePath = appDir + "/2d_2d-2.0.0-win64/2d_2d.exe";

  if (!QFileInfo::exists(exePath)) {
    QMessageBox::critical(
        this, "Executable Not Found",
        QString("Registration executable not found:\n%1").arg(exePath));
    return;
  }

  m_runRegistrationBtn->setEnabled(false);
  m_progressBar->setVisible(true);
  m_statusLabel->setText("Running registration...");
  appendLog("Starting 2D-2D registration...");

  QString outputDir = studyFolder + "/Output";
  bool apDone = false;
  bool lpDone = false;

  // Run AP registration (if available)
  if (hasAP) {
    appendLog("Processing AP...");
    QProcess apProcess;
    apProcess.setWorkingDirectory(studyFolder);
    apProcess.start(exePath, QStringList() << apJson);
    apProcess.waitForFinished(300000); // 5 min timeout

    if (apProcess.exitCode() != 0) {
      appendLog(
          QString("AP registration failed: %1")
              .arg(QString::fromLocal8Bit(apProcess.readAllStandardError())));
    } else {
      appendLog("AP registration completed");
      apDone = true;
      m_workflow->setRegisteredApPath(outputDir + "/AP/IP/APIP.dcm");
    }
  }

  // Run LP registration (if available)
  if (hasLP) {
    appendLog("Processing LP...");
    QProcess lpProcess;
    lpProcess.setWorkingDirectory(studyFolder);
    lpProcess.start(exePath, QStringList() << lpJson);
    lpProcess.waitForFinished(300000);

    if (lpProcess.exitCode() != 0) {
      appendLog(
          QString("LP registration failed: %1")
              .arg(QString::fromLocal8Bit(lpProcess.readAllStandardError())));
    } else {
      appendLog("LP registration completed");
      lpDone = true;
      m_workflow->setRegisteredLpPath(outputDir + "/LP/IP/LPIP.dcm");
    }
  }

  // Fail only if nothing succeeded at all
  if (!apDone && !lpDone) {
    m_runRegistrationBtn->setEnabled(true);
    m_progressBar->setVisible(false);
    m_statusLabel->setText("Registration failed");
    return;
  }

  // Set projection matrix path and workflow state
  m_workflow->setProjectionMatrixPath(outputDir);
  m_workflow->setStepComplete(WorkflowManager::Registration, true);

  m_registrationDone = true;
  displayOutputImages();

  m_runRegistrationBtn->setEnabled(true);
  m_progressBar->setVisible(false);

  QString completionMsg;
  if (apDone && lpDone)
    completionMsg = QString::fromUtf8("✓ AP + LP Registration complete");
  else if (apDone)
    completionMsg = QString::fromUtf8("✓ AP Registration complete - Jumping to Tracking");
  else
    completionMsg = QString::fromUtf8("✓ LP Registration complete - Jumping to Tracking");

  m_statusLabel->setText(completionMsg);
  m_statusLabel->setStyleSheet(
      QString("color: %1;").arg(MedicalStyle::TEAL));

  appendLog(completionMsg);
  emit registrationComplete(true);
}

void RegistrationWidget::displayOutputImages() {
  QString apPath = m_workflow->registeredApPath();
  QString lpPath = m_workflow->registeredLpPath();

  if (QFileInfo::exists(apPath)) {
    m_outputApImagePath = apPath; // Store path for auto-scaling
    loadScaledPreview(m_outputApLabel, apPath);
    appendLog(QString("Output: %1").arg(QFileInfo(apPath).fileName()));
  }

  if (QFileInfo::exists(lpPath)) {
    m_outputLpImagePath = lpPath; // Store path for auto-scaling
    loadScaledPreview(m_outputLpLabel, lpPath);
    appendLog(QString("Output: %1").arg(QFileInfo(lpPath).fileName()));
  }
}

void RegistrationWidget::loadScaledPreview(QLabel *label,
                                           const QString &imagePath) {
  QImage image;

  // Try DCMTK first for DICOM files
  DicomImage *dicomImg = new DicomImage(imagePath.toStdString().c_str());
  if (dicomImg && dicomImg->getStatus() == EIS_Normal) {
    int width = dicomImg->getWidth();
    int height = dicomImg->getHeight();

    // Get 8-bit pixel data
    dicomImg->setMinMaxWindow();
    Uint8 *pixelData = (Uint8 *)dicomImg->getOutputData(8);

    if (pixelData) {
      cv::Mat grayscale(height, width, CV_8UC1, pixelData);
      cv::Mat color;
      cv::cvtColor(grayscale, color, cv::COLOR_GRAY2BGR);
      image = QImage(color.data, color.cols, color.rows,
                     static_cast<int>(color.step), QImage::Format_BGR888)
                  .copy();
    }
  }
  delete dicomImg;

  // Fallback to OpenCV for regular images
  if (image.isNull()) {
    cv::Mat mat = cv::imread(imagePath.toStdString(), cv::IMREAD_GRAYSCALE);
    if (!mat.empty()) {
      cv::Mat color;
      cv::cvtColor(mat, color, cv::COLOR_GRAY2BGR);
      image = QImage(color.data, color.cols, color.rows,
                     static_cast<int>(color.step), QImage::Format_BGR888)
                  .copy();
    }
  }

  if (!image.isNull()) {
    // Scale to fit label while maintaining aspect ratio
    QSize labelSize = label->size();
    if (labelSize.width() < 100 || labelSize.height() < 100) {
      labelSize = QSize(350, 280); // Default size if label not sized yet
    }

    QPixmap pixmap = QPixmap::fromImage(image);
    QPixmap scaled =
        pixmap.scaled(labelSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    label->setPixmap(scaled);
    label->setStyleSheet(
        QString("QLabel { background-color: %1; border: 2px solid %2; }")
            .arg(MedicalStyle::SURFACE, MedicalStyle::TEAL));
  } else {
    label->setText(
        QString("Cannot load:\n%1").arg(QFileInfo(imagePath).fileName()));
    label->setStyleSheet(
        QString(
            "QLabel { background-color: %1; border: 2px solid %2; color: %3; }")
            .arg(MedicalStyle::SURFACE, MedicalStyle::ERROR,
                 MedicalStyle::TEXT_PRIMARY));
  }
}

void RegistrationWidget::onRegistrationFinished(int exitCode) {
  // Async version - not currently used
}

void RegistrationWidget::appendLog(const QString &message) {
  // Show messages in status label since log area removed
  if (m_statusLabel) {
    m_statusLabel->setText(message);

    // Color based on message content - larger font and bright colors
    if (message.contains("Error", Qt::CaseInsensitive) ||
        message.contains("Warning", Qt::CaseInsensitive) ||
        message.contains("not found", Qt::CaseInsensitive) ||
        message.contains("failed", Qt::CaseInsensitive)) {
      m_statusLabel->setStyleSheet(
          "color: #FF3333; font-size: 14px; font-weight: bold;");
    } else if (message.contains("completed", Qt::CaseInsensitive) ||
               message.contains("success", Qt::CaseInsensitive)) {
      m_statusLabel->setStyleSheet(
          "color: #2D9CDB; font-size: 14px; font-weight: bold;");
    } else {
      m_statusLabel->setStyleSheet("color: #FFFFFF; font-size: 13px;");
    }
  }

  // Log to debug output
  qDebug() << "[Registration]" << message;
}

void RegistrationWidget::onSelectFolder() {
  std::wstring selectedPath = NativeUtils::selectFolder(
      L"Select Folder with AP and LP Data", std::wstring(),
      reinterpret_cast<void *>(winId()));

  if (selectedPath.empty()) {
    appendLog("Folder selection cancelled");
    return;
  }

  QString folderPath = QString::fromStdWString(selectedPath);
  m_selectedFolder = folderPath;
  appendLog(QString("Selected folder: %1").arg(folderPath));

  if (loadJsonsFromFolder(folderPath)) {
    appendLog("AP and LP JSONs loaded successfully");
    m_workflow->setStudyFolder(folderPath);
    m_workflow->setStepComplete(WorkflowManager::Capture, true);
  } else {
    QMessageBox::warning(this, "Missing Files",
                         "Could not find input_AP.json and/or input_LP.json in "
                         "the selected folder.");
  }
}

bool RegistrationWidget::loadJsonsFromFolder(const QString &folderPath) {
  QDir dir(folderPath);

  // Look for input_AP.json and input_LP.json
  QString apJsonPath = dir.filePath("input_AP.json");
  QString lpJsonPath = dir.filePath("input_LP.json");

  if (!QFile::exists(apJsonPath) || !QFile::exists(lpJsonPath)) {
    appendLog("Warning: input_AP.json or input_LP.json not found");
    return false;
  }

  // Update workflow paths
  m_workflow->setApJsonPath(apJsonPath);
  m_workflow->setLpJsonPath(lpJsonPath);

  appendLog(QString("Found: %1").arg(QFileInfo(apJsonPath).fileName()));
  appendLog(QString("Found: %1").arg(QFileInfo(lpJsonPath).fileName()));

  // Load DICOM previews from JSON image paths
  loadDicomPreview(m_inputApLabel, apJsonPath);
  loadDicomPreview(m_inputLpLabel, lpJsonPath);

  return true;
}

void RegistrationWidget::loadDicomPreview(QLabel *label,
                                          const QString &jsonPath) {
  QFile file(jsonPath);
  if (!file.open(QIODevice::ReadOnly)) {
    return;
  }

  QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
  QJsonObject obj = doc.object();
  file.close();

  QString imagePath = obj["Image"].toString();
  if (imagePath.isEmpty()) {
    label->setText(
        QString("%1\n(No image path)").arg(QFileInfo(jsonPath).fileName()));
    label->setStyleSheet(
        QString(
            "QLabel { background-color: %1; border: 2px solid %2; color: %3; }")
            .arg(MedicalStyle::SURFACE, MedicalStyle::TEAL,
                 MedicalStyle::TEXT_PRIMARY));
    return;
  }

  // Try to load DICOM preview
  QImage preview = DicomLoader::loadDicomPreview(imagePath, 260, 200);
  if (!preview.isNull()) {
    label->setPixmap(QPixmap::fromImage(preview));
    label->setStyleSheet(
        QString("QLabel { background-color: %1; border: 2px solid %2; }")
            .arg(MedicalStyle::SURFACE, MedicalStyle::TEAL));
  } else {
    // Fallback to showing filename
    label->setText(QString("%1\n%2").arg(QFileInfo(jsonPath).baseName(),
                                         QFileInfo(imagePath).fileName()));
    label->setStyleSheet(
        QString(
            "QLabel { background-color: %1; border: 2px solid %2; color: %3; }")
            .arg(MedicalStyle::SURFACE, MedicalStyle::TEAL,
                 MedicalStyle::TEXT_PRIMARY));
  }

  appendLog(
      QString("Loaded preview for %1").arg(QFileInfo(jsonPath).baseName()));
}

void RegistrationWidget::resizeEvent(QResizeEvent *event) {
  QWidget::resizeEvent(event);

  // Use a single-shot timer to rescale previews after layout is complete
  // This avoids issues with labels not being sized yet during the resize
  QTimer::singleShot(50, this, &RegistrationWidget::rescaleAllPreviews);
}

void RegistrationWidget::rescaleAllPreviews() {
  // Rescale all previews that have stored image paths
  if (!m_inputApImagePath.isEmpty()) {
    loadScaledPreview(m_inputApLabel, m_inputApImagePath);
  }
  if (!m_inputLpImagePath.isEmpty()) {
    loadScaledPreview(m_inputLpLabel, m_inputLpImagePath);
  }
  if (!m_outputApImagePath.isEmpty()) {
    loadScaledPreview(m_outputApLabel, m_outputApImagePath);
  }
  if (!m_outputLpImagePath.isEmpty()) {
    loadScaledPreview(m_outputLpLabel, m_outputLpImagePath);
  }
}

void RegistrationWidget::runRegistrationAuto() {
  // Called automatically after import - update previews first
  updateInputPreviews();

  // Auto-run registration after a short delay
  QTimer::singleShot(500, this, &RegistrationWidget::onRunRegistration);
}

bool RegistrationWidget::eventFilter(QObject *watched, QEvent *event) {
  if (event->type() == QEvent::MouseButtonDblClick) {
    if (watched == m_inputApLabel && !m_inputApImagePath.isEmpty()) {
      showFullscreenImage(m_inputApImagePath);
      return true;
    } else if (watched == m_inputLpLabel && !m_inputLpImagePath.isEmpty()) {
      showFullscreenImage(m_inputLpImagePath);
      return true;
    } else if (watched == m_outputApLabel && !m_outputApImagePath.isEmpty()) {
      showFullscreenImage(m_outputApImagePath);
      return true;
    } else if (watched == m_outputLpLabel && !m_outputLpImagePath.isEmpty()) {
      showFullscreenImage(m_outputLpImagePath);
      return true;
    }
  }
  return QWidget::eventFilter(watched, event);
}

void RegistrationWidget::showFullscreenImage(const QString &imagePath) {
  QImage image;

  // Try DCMTK first for DICOM files
  DicomImage *dicomImg = new DicomImage(imagePath.toStdString().c_str());
  if (dicomImg && dicomImg->getStatus() == EIS_Normal) {
    int width = dicomImg->getWidth();
    int height = dicomImg->getHeight();
    dicomImg->setMinMaxWindow();
    Uint8 *pixelData = (Uint8 *)dicomImg->getOutputData(8);
    if (pixelData) {
      cv::Mat grayscale(height, width, CV_8UC1, pixelData);
      cv::Mat color;
      cv::cvtColor(grayscale, color, cv::COLOR_GRAY2BGR);
      image = QImage(color.data, color.cols, color.rows,
                     static_cast<int>(color.step), QImage::Format_BGR888)
                  .copy();
    }
  }
  delete dicomImg;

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
