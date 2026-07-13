#include "XRayGUI.h"
#include "AccuracyTestWidget.h"
#include "CaptureWidget.h"
#include "MedicalStyle.h"
#include "NativeUtils.h"
#include "PatientDataWidget.h"
#include "RegistrationWidget.h"
#include "TrackingWidget.h"
#include <QMessageBox>

#include <QApplication>
#include <QDialog>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QHeaderView>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QProcess>
#include <QRegularExpression>
#include <QScreen>
#include <QScrollArea>
#include <QTextStream>
#include <QThread>
#include <QTimer>

XRayGUI::XRayGUI(XRayCaptureInterface *interface, QWidget *parent)
    : QMainWindow(parent), m_interface(interface), m_matlabWorker(nullptr),
      m_onlineMode(false) {
  setWindowTitle(
      QString::fromUtf8("SpineSurgery Pro - Optical Tracking System"));
  setMinimumSize(1400, 900);
  showMaximized();

  applyDarkTheme();
  // createMenuBar(); // Menu bar removed

  // Initialize workflow manager
  m_workflowManager = new WorkflowManager(this);
  connect(m_workflowManager, &WorkflowManager::stepChanged, this,
          &XRayGUI::onStepChanged);
  connect(m_workflowManager, &WorkflowManager::stepCompletionChanged, this,
          &XRayGUI::onStepCompletionChanged);

  // Create central widget and main layout
  QWidget *centralWidget = new QWidget(this);
  setCentralWidget(centralWidget);
  QVBoxLayout *mainLayout = new QVBoxLayout(centralWidget);
  mainLayout->setSpacing(10);
  mainLayout->setContentsMargins(10, 10, 10, 10);

  // Create step navigation bar at top
  createStepNavigationBar(mainLayout);

  // Create step content area (QStackedWidget)
  createStepContentArea(mainLayout);

  // Create navigation buttons at bottom
  createNavigationButtons(mainLayout);

  // Update UI state
  updateStepIndicators();
  updateNavigationButtons();
}

void XRayGUI::applyDarkTheme() {
  QPalette palette;
  palette.setColor(QPalette::Window,
                   MedicalStyle::toColor(MedicalStyle::BACKGROUND));
  palette.setColor(QPalette::WindowText,
                   MedicalStyle::toColor(MedicalStyle::TEXT_PRIMARY));
  palette.setColor(QPalette::Base,
                   MedicalStyle::toColor(MedicalStyle::SURFACE));
  palette.setColor(QPalette::AlternateBase,
                   MedicalStyle::toColor(MedicalStyle::PRIMARY));
  palette.setColor(QPalette::Text,
                   MedicalStyle::toColor(MedicalStyle::TEXT_PRIMARY));
  palette.setColor(QPalette::Button,
                   MedicalStyle::toColor(MedicalStyle::PRIMARY));
  palette.setColor(QPalette::ButtonText,
                   MedicalStyle::toColor(MedicalStyle::TEXT_PRIMARY));

  setPalette(palette);
  setStyleSheet(MedicalStyle::getMainWindowStyleSheet());
}

// ============ Menu Bar ============

void XRayGUI::createMenuBar() {
  QMenuBar *menuBar = new QMenuBar(this);
  menuBar->setFixedHeight(32);
  menuBar->setStyleSheet(MedicalStyle::getMenuBarStyleSheet());

  // File Menu
  QMenu *fileMenu = menuBar->addMenu("File");

  QAction *loadDataAction =
      fileMenu->addAction(QString::fromUtf8("📁 Load Registration Data..."));
  connect(loadDataAction, &QAction::triggered, this,
          &XRayGUI::onLoadRegistrationData);

  QAction *loadStudyAction =
      fileMenu->addAction(QString::fromUtf8("📂 Load Existing Study..."));
  connect(loadStudyAction, &QAction::triggered, this, &XRayGUI::onLoadStudy);

  fileMenu->addSeparator();

  QAction *exitAction = fileMenu->addAction(QString::fromUtf8("❌ Exit"));
  connect(exitAction, &QAction::triggered, this, &QMainWindow::close);

  // Mode Menu
  QMenu *modeMenu = menuBar->addMenu("Mode");

  QAction *registrationAction =
      modeMenu->addAction(QString::fromUtf8("🔄 2D-2D Registration"));
  connect(registrationAction, &QAction::triggered, this, [this]() {
    m_workflowManager->goToStep(WorkflowManager::Registration);
  });

  QAction *stereoAction =
      modeMenu->addAction(QString::fromUtf8("⌖ Stereo Vision / Point Picking"));
  connect(stereoAction, &QAction::triggered, this,
          &XRayGUI::onLaunchStereoVision);

  QAction *trackingAction =
      modeMenu->addAction(QString::fromUtf8("🎯 Real-Time Tracking"));
  connect(trackingAction, &QAction::triggered, this,
          &XRayGUI::onLaunchTracking);

  modeMenu->addSeparator();

  QAction *accuracyAction =
      modeMenu->addAction(QString::fromUtf8("✓ Accuracy Testing"));
  connect(accuracyAction, &QAction::triggered, this, [this]() {
    m_workflowManager->goToStep(WorkflowManager::AccuracyTest);
  });

  // Tools Menu
  QMenu *toolsMenu = menuBar->addMenu("Tools");

  QAction *settingsAction =
      toolsMenu->addAction(QString::fromUtf8("⚙ Settings"));
  connect(settingsAction, &QAction::triggered, this, &XRayGUI::onShowSettings);

  // Help Menu
  QMenu *helpMenu = menuBar->addMenu("Help");

  QAction *aboutAction =
      helpMenu->addAction(QString::fromUtf8("ℹ About SpineSurgery Pro"));
  connect(aboutAction, &QAction::triggered, this, &XRayGUI::onShowAbout);

  setMenuBar(menuBar);
}

// ============ Menu Action Handlers ============

void XRayGUI::onLoadRegistrationData() {
  std::wstring selectedPath = NativeUtils::selectFolder(
      L"Select Registration Data Folder", std::wstring(),
      reinterpret_cast<void *>(winId()));

  if (selectedPath.empty()) {
    return;
  }

  QString folderPath = QString::fromStdWString(selectedPath);
  m_selectedFolder = folderPath;
  m_workflowManager->setStudyFolder(folderPath);

  // Try to auto-load JSON files
  QString apJson = folderPath + "/input_AP.json";
  QString lpJson = folderPath + "/input_LP.json";

  if (QFile::exists(apJson) && QFile::exists(lpJson)) {
    m_workflowManager->setApJsonPath(apJson);
    m_workflowManager->setLpJsonPath(lpJson);
    m_workflowManager->setStepComplete(WorkflowManager::Capture, true);
    m_workflowManager->goToStep(WorkflowManager::Registration);
    QMessageBox::information(
        this, "Data Loaded",
        QString("Loaded registration data from:\n%1").arg(folderPath));
  } else {
    QMessageBox::warning(this, "Missing Files",
                         "Could not find input_AP.json and input_LP.json in "
                         "the selected folder.");
  }
}

void XRayGUI::onLoadStudy() {
  std::wstring selectedPath =
      NativeUtils::selectFolder(L"Select Existing Study Folder", std::wstring(),
                                reinterpret_cast<void *>(winId()));

  if (selectedPath.empty()) {
    return;
  }

  QString folderPath = QString::fromStdWString(selectedPath);
  m_workflowManager->setStudyFolder(folderPath);

  // Load patient info if exists
  QString patientJson = folderPath + "/patient_info.json";
  if (QFile::exists(patientJson)) {
    m_workflowManager->setStepComplete(WorkflowManager::PatientData, true);
  }

  m_workflowManager->goToStep(WorkflowManager::PatientData);
  QMessageBox::information(this, "Study Loaded",
                           QString("Loaded study from:\n%1").arg(folderPath));
}

