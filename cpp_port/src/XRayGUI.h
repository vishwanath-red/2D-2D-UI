#ifndef XRAYGUI_H
#define XRAYGUI_H

#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMainWindow>
#include <QMap>
#include <QPushButton>
#include <QStackedWidget>
#include <QTableWidget>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QVariantMap>

#include "AspectRatioLabel.h"
#include "MATLABWorker.h"
#include "WorkflowManager.h"
#include "XRayCaptureInterface.h"

// Forward declarations
class PatientDataWidget;
class CaptureWidget;
class RegistrationWidget;
class TrackingWidget;
class AccuracyTestWidget;

/**
 * XRayGUI - Main Window for Spine Surgery Optical Tracking System
 * Industry-ready medical software with 5-step workflow:
 * 1. Patient Data
 * 2. Image Capture
 * 3. Registration
 * 4. Tracking
 * 5. Accuracy Test
 */
class XRayGUI : public QMainWindow {
  Q_OBJECT

public:
  explicit XRayGUI(XRayCaptureInterface *interface, QWidget *parent = nullptr);

  // Mode accessor
  bool isOnlineMode() const { return m_onlineMode; }

signals:
  void modeChanged(bool online); // Emitted when mode changes

private slots:
  // Step navigation
  void onStepClicked(int step);
  void onNextClicked();
  void onPreviousClicked();
  void onStepChanged(WorkflowManager::Step newStep,
                     WorkflowManager::Step oldStep);
  void onStepCompletionChanged(WorkflowManager::Step step, bool complete);

  // Mode toggle
  void onModeToggle();

  // Legacy slots (kept for compatibility)
  void perform2DRegistrationV1();
  void perform2DRegistrationV2();
  void performMATLABRegistration();
  void performCompareAll();
  void launchStereoVision();
  void launchToolTracking();

  // MATLAB worker callbacks
  void onMATLABProgress(const QString &message);
  void onMATLABFinished(const QVariantMap &results);
  void onMATLABError(const QString &error);

  // Menu actions
  void onLoadRegistrationData();
  void onLoadStudy();
  void onLaunchStereoVision();
  void onLaunchTracking();
  void onShowSettings();
  void onShowAbout();

private:
  // UI Setup
  void applyDarkTheme();
  void createMenuBar();
  void createStepNavigationBar(QVBoxLayout *parentLayout);
  void createStepContentArea(QVBoxLayout *parentLayout);
  void createNavigationButtons(QVBoxLayout *parentLayout);
  void updateStepIndicators();
  void updateNavigationButtons();

  // Legacy UI setup
  void createControlSection(QVBoxLayout *parentLayout);
  void createConsoleSection(QVBoxLayout *parentLayout);
  QPushButton *createStyledButton(const QString &text, const QString &color);
  QPushButton *createStepButton(int stepNum, const QString &name,
                                const QString &icon);

  // Helper methods
  void clearUIState();
  void openFullscreenImage(QLabel *label);

  // MATLAB JSON helpers
  QString createTempMATLABJson(const QString &originalPath);
  void cleanupTempMATLABJson(const QString &tempPath);

  // Metrics and display
  QVariantMap extractMetrics(const QVariantMap &exeOutputs,
                             const QString &baseDir,
                             const QString &outputFolderName);
  void displayComparisonTable(const QMap<QString, QVariantMap> &results);
  void displaySingleMethodTable(const QString &methodName,
                                const QVariantMap &metrics);
  void loadPreviewImages(const QVariantMap &matlabResults,
                         const QVariantMap &cppSplineResults,
                         const QVariantMap &cppNoSplineResults);

  // Member variables
  XRayCaptureInterface *m_interface;
  WorkflowManager *m_workflowManager;
  MATLABWorker *m_matlabWorker;
  QString m_selectedFolder;

  // Online/Offline mode
  bool m_onlineMode;
  QPushButton *m_modeButton;
  QLabel *m_modeDot;

  // Stored paths for stereo vision
  QString m_apFlipPath;
  QString m_lpFlipPath;
  QString m_projPath;

  // Temp MATLAB JSON paths
  QString m_tempApJson;
  QString m_tempLpJson;

  // Step widgets
  PatientDataWidget *m_patientWidget;
  CaptureWidget *m_captureWidget;
  RegistrationWidget *m_registrationWidget;
  TrackingWidget *m_trackingWidget;
  AccuracyTestWidget *m_accuracyWidget;

  // Navigation UI
  QVector<QPushButton *> m_stepButtons;
  QStackedWidget *m_stepStack;
  QPushButton *m_prevButton;
  QPushButton *m_nextButton;
  QLabel *m_stepStatusLabel;

  // Legacy UI Elements (kept for compatibility)
  QPushButton *m_registrationV1Button;
  QPushButton *m_registrationV2Button;
  QPushButton *m_registrationMATLABButton;
  QPushButton *m_registrationCompareButton;
  QPushButton *m_stereoVisionButton;
  QPushButton *m_toolTrackingButton;
  QPushButton *m_closePreviewBtn;

  QTextEdit *m_outputText;
  QTableWidget *m_comparisonTable;
  QGroupBox *m_previewGroup;
  QWidget *m_tableContainer;
  QPushButton *m_closeTableBtn;

  // Image labels for preview
  QMap<QString, QMap<QString, AspectRatioLabel *>> m_imageLabels;
  QMap<QString, QWidget *> m_methodContainers;
  QMap<QString, QBoxLayout *> m_imageLayouts;
};

#endif // XRAYGUI_H