void XRayGUI::onLaunchStereoVision() { launchStereoVision(); }

void XRayGUI::onLaunchTracking() {
  m_workflowManager->goToStep(WorkflowManager::Tracking);
}

void XRayGUI::onShowSettings() {
  QMessageBox::information(
      this, "Settings",
      "Settings dialog coming soon.\n\nConfigurable options:\n- Camera API "
      "URL\n- CMM Data Path\n- Output Folder");
}

void XRayGUI::onShowAbout() {
  QMessageBox::about(
      this, "About SpineSurgery Pro",
      QString::fromUtf8("<h2>SpineSurgery Pro</h2>"
                        "<p>Optical Tracking System for Spine Surgery</p>"
                        "<p><b>Version:</b> 2.0.0</p>"
                        "<p><b>Features:</b></p>"
                        "<ul>"
                        "<li>2D-2D X-Ray Registration</li>"
                        "<li>Stereo Vision Point Picking</li>"
                        "<li>Real-Time Tool Tracking</li>"
                        "<li>Accuracy Validation</li>"
                        "</ul>"
                        "<p>© 2024 SpineSurgery Pro</p>"));
}

// ============ Wizard Navigation Methods ============

void XRayGUI::createStepNavigationBar(QVBoxLayout *parentLayout) {
  QWidget *navBar = new QWidget(this);
  navBar->setFixedHeight(62);
  navBar->setStyleSheet(MedicalStyle::getNavBarStyleSheet());

  QHBoxLayout *navLayout = new QHBoxLayout(navBar);
  navLayout->setSpacing(0);
  navLayout->setContentsMargins(15, 0, 15, 0);

  // Unique Logo - minimalist medical icon
  QLabel *logo = new QLabel(this);
  logo->setText(QString::fromUtf8("⬢ SPINE.PRO"));
  logo->setStyleSheet(MedicalStyle::getLogoStyleSheet());
  navLayout->addWidget(logo);

  navLayout->addSpacing(50);
  navLayout->addStretch();

  // Step names
  QStringList stepNames = {"DATABASE", "SETUP", "REGISTRATION", "TRACKING",
                           "ACCURACY"};

  for (int i = 0; i < 5; i++) {
    QPushButton *btn = createStepButton(i + 1, stepNames[i], "");
    m_stepButtons.append(btn);
    navLayout->addWidget(btn);
  }

  navLayout->addStretch();

  // Online/Offline Mode Toggle Button
  m_modeDot = new QLabel(QString::fromUtf8("◉"), this);
  m_modeDot->setStyleSheet(
      MedicalStyle::getStatusDotStyleSheet(MedicalStyle::TEXT_MUTED));
  navLayout->addWidget(m_modeDot);

  m_modeButton = new QPushButton("OFFLINE", this);
  m_modeButton->setMinimumWidth(90);
  m_modeButton->setCursor(Qt::PointingHandCursor);
  m_modeButton->setStyleSheet(MedicalStyle::getModeButtonOfflineStyleSheet());
  connect(m_modeButton, &QPushButton::clicked, this, &XRayGUI::onModeToggle);
  navLayout->addWidget(m_modeButton);

  navLayout->addSpacing(30);

  // Minimal status
  QLabel *statusDot = new QLabel(QString::fromUtf8("◉"), this);
  statusDot->setStyleSheet(MedicalStyle::getStatusDotStyleSheet());
  navLayout->addWidget(statusDot);

  QLabel *statusText = new QLabel("READY", this);
  statusText->setStyleSheet(MedicalStyle::getStatusTextStyleSheet());
  navLayout->addWidget(statusText);

  parentLayout->addWidget(navBar);
}

QPushButton *XRayGUI::createStepButton(int stepNum, const QString &name,
                                       const QString &icon) {
  Q_UNUSED(icon);
  QPushButton *btn = new QPushButton(name, this);
  btn->setMinimumSize(120, 44);
  btn->setFont(QFont("Segoe UI", 12, QFont::DemiBold));
  btn->setCursor(Qt::PointingHandCursor);
  btn->setProperty("stepIndex", stepNum - 1);

  // Unique dark minimal style
  btn->setStyleSheet(MedicalStyle::getNavButtonInactiveStyleSheet());

  connect(btn, &QPushButton::clicked, this,
          [this, stepNum]() { onStepClicked(stepNum - 1); });
  return btn;
}

void XRayGUI::createStepContentArea(QVBoxLayout *parentLayout) {
  // Create horizontal layout with navigation arrows on sides
  QHBoxLayout *contentWithArrows = new QHBoxLayout();
  contentWithArrows->setSpacing(0);
  contentWithArrows->setContentsMargins(0, 0, 0, 0);

  // Left navigation arrow (Previous)
  m_prevButton = new QPushButton(this);
  m_prevButton->setText(QString::fromUtf8("‹")); // Use thin chevron
  m_prevButton->setFixedWidth(40);
  m_prevButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
  m_prevButton->setCursor(Qt::PointingHandCursor);
  m_prevButton->setStyleSheet(MedicalStyle::getNavArrowStyleSheet());
  connect(m_prevButton, &QPushButton::clicked, this,
          &XRayGUI::onPreviousClicked);
  contentWithArrows->addWidget(m_prevButton, 0, Qt::AlignVCenter);

  // Main content stack
  m_stepStack = new QStackedWidget(this);
  m_stepStack->setStyleSheet(
      QString("QStackedWidget { background-color: %1; border: none; }")
          .arg(MedicalStyle::BACKGROUND));

  // Create step widgets
  m_patientWidget = new PatientDataWidget(m_workflowManager, this);
  m_captureWidget = new CaptureWidget(m_workflowManager, this);
  m_registrationWidget = new RegistrationWidget(m_workflowManager, this);
  m_trackingWidget = new TrackingWidget(m_workflowManager, this);
  m_accuracyWidget = new AccuracyTestWidget(m_workflowManager, this);

  // Connect tracking accuracy results to validation widget
  connect(m_trackingWidget, &TrackingWidget::accuracyResultAvailable,
          m_accuracyWidget, &AccuracyTestWidget::addAccuracyResult);

  // Connect capture completion to auto-run registration
  connect(m_captureWidget, &CaptureWidget::readyForRegistration, this,
          [this]() {
            // Navigate to Registration step
            m_workflowManager->goToStep(WorkflowManager::Registration);
            // Auto-run registration
            m_registrationWidget->runRegistrationAuto();
          });

  // Connect mode changes to CaptureWidget
  connect(this, &XRayGUI::modeChanged, m_captureWidget,
          &CaptureWidget::setOnlineMode);

  // Connect CaptureWidget registration output to RegistrationWidget
  connect(m_captureWidget, &CaptureWidget::registrationOutputReady,
          m_registrationWidget, &RegistrationWidget::onRegistrationOutput);

  // Auto-jump to Tracking after any successful registration (AP only, LP only, or both)
  connect(m_registrationWidget, &RegistrationWidget::registrationComplete,
          this, [this](bool success) {
            if (success) {
              QTimer::singleShot(400, this, [this]() {
                m_workflowManager->goToStep(WorkflowManager::Tracking);
              });
            }
          });

  m_stepStack->addWidget(m_patientWidget);
  m_stepStack->addWidget(m_captureWidget);
  m_stepStack->addWidget(m_registrationWidget);
  m_stepStack->addWidget(m_trackingWidget);
  m_stepStack->addWidget(m_accuracyWidget);

  contentWithArrows->addWidget(m_stepStack, 1); // Stretch factor 1

  // Right navigation arrow (Next)
  m_nextButton = new QPushButton(this);
  m_nextButton->setText(QString::fromUtf8("›")); // Use thin chevron
  m_nextButton->setFixedWidth(40);
  m_nextButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
  m_nextButton->setCursor(Qt::PointingHandCursor);
  m_nextButton->setStyleSheet(MedicalStyle::getNavArrowStyleSheet());
  connect(m_nextButton, &QPushButton::clicked, this, &XRayGUI::onNextClicked);
  contentWithArrows->addWidget(m_nextButton, 0, Qt::AlignVCenter);

  parentLayout->addLayout(contentWithArrows, 1); // Stretch factor 1
}

void XRayGUI::createNavigationButtons(QVBoxLayout *parentLayout) {
  // Navigation arrows are now in createStepContentArea
  // This function only sets up the status label if needed
  Q_UNUSED(parentLayout);
  m_stepStatusLabel = nullptr;
}

void XRayGUI::onStepClicked(int step) {
  m_workflowManager->goToStep(static_cast<WorkflowManager::Step>(step));
}

void XRayGUI::onNextClicked() {
  // Just go to next step directly - no validation popup
  int current = static_cast<int>(m_workflowManager->currentStep());
  if (current < static_cast<int>(WorkflowManager::AccuracyTest)) {
    m_workflowManager->goToStep(
        static_cast<WorkflowManager::Step>(current + 1));
  }
}

void XRayGUI::onPreviousClicked() { m_workflowManager->goPrevious(); }

void XRayGUI::onModeToggle() {
  m_onlineMode = !m_onlineMode;

  if (m_onlineMode) {
    m_modeButton->setText("ONLINE");
    m_modeButton->setStyleSheet(MedicalStyle::getModeButtonOnlineStyleSheet());
    m_modeDot->setStyleSheet(
        MedicalStyle::getStatusDotStyleSheet(MedicalStyle::TEAL));
  } else {
    m_modeButton->setText("OFFLINE");
    m_modeButton->setStyleSheet(MedicalStyle::getModeButtonOfflineStyleSheet());
    m_modeDot->setStyleSheet(
        MedicalStyle::getStatusDotStyleSheet(MedicalStyle::TEXT_MUTED));
  }

  emit modeChanged(m_onlineMode);
}

void XRayGUI::onStepChanged(WorkflowManager::Step newStep,
                            WorkflowManager::Step /*oldStep*/) {
  m_stepStack->setCurrentIndex(static_cast<int>(newStep));
  updateStepIndicators();
  updateNavigationButtons();
}

void XRayGUI::onStepCompletionChanged(WorkflowManager::Step step,
                                      bool complete) {
  updateStepIndicators();
  updateNavigationButtons();

  // Auto-navigate to next step when current step is completed
  // Auto-navigation disabled as per user request ("DONT JUMP AUTO")
  /*
  if (complete && step == m_workflowManager->currentStep()) {
    // Give a brief delay for visual feedback, then advance
    QTimer::singleShot(300, this, [this, step]() {
      switch (step) {
      case WorkflowManager::PatientData:
        m_workflowManager->goToStep(WorkflowManager::Capture);
        break;
      case WorkflowManager::Capture:
        m_workflowManager->goToStep(WorkflowManager::Registration);
        break;
      case WorkflowManager::Registration:
        m_workflowManager->goToStep(WorkflowManager::Tracking);
        break;
      case WorkflowManager::Tracking:
        m_workflowManager->goToStep(WorkflowManager::AccuracyTest);
        break;
      case WorkflowManager::AccuracyTest:
        // Final step - show completion message
        QMessageBox::information(
            this, "Workflow Complete",
            "All workflow steps have been completed successfully!");
        break;
      }
    });
  }
  */
}

void XRayGUI::updateStepIndicators() {
  for (int i = 0; i < m_stepButtons.size(); i++) {
    QPushButton *btn = m_stepButtons[i];
    WorkflowManager::Step step = static_cast<WorkflowManager::Step>(i);
    bool isCurrent = (m_workflowManager->currentStep() == step);
    bool isComplete = m_workflowManager->isStepComplete(step);

    if (isCurrent) {
      // Active - cyan text with underline effect
      btn->setStyleSheet(MedicalStyle::getNavButtonActiveStyleSheet());
    } else if (isComplete) {
      // Completed - muted cyan
      btn->setStyleSheet(MedicalStyle::getNavButtonCompletedStyleSheet());
    } else {
      // Inactive - medium dark
      btn->setStyleSheet(MedicalStyle::getNavButtonInactiveStyleSheet());
    }
  }
}

void XRayGUI::updateNavigationButtons() {
  // Enable/disable navigation arrows based on current step
  if (m_prevButton) {
    bool canGoPrev =
        (m_workflowManager->currentStep() > WorkflowManager::PatientData);
    m_prevButton->setEnabled(canGoPrev);
  }
  if (m_nextButton) {
    bool canGoNext =
        (m_workflowManager->currentStep() < WorkflowManager::AccuracyTest);
    m_nextButton->setEnabled(canGoNext);
  }
}

// ============ Legacy Control Section ============

void XRayGUI::createControlSection(QVBoxLayout *parentLayout) {
  QGroupBox *controlGroup =
      new QGroupBox(QString::fromUtf8("🔧 Registration Controls"), this);
  controlGroup->setFont(QFont("Segoe UI", 12, QFont::Bold));
  QVBoxLayout *controlLayout = new QVBoxLayout(controlGroup);
  controlLayout->setSpacing(15);

  // First row of buttons
  QHBoxLayout *buttonRow1 = new QHBoxLayout();
  buttonRow1->setSpacing(15);

  m_registrationV2Button = createStyledButton(
      QString::fromUtf8("▶ Run 2D-2D\nRegistration"), MedicalStyle::PRIMARY);
  connect(m_registrationV2Button, &QPushButton::clicked, this,
          &XRayGUI::perform2DRegistrationV2);
  buttonRow1->addWidget(m_registrationV2Button);

  controlLayout->addLayout(buttonRow1);

  // Second row of buttons
  QHBoxLayout *buttonRow2 = new QHBoxLayout();
  buttonRow2->setSpacing(15);

  m_registrationCompareButton = createStyledButton(
      QString::fromUtf8("⇄ Compare All"), MedicalStyle::PRIMARY);
  connect(m_registrationCompareButton, &QPushButton::clicked, this,
          &XRayGUI::performCompareAll);
  buttonRow2->addWidget(m_registrationCompareButton);

  m_stereoVisionButton = createStyledButton(
      QString::fromUtf8("⌖ Launch Stereo Vision\n(Point Picking)"),
      MedicalStyle::SECONDARY);
  connect(m_stereoVisionButton, &QPushButton::clicked, this,
          &XRayGUI::launchStereoVision);
  buttonRow2->addWidget(m_stereoVisionButton);

  m_toolTrackingButton = createStyledButton(
      QString::fromUtf8("⟳ Launch Tool Tracking\n(Atracsys)"),
      MedicalStyle::SECONDARY);
  connect(m_toolTrackingButton, &QPushButton::clicked, this,
          &XRayGUI::launchToolTracking);
  buttonRow2->addWidget(m_toolTrackingButton);

  controlLayout->addLayout(buttonRow2);
  parentLayout->addWidget(controlGroup);
}

QPushButton *XRayGUI::createStyledButton(const QString &text,
                                         const QString &color) {
  QPushButton *button = new QPushButton(text, this);
  button->setMinimumSize(150, 60);
  button->setFont(QFont("Segoe UI", 10, QFont::Bold));
  button->setStyleSheet(MedicalStyle::getButtonStyleSheet(color));
  return button;
}

void XRayGUI::createConsoleSection(QVBoxLayout *parentLayout) {
  QGroupBox *consoleGroup =
      new QGroupBox(QString::fromUtf8("☰ Console Output & Results"), this);
  consoleGroup->setFont(QFont("Segoe UI", 12, QFont::Bold));
  QVBoxLayout *consoleMainLayout = new QVBoxLayout(consoleGroup);

  // Console text output (FIXED - not scrollable with results)
  m_outputText = new QTextEdit(this);
  m_outputText->setReadOnly(true);
  m_outputText->setFont(QFont("Consolas", 11));
  m_outputText->setMinimumHeight(150);
  m_outputText->setMaximumHeight(200);
  m_outputText->setStyleSheet(MedicalStyle::getConsoleStyleSheet());
  consoleMainLayout->addWidget(m_outputText);

  // Scrollable area for table and images only
  QScrollArea *resultsScroll = new QScrollArea(this);
  resultsScroll->setWidgetResizable(true);
  resultsScroll->setStyleSheet(
      QString("QScrollArea { border: none; background-color: %1; }")
          .arg(MedicalStyle::BACKGROUND));

  QWidget *resultsContent = new QWidget(this);
  QVBoxLayout *resultsLayout = new QVBoxLayout(resultsContent);

  // Comparison table container (inside scroll area)
  m_tableContainer = new QWidget(this);
  QVBoxLayout *tableContainerLayout = new QVBoxLayout(m_tableContainer);
  tableContainerLayout->setContentsMargins(0, 0, 0, 0);
  tableContainerLayout->setSpacing(5);

  // Table header with close button
  QWidget *tableHeader = new QWidget(this);
  QHBoxLayout *tableHeaderLayout = new QHBoxLayout(tableHeader);
  tableHeaderLayout->setContentsMargins(0, 0, 0, 0);
  tableHeaderLayout->addStretch();

  m_closeTableBtn = new QPushButton(QString::fromUtf8("✕ Close Table"), this);
  m_closeTableBtn->setFixedSize(100, 28);
  m_closeTableBtn->setCursor(Qt::PointingHandCursor);
  m_closeTableBtn->setStyleSheet(
      QString(R"(
        QPushButton {
            background-color: %1;
            color: %2;
            border: 2px solid %1;
            border-radius: 5px;
            font-weight: bold;
            font-size: 10px;
        }
        QPushButton:hover { background-color: #ff3333; }
    )")
          .arg(MedicalStyle::ERROR, MedicalStyle::TEXT_PRIMARY));
  connect(m_closeTableBtn, &QPushButton::clicked, this,
          [this]() { m_tableContainer->setVisible(false); });
  tableHeaderLayout->addWidget(m_closeTableBtn);
  tableContainerLayout->addWidget(tableHeader);

  m_comparisonTable = new QTableWidget(this);
  m_comparisonTable->setFont(QFont("Segoe UI", 9));
  // Minimal stylesheet - don't set item background so programmatic styling
  // works
  m_comparisonTable->setStyleSheet(
      R"(
    QTableWidget {
      background-color: #000000;
      gridline-color: #505050;
      border: 2px solid #505050;
      border-radius: 10px;
    }
    QTableWidget::item {
      padding: 6px;
    }
    QHeaderView::section {
      background-color: #000000;
      color: #ffffff;
      padding: 8px;
      border: 2px solid #505050;
      font-weight: bold;
    }
  )");
  tableContainerLayout->addWidget(m_comparisonTable);
  m_tableContainer->setVisible(false);
  resultsLayout->addWidget(m_tableContainer);

  // Preview group
  m_previewGroup =
      new QGroupBox(QString::fromUtf8("🖼 Indexed Image Previews"), this);
  m_previewGroup->setFont(QFont("Segoe UI", 12, QFont::Bold));
  m_previewGroup->setVisible(false);

  QVBoxLayout *previewMainLayout = new QVBoxLayout(m_previewGroup);
  previewMainLayout->setContentsMargins(5, 5, 5, 5);
  previewMainLayout->setSpacing(5);

  // Header with close button
  QWidget *headerWidget = new QWidget(this);
  QHBoxLayout *headerLayout = new QHBoxLayout(headerWidget);
  headerLayout->setContentsMargins(0, 0, 0, 0);
  headerLayout->addStretch();

  m_closePreviewBtn =
      new QPushButton(QString::fromUtf8("✕ Close Previews"), this);
  m_closePreviewBtn->setCursor(Qt::PointingHandCursor);
  m_closePreviewBtn->setFixedSize(120, 30);
  m_closePreviewBtn->setFont(QFont("Segoe UI", 9, QFont::Bold));
  m_closePreviewBtn->setStyleSheet(
      QString(R"(
        QPushButton { background-color: %1; color: %2; border: none; border-radius: 4px; }
        QPushButton:hover { background-color: #ff3333; }
    )")
          .arg(MedicalStyle::ERROR, MedicalStyle::TEXT_PRIMARY));
  connect(m_closePreviewBtn, &QPushButton::clicked,
          [this]() { m_previewGroup->setVisible(false); });
  headerLayout->addWidget(m_closePreviewBtn);
  previewMainLayout->addWidget(headerWidget);

  // Content area for images
  QWidget *contentWidget = new QWidget(this);
  QHBoxLayout *previewLayout = new QHBoxLayout(contentWidget);
  previewLayout->setContentsMargins(0, 0, 0, 0);
  previewLayout->setSpacing(15);
  previewMainLayout->addWidget(contentWidget);

  // Create image labels for each method
  QStringList methods = {"matlab", "cpp_spline", "cpp_no_spline"};
  QStringList methodTitles = {"MATLAB", "C++ Spline", "C++ No Spline"};

  for (int i = 0; i < methods.size(); ++i) {
    QString method = methods[i];
    QString title = methodTitles[i];

    QWidget *methodContainer = new QWidget(this);
    QVBoxLayout *methodLayout = new QVBoxLayout(methodContainer);

    QLabel *titleLabel = new QLabel(title, this);
    titleLabel->setStyleSheet(
        QString("color: %1;").arg(MedicalStyle::TEXT_PRIMARY));
    methodLayout->addWidget(titleLabel);

    // Images container
    QWidget *imagesContainer = new QWidget(this);
    QBoxLayout *imagesLayout =
        new QBoxLayout(QBoxLayout::LeftToRight, imagesContainer);
    imagesLayout->setContentsMargins(0, 0, 0, 0);
    imagesLayout->setSpacing(10);
    m_imageLayouts[method] = imagesLayout;

    // AP label
    AspectRatioLabel *apLabel = new AspectRatioLabel("AP: No Image", this);
    apLabel->setCursor(Qt::PointingHandCursor);
    apLabel->setStyleSheet(QString(R"(
            QLabel { border: 2px solid %1; background-color: #000000; color: %3; padding: 5px; }
            QLabel:hover { border: 2px solid %4; }
        )")
                               .arg(MedicalStyle::BORDER, MedicalStyle::SURFACE,
                                    MedicalStyle::TEXT_SECONDARY,
                                    MedicalStyle::SUCCESS));
    imagesLayout->addWidget(apLabel);

    // LP label
    AspectRatioLabel *lpLabel = new AspectRatioLabel("LP: No Image", this);
    lpLabel->setCursor(Qt::PointingHandCursor);
    lpLabel->setStyleSheet(QString(R"(
            QLabel { border: 2px solid %1; background-color: #000000; color: %3; padding: 5px; }
            QLabel:hover { border: 2px solid %4; }
        )")
                               .arg(MedicalStyle::BORDER, MedicalStyle::SURFACE,
                                    MedicalStyle::TEXT_SECONDARY,
                                    MedicalStyle::SUCCESS));
    imagesLayout->addWidget(lpLabel);

    methodLayout->addWidget(imagesContainer);

    // Connect double-click to open fullscreen view
    connect(apLabel, &AspectRatioLabel::doubleClicked, this,
            [this, apLabel]() { openFullscreenImage(apLabel); });
    connect(lpLabel, &AspectRatioLabel::doubleClicked, this,
            [this, lpLabel]() { openFullscreenImage(lpLabel); });

    m_imageLabels[method]["ap"] = apLabel;
    m_imageLabels[method]["lp"] = lpLabel;
    m_methodContainers[method] = methodContainer;
    previewLayout->addWidget(methodContainer);
  }

  resultsLayout->addWidget(m_previewGroup);
  resultsScroll->setWidget(resultsContent);
  consoleMainLayout->addWidget(resultsScroll);
  parentLayout->addWidget(consoleGroup);
}

void XRayGUI::clearUIState() {
  m_tableContainer->setVisible(false);
  m_previewGroup->setVisible(false);

  for (auto &methodLabels : m_imageLabels) {
    methodLabels["ap"]->clear();
    methodLabels["ap"]->setText("AP");
    methodLabels["lp"]->clear();
    methodLabels["lp"]->setText("LP");
  }
}

void XRayGUI::openFullscreenImage(QLabel *label) {
  AspectRatioLabel *aspectLabel = qobject_cast<AspectRatioLabel *>(label);
  if (!aspectLabel)
    return;

  QPixmap pixmap = aspectLabel->originalPixmap();
  if (pixmap.isNull())
    return;

  // Create dialog sized to fit the image
  QDialog *dialog = new QDialog(this);
  dialog->setWindowTitle("Image Preview");
  dialog->setWindowFlags(Qt::Window | Qt::WindowCloseButtonHint);
  dialog->setAttribute(Qt::WA_DeleteOnClose);
  dialog->setStyleSheet(QString("QDialog { background-color: %1; }")
                            .arg(MedicalStyle::BACKGROUND));

  QVBoxLayout *layout = new QVBoxLayout(dialog);
  layout->setContentsMargins(10, 10, 10, 10);
  layout->setSpacing(10);

  // Scale image to fit screen (max 90% of available size)
  QSize availableSize = QApplication::primaryScreen()->availableSize() * 0.9;
  QPixmap scaledPixmap = pixmap.scaled(availableSize, Qt::KeepAspectRatio,
                                       Qt::SmoothTransformation);

  QLabel *imageLabel = new QLabel(dialog);
  imageLabel->setPixmap(scaledPixmap);
  imageLabel->setAlignment(Qt::AlignCenter);
  layout->addWidget(imageLabel);

  // Close button
  QPushButton *closeButton = new QPushButton("Close", dialog);
  closeButton->setFixedSize(100, 35);
  closeButton->setCursor(Qt::PointingHandCursor);
  closeButton->setStyleSheet(
      QString(R"(
        QPushButton {
          background-color: %1;
          color: %2;
          border: none;
          border-radius: 5px;
          font-weight: bold;
          font-size: 12px;
        }
        QPushButton:hover { background-color: #ff3333; }
      )")
          .arg(MedicalStyle::ERROR, MedicalStyle::TEXT_PRIMARY));
  connect(closeButton, &QPushButton::clicked, dialog, &QDialog::close);

  QHBoxLayout *buttonLayout = new QHBoxLayout();
  buttonLayout->addStretch();
  buttonLayout->addWidget(closeButton);
  buttonLayout->addStretch();
  layout->addLayout(buttonLayout);

  // Size dialog to fit the scaled image plus button
  dialog->adjustSize();
  dialog->show();
}

void XRayGUI::perform2DRegistrationV1() {
  // V1.0 registration removed - only V2.0 (with spline) is supported
}

void XRayGUI::perform2DRegistrationV2() {
  QString selectedFolder = QString::fromStdWString(NativeUtils::selectFolder(
      QString("Select Folder with AP and LP Data (2D-2D v2.0)").toStdWString(),
      m_interface->baseOutputDir().toStdWString(),
      reinterpret_cast<void *>(winId())));

  if (selectedFolder.isEmpty())
    return;

  if (!m_interface->checkRegistrationReady(selectedFolder)) {
    QMessageBox::critical(
        this, "Invalid Folder",
        QString("The selected folder does not contain both inputAP.json and "
                "inputLP.json files.\n\nFolder: %1")
            .arg(selectedFolder));
    return;
  }

  m_registrationV2Button->setEnabled(false);
  m_registrationCompareButton->setEnabled(false);

  clearUIState();
  m_outputText->append("Running 2D-2D v2.0\n");
  QApplication::processEvents();

  auto result = m_interface->perform2DRegistration(selectedFolder, "2.0");

  if (!result.success) {
    m_outputText->append(QString("2D-2D v2.0 registration failed: %1\n")
                             .arg(result.errorMessage));
    QMessageBox::critical(this, "v2.0 Registration Failed",
                          result.errorMessage);
  } else {
    m_outputText->append("2D-2D v2.0 complete\n");
    m_apFlipPath = result.apFlipPath;
    m_lpFlipPath = result.lpFlipPath;
    m_projPath = QDir(selectedFolder).filePath("Output/projection_matrix.txt");

    // Print terminal output
    m_outputText->append("\n--- AP Terminal Output ---\n");
    QString apStdout = result.exeOutputs["ap_stdout"].toString();
    QString apStderr = result.exeOutputs["ap_stderr"].toString();
    if (!apStdout.isEmpty())
      m_outputText->append(apStdout);
    if (!apStderr.isEmpty())
      m_outputText->append(QString("STDERR: %1").arg(apStderr));

    m_outputText->append("\n--- LP Terminal Output ---\n");
    QString lpStdout = result.exeOutputs["lp_stdout"].toString();
    QString lpStderr = result.exeOutputs["lp_stderr"].toString();
    if (!lpStdout.isEmpty())
      m_outputText->append(lpStdout);
    if (!lpStderr.isEmpty())
      m_outputText->append(QString("STDERR: %1").arg(lpStderr));
    m_outputText->append("\n");

    m_outputText->append(QString("AP Flip: %1\n").arg(result.apFlipPath));
    m_outputText->append(QString("LP Flip: %1\n\n").arg(result.lpFlipPath));

    QMessageBox::information(
        this, "2D-2D v2.0",
        "Registration completed - check console for details");

    QVariantMap metrics =
        extractMetrics(result.exeOutputs, selectedFolder, "Output");
    displaySingleMethodTable("C++ Spline (v2.0)", metrics);
    loadPreviewImages(QVariantMap(), metrics, QVariantMap());
  }

  m_registrationV2Button->setEnabled(true);
  m_registrationCompareButton->setEnabled(true);
}

void XRayGUI::performMATLABRegistration() {
  // MATLAB registration removed - only C++ v2.0 is supported
  QMessageBox::information(this, "Not Available",
                           "MATLAB registration has been removed. Please use "
                           "the main registration button.");
}

void XRayGUI::onMATLABProgress(const QString &message) {
  // MATLAB removed - stub
  Q_UNUSED(message);
}

void XRayGUI::onMATLABFinished(const QVariantMap &results) {
  // MATLAB removed - stub
  Q_UNUSED(results);
}

void XRayGUI::onMATLABError(const QString &error) {
  // MATLAB removed - stub
  Q_UNUSED(error);
}

QString XRayGUI::createTempMATLABJson(const QString &originalPath) {
  // MATLAB removed - stub
  Q_UNUSED(originalPath);
  return QString();
}

void XRayGUI::cleanupTempMATLABJson(const QString &tempPath) {
  // MATLAB removed - stub
  Q_UNUSED(tempPath);
}

void XRayGUI::performCompareAll() {
  // Compare All removed - only v2.0 is supported now
  // Just redirect to perform2DRegistrationV2
  QMessageBox::information(
      this, "Compare All",
      "Compare All function has been simplified.\n"
      "Only C++ v2.0 (with spline) registration is now available.\n"
      "Click OK to run the registration.");
  perform2DRegistrationV2();
}

void XRayGUI::launchStereoVision() {
  QString selectedFolder = QFileDialog::getExistingDirectory(
      this, "Select Registration Output Folder (e.g., Output_CPP_NoSpline)",
      m_interface->baseOutputDir());

  if (selectedFolder.isEmpty())
    return;

  QDir outputFolder(selectedFolder);
  QString apFlip = outputFolder.filePath("AP/IP/APFlip.dcm");
  QString lpFlip = outputFolder.filePath("LP/IP/LPFlip.dcm");
  QString proj = outputFolder.filePath("projection_matrix.txt");

  QStringList missingFiles;
  if (!QFileInfo::exists(apFlip))
    missingFiles << "AP/IP/APFlip.dcm";
  if (!QFileInfo::exists(lpFlip))
    missingFiles << "LP/IP/LPFlip.dcm";
  if (!QFileInfo::exists(proj))
    missingFiles << "projection_matrix.txt";

  if (!missingFiles.isEmpty()) {
    QMessageBox::warning(
        this, "Invalid Folder",
        QString("The selected folder is missing required files:\n%1\n\nPlease "
                "select a valid registration output folder.")
            .arg(missingFiles.join("\n")));
    return;
  }

  m_outputText->append(
      QString("\n🔍 Launching Stereo Vision with data from: %1\n")
          .arg(QFileInfo(selectedFolder).fileName()));
  m_outputText->append(QString("  AP: %1\n").arg(apFlip));
  m_outputText->append(QString("  LP: %1\n").arg(lpFlip));
  m_outputText->append(QString("  Proj: %1\n").arg(proj));
  QApplication::processEvents();

  // Launch C++ Stereo Vision (uses DCMTK for DICOM support)
  QProcess::startDetached(QCoreApplication::applicationFilePath(),
                          QStringList()
                              << "--stereo" << "--image1" << apFlip
                              << "--image2" << lpFlip << "--proj" << proj);
  m_outputText->append("✓ Stereo Vision (C++ with DCMTK) launched\n");
}

void XRayGUI::launchToolTracking() {
  QString selectedFolder = QFileDialog::getExistingDirectory(
      this, "Select Registration Output Folder", m_interface->baseOutputDir(),
      QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);

  if (selectedFolder.isEmpty()) {
    return; // User cancelled
  }

  // Check for required files - MATLAB uses IP.dcm not Flip.dcm
  // Try APIP/LPIP naming convention first (matches MATLAB)
  QString apImage = QDir(selectedFolder).filePath("AP/IP/APIP.dcm");
  QString lpImage = QDir(selectedFolder).filePath("LP/IP/LPIP.dcm");

  // Also try APFlip/LPFlip naming convention as fallback
  if (!QFileInfo::exists(apImage)) {
    apImage = QDir(selectedFolder).filePath("AP/IP/APFlip.dcm");
  }
  if (!QFileInfo::exists(lpImage)) {
    lpImage = QDir(selectedFolder).filePath("LP/IP/LPFlip.dcm");
  }

  // Check for JSON projection matrix files
  QString apJson = QDir(selectedFolder).filePath("AP/outputAP.json");
  QString lpJson = QDir(selectedFolder).filePath("LP/outputLP.json");

  QStringList missingFiles;
  if (!QFileInfo::exists(apImage))
    missingFiles << "AP image (APIP.dcm or APFlip.dcm)";
  if (!QFileInfo::exists(lpImage))
    missingFiles << "LP image (LPIP.dcm or LPFlip.dcm)";
  if (!QFileInfo::exists(apJson))
    missingFiles << "AP/outputAP.json";
  if (!QFileInfo::exists(lpJson))
    missingFiles << "LP/outputLP.json";

  if (!missingFiles.isEmpty()) {
    QMessageBox::warning(
        this, "Invalid Folder",
        QString("The selected folder is missing required files:\n%1\n\nPlease "
                "select a valid registration output folder (e.g., "
                "Output_CPP_Spline).")
            .arg(missingFiles.join("\n")));
    return;
  }

  m_outputText->append(
      QString("\n🎯 Launching Tool Tracking with data from: %1\n")
          .arg(QFileInfo(selectedFolder).fileName()));
  m_outputText->append(QString("  AP: %1\n").arg(apImage));
  m_outputText->append(QString("  LP: %1\n").arg(lpImage));
  m_outputText->append(
      QString("  Proj: %1 (folder with JSON files)\n").arg(selectedFolder));
  QApplication::processEvents();

  // Launch Tracking Window - pass the folder as the projection matrix path
  // The loadProjectionMatrices function will look for outputAP.json and
  // outputLP.json
  QMessageBox::information(
      this, "Tracking",
      "Standalone tool tracking has been moved to Step 4 of the main workflow.\n"
      "Please use the 'Tracking' tab instead.");

  m_outputText->append("✓ Atracsys Tool Tracking launched\n");
}

QVariantMap XRayGUI::extractMetrics(const QVariantMap &exeOutputs,
                                    const QString &baseDir,
                                    const QString &outputFolderName) {
  QVariantMap metrics;
  metrics["ap_rpe"] = "N/A";
  metrics["ap_time"] = "N/A";
  metrics["lp_rpe"] = "N/A";
  metrics["lp_time"] = "N/A";
  metrics["ap_png_path"] = "Missing";
  metrics["lp_png_path"] = "Missing";

  if (exeOutputs.isEmpty())
    return metrics;

  // Use manual time if provided
  if (exeOutputs.contains("ap_time")) {
    metrics["ap_time"] =
        QString::number(exeOutputs["ap_time"].toDouble(), 'f', 2);
  }
  if (exeOutputs.contains("lp_time")) {
    metrics["lp_time"] =
        QString::number(exeOutputs["lp_time"].toDouble(), 'f', 2);
  }

  // Extract from AP stdout
  QString apStdout = exeOutputs["ap_stdout"].toString();
  if (!apStdout.isEmpty()) {
    // C++ pattern: "Calibration Error: X"
    QRegularExpression rpeRegex("Calibration Error[:\\s]+([0-9.]+)",
                                QRegularExpression::CaseInsensitiveOption);
    QRegularExpressionMatch match = rpeRegex.match(apStdout);
    if (!match.hasMatch()) {
      // MATLAB pattern: "Error = X"
      rpeRegex = QRegularExpression("Error\\s*=\\s*([0-9.]+)",
                                    QRegularExpression::CaseInsensitiveOption);
      match = rpeRegex.match(apStdout);
    }
    if (match.hasMatch()) {
      metrics["ap_rpe"] = match.captured(1);
    }

    // C++ pattern: "Total runtime: X s"
    QRegularExpression timeRegex("Total runtime[:\\s]+([0-9.]+)\\s*s",
                                 QRegularExpression::CaseInsensitiveOption);
    match = timeRegex.match(apStdout);
    if (!match.hasMatch()) {
      // MATLAB pattern: "Total Execution Time: X seconds"
      timeRegex =
          QRegularExpression("Total Execution Time[:\\s]+([0-9.]+)\\s*seconds",
                             QRegularExpression::CaseInsensitiveOption);
      match = timeRegex.match(apStdout);
    }
    if (match.hasMatch()) {
      metrics["ap_time"] = match.captured(1);
    }
  }

  // Extract from LP stdout
  QString lpStdout = exeOutputs["lp_stdout"].toString();
  if (!lpStdout.isEmpty()) {
    // C++ pattern
    QRegularExpression rpeRegex("Calibration Error[:\\s]+([0-9.]+)",
                                QRegularExpression::CaseInsensitiveOption);
    QRegularExpressionMatch match = rpeRegex.match(lpStdout);
    if (!match.hasMatch()) {
      // MATLAB pattern
      rpeRegex = QRegularExpression("Error\\s*=\\s*([0-9.]+)",
                                    QRegularExpression::CaseInsensitiveOption);
      match = rpeRegex.match(lpStdout);
    }
    if (match.hasMatch()) {
      metrics["lp_rpe"] = match.captured(1);
    }

    // C++ pattern
    QRegularExpression timeRegex("Total runtime[:\\s]+([0-9.]+)\\s*s",
                                 QRegularExpression::CaseInsensitiveOption);
    match = timeRegex.match(lpStdout);
    if (!match.hasMatch()) {
      // MATLAB pattern
      timeRegex =
          QRegularExpression("Total Execution Time[:\\s]+([0-9.]+)\\s*seconds",
                             QRegularExpression::CaseInsensitiveOption);
      match = timeRegex.match(lpStdout);
    }
    if (match.hasMatch()) {
      metrics["lp_time"] = match.captured(1);
    }
  }

  // JSON fallback for AP RPE
  if (metrics["ap_rpe"].toString() == "N/A") {
    QString apJsonPath =
        QDir(baseDir).filePath(outputFolderName + "/AP/outputAP.json");
    if (QFileInfo::exists(apJsonPath)) {
      QFile file(apJsonPath);
      if (file.open(QIODevice::ReadOnly)) {
        QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
        file.close();
        QJsonObject obj = doc.object();
        if (obj.contains("RPE")) {
          metrics["ap_rpe"] = QString::number(obj["RPE"].toDouble(), 'f', 4);
        } else if (obj.contains("error")) {
          metrics["ap_rpe"] = QString::number(obj["error"].toDouble(), 'f', 4);
        }
      }
    }
  }

  // JSON fallback for LP RPE
  if (metrics["lp_rpe"].toString() == "N/A") {
    QString lpJsonPath =
        QDir(baseDir).filePath(outputFolderName + "/LP/outputLP.json");
    if (QFileInfo::exists(lpJsonPath)) {
      QFile file(lpJsonPath);
      if (file.open(QIODevice::ReadOnly)) {
        QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
        file.close();
        QJsonObject obj = doc.object();
        if (obj.contains("RPE")) {
          metrics["lp_rpe"] = QString::number(obj["RPE"].toDouble(), 'f', 4);
        } else if (obj.contains("error")) {
          metrics["lp_rpe"] = QString::number(obj["error"].toDouble(), 'f', 4);
        }
      }
    }
  }

  // PNG paths
  QDir dir(baseDir);
  QString apPng = dir.filePath(outputFolderName + "/AP/PD/AP_indexed.png");
  if (!QFileInfo::exists(apPng)) {
    apPng = dir.filePath(outputFolderName + "/AP/PD/AP.png");
  }
  if (QFileInfo::exists(apPng)) {
    metrics["ap_png_path"] = apPng;
  }

  QString lpPng = dir.filePath(outputFolderName + "/LP/PD/LP_indexed.png");
  if (!QFileInfo::exists(lpPng)) {
    lpPng = dir.filePath(outputFolderName + "/LP/PD/LP.png");
  }
  if (QFileInfo::exists(lpPng)) {
    metrics["lp_png_path"] = lpPng;
  }

  return metrics;
}

void XRayGUI::displayComparisonTable(
    const QMap<QString, QVariantMap> &results) {
  m_tableContainer->setVisible(true);
  m_comparisonTable->setRowCount(4);
  m_comparisonTable->setColumnCount(7);
  m_comparisonTable->horizontalHeader()->setVisible(false);
  m_comparisonTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
  m_comparisonTable->verticalHeader()->setVisible(false);
  m_comparisonTable->setShowGrid(true);
  m_comparisonTable->setGridStyle(Qt::SolidLine);

  // Clean pure black theme stylesheet
  m_comparisonTable->setStyleSheet("QTableWidget { "
                                   "  background-color: #000000; "
                                   "  gridline-color: #505050; "
                                   "  border: 2px solid #505050; "
                                   "  border-radius: 10px; "
                                   "} "
                                   "QTableWidget::item { "
                                   "  padding: 6px; "
                                   "}");

  // Headers - no background
  auto createHeaderItem = [](const QString &text, bool isMainHeader = true) {
    QTableWidgetItem *item = new QTableWidgetItem(text);
    item->setFont(QFont("Segoe UI", isMainHeader ? 11 : 10, QFont::Bold));
    item->setTextAlignment(Qt::AlignCenter);
    // No background
    item->setBackground(QBrush(Qt::transparent));
    item->setForeground(QBrush(QColor("#ffffff")));
    (void)isMainHeader; // Unused for color now
    return item;
  };

  // Row 0: Method headers
  m_comparisonTable->setItem(0, 0, createHeaderItem("View"));
  m_comparisonTable->setSpan(0, 0, 2, 1);

  m_comparisonTable->setItem(0, 1, createHeaderItem("MATLAB"));
  m_comparisonTable->setSpan(0, 1, 1, 2);

  m_comparisonTable->setItem(0, 3, createHeaderItem("C++ Spline"));
  m_comparisonTable->setSpan(0, 3, 1, 2);

  m_comparisonTable->setItem(0, 5, createHeaderItem("C++ No Spline"));
  m_comparisonTable->setSpan(0, 5, 1, 2);

  // Row 1: Sub-headers
  m_comparisonTable->setItem(1, 1, createHeaderItem("RPE", false));
  m_comparisonTable->setItem(1, 2, createHeaderItem("Time(s)", false));
  m_comparisonTable->setItem(1, 3, createHeaderItem("RPE", false));
  m_comparisonTable->setItem(1, 4, createHeaderItem("Time(s)", false));
  m_comparisonTable->setItem(1, 5, createHeaderItem("RPE", false));
  m_comparisonTable->setItem(1, 6, createHeaderItem("Time(s)", false));

  // Get results
  QVariantMap matlab = results.value("matlab");
  QVariantMap cppSpline = results.value("cpp_spline");
  QVariantMap cppNoSpline = results.value("cpp_no_spline");

  // Row 2: AP data - no background
  auto createDataItem = [](const QString &text, bool isEvenRow = true) {
    QTableWidgetItem *item = new QTableWidgetItem(text);
    item->setFont(QFont("Segoe UI", 10));
    item->setTextAlignment(Qt::AlignCenter);
    // No background
    item->setBackground(QBrush(Qt::transparent));
    item->setForeground(QBrush(QColor("#e0e0e0")));
    (void)isEvenRow; // Unused
    return item;
  };

  m_comparisonTable->setItem(2, 0, createHeaderItem("AP"));
  m_comparisonTable->setItem(2, 1, createDataItem(matlab["ap_rpe"].toString()));
  m_comparisonTable->setItem(2, 2,
                             createDataItem(matlab["ap_time"].toString()));
  m_comparisonTable->setItem(2, 3,
                             createDataItem(cppSpline["ap_rpe"].toString()));
  m_comparisonTable->setItem(2, 4,
                             createDataItem(cppSpline["ap_time"].toString()));
  m_comparisonTable->setItem(2, 5,
                             createDataItem(cppNoSpline["ap_rpe"].toString()));
  m_comparisonTable->setItem(2, 6,
                             createDataItem(cppNoSpline["ap_time"].toString()));

  // Row 3: LP data (odd row - different color)
  m_comparisonTable->setItem(3, 0, createHeaderItem("LP"));
  m_comparisonTable->setItem(
      3, 1, createDataItem(matlab["lp_rpe"].toString(), false));
  m_comparisonTable->setItem(
      3, 2, createDataItem(matlab["lp_time"].toString(), false));
  m_comparisonTable->setItem(
      3, 3, createDataItem(cppSpline["lp_rpe"].toString(), false));
  m_comparisonTable->setItem(
      3, 4, createDataItem(cppSpline["lp_time"].toString(), false));
  m_comparisonTable->setItem(
      3, 5, createDataItem(cppNoSpline["lp_rpe"].toString(), false));
  m_comparisonTable->setItem(
      3, 6, createDataItem(cppNoSpline["lp_time"].toString(), false));

  // Column widths
  m_comparisonTable->horizontalHeader()->setSectionResizeMode(
      0, QHeaderView::Fixed);
  m_comparisonTable->setColumnWidth(0, 80);
  for (int col = 1; col < 7; ++col) {
    m_comparisonTable->horizontalHeader()->setSectionResizeMode(
        col, QHeaderView::Stretch);
  }

  // Row heights
  m_comparisonTable->setRowHeight(0, 35);
  m_comparisonTable->setRowHeight(1, 35);
  m_comparisonTable->setRowHeight(2, 30);
  m_comparisonTable->setRowHeight(3, 30);

  m_comparisonTable->setMinimumHeight(160);
  m_comparisonTable->setMaximumHeight(200);

  loadPreviewImages(matlab, cppSpline, cppNoSpline);
}

void XRayGUI::displaySingleMethodTable(const QString &methodName,
                                       const QVariantMap &metrics) {
  m_tableContainer->setVisible(true);
  m_comparisonTable->setRowCount(3);
  m_comparisonTable->setColumnCount(3);
  m_comparisonTable->horizontalHeader()->setVisible(false);
  m_comparisonTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
  m_comparisonTable->verticalHeader()->setVisible(false);
  m_comparisonTable->setShowGrid(true);
  m_comparisonTable->setGridStyle(Qt::SolidLine);

  // Clean pure black theme stylesheet
  m_comparisonTable->setStyleSheet("QTableWidget { "
                                   "  background-color: #000000; "
                                   "  gridline-color: #505050; "
                                   "  border: 2px solid #505050; "
                                   "  border-radius: 10px; "
                                   "} "
                                   "QTableWidget::item { "
                                   "  padding: 6px; "
                                   "}");

  // Headers - no background, just text
  auto createHeaderItem = [](const QString &text, bool isMainHeader = true) {
    QTableWidgetItem *item = new QTableWidgetItem(text);
    item->setFont(QFont("Segoe UI", isMainHeader ? 11 : 10, QFont::Bold));
    item->setTextAlignment(Qt::AlignCenter);
    // No background color
    item->setBackground(QBrush(Qt::transparent));
    item->setForeground(QBrush(QColor("#ffffff")));
    return item;
  };

  // Data items - no background
  auto createDataItem = [](const QString &text, bool isEvenRow = true) {
    QTableWidgetItem *item = new QTableWidgetItem(text);
    item->setFont(QFont("Segoe UI", 10));
    item->setTextAlignment(Qt::AlignCenter);
    // No background color
    item->setBackground(QBrush(Qt::transparent));
    item->setForeground(QBrush(QColor("#e0e0e0")));
    (void)isEvenRow; // Unused
    return item;
  };

  // Row 0: Method header
  m_comparisonTable->setItem(0, 0, createHeaderItem("View"));
  m_comparisonTable->setItem(0, 1, createHeaderItem(methodName));
  m_comparisonTable->setSpan(0, 1, 1, 2);

  // Row 1: Sub-headers - overwrite span items
  m_comparisonTable->setItem(1, 0, createHeaderItem(""));
  m_comparisonTable->setItem(1, 1, createHeaderItem("RPE", false));
  m_comparisonTable->setItem(1, 2, createHeaderItem("Time (s)", false));

  // Row 2: AP data
  m_comparisonTable->setItem(2, 0, createHeaderItem("AP"));
  m_comparisonTable->setItem(2, 1,
                             createDataItem(metrics["ap_rpe"].toString()));
  m_comparisonTable->setItem(2, 2,
                             createDataItem(metrics["ap_time"].toString()));

  // Row 3: LP data
  m_comparisonTable->setRowCount(4);
  m_comparisonTable->setItem(3, 0, createHeaderItem("LP"));
  m_comparisonTable->setItem(3, 1,
                             createDataItem(metrics["lp_rpe"].toString()));
  m_comparisonTable->setItem(3, 2,
                             createDataItem(metrics["lp_time"].toString()));

  // Column widths
  m_comparisonTable->horizontalHeader()->setSectionResizeMode(
      0, QHeaderView::Fixed);
  m_comparisonTable->setColumnWidth(0, 80);
  for (int col = 1; col < 3; ++col) {
    m_comparisonTable->horizontalHeader()->setSectionResizeMode(
        col, QHeaderView::Stretch);
  }

  // Row heights
  m_comparisonTable->setRowHeight(0, 35);
  m_comparisonTable->setRowHeight(1, 35);
  m_comparisonTable->setRowHeight(2, 30);
  m_comparisonTable->setRowHeight(3, 30);

  m_comparisonTable->setMinimumHeight(160);
  m_comparisonTable->setMaximumHeight(180);
}

void XRayGUI::loadPreviewImages(const QVariantMap &matlabResults,
                                const QVariantMap &cppSplineResults,
                                const QVariantMap &cppNoSplineResults) {
  m_previewGroup->setVisible(true);

  QMap<QString, QVariantMap> resultsMap;
  resultsMap["matlab"] = matlabResults;
  resultsMap["cpp_spline"] = cppSplineResults;
  resultsMap["cpp_no_spline"] = cppNoSplineResults;

  int activeCount = 0;
  for (const auto &r : resultsMap) {
    if (!r.isEmpty())
      activeCount++;
  }

  QBoxLayout::Direction layoutDirection =
      activeCount > 1 ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight;

  for (auto it = m_imageLayouts.begin(); it != m_imageLayouts.end(); ++it) {
    it.value()->setDirection(layoutDirection);
  }

  for (auto it = resultsMap.begin(); it != resultsMap.end(); ++it) {
    QString method = it.key();
    QVariantMap results = it.value();

    if (m_methodContainers.contains(method)) {
      m_methodContainers[method]->setVisible(!results.isEmpty());
    }

    if (results.isEmpty())
      continue;

    // Load AP image
    QString apPath = results["ap_png_path"].toString();
    if (apPath != "Missing" && QFileInfo::exists(apPath)) {
      QPixmap pixmap(apPath);
      if (!pixmap.isNull()) {
        m_imageLabels[method]["ap"]->setPixmap(pixmap);
        m_imageLabels[method]["ap"]->setProperty("image_path", apPath);
      } else {
        m_imageLabels[method]["ap"]->setText("AP: Failed to load");
      }
    } else {
      m_imageLabels[method]["ap"]->setText("AP: Missing");
    }

    // Load LP image
    QString lpPath = results["lp_png_path"].toString();
    if (lpPath != "Missing" && QFileInfo::exists(lpPath)) {
      QPixmap pixmap(lpPath);
      if (!pixmap.isNull()) {
        m_imageLabels[method]["lp"]->setPixmap(pixmap);
        m_imageLabels[method]["lp"]->setProperty("image_path", lpPath);
      } else {
        m_imageLabels[method]["lp"]->setText("LP: Failed to load");
      }
    } else {
      m_imageLabels[method]["lp"]->setText("LP: Missing");
    }
  }
}
