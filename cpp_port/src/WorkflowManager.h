#ifndef WORKFLOWMANAGER_H
#define WORKFLOWMANAGER_H

#include <QObject>
#include <QString>
#include <QVariantMap>

/**
 * WorkflowManager - Central state machine for the 5-step clinical workflow
 *
 * Steps:
 * 1. Patient Data - Create/load patient records
 * 2. Capture - Capture AP/LP X-rays with markers
 * 3. Registration - 2D-2D registration
 * 4. Tracking - Real-time tool tracking
 * 5. Accuracy Test - Validation measurements
 */
class WorkflowManager : public QObject {
  Q_OBJECT

public:
  enum Step {
    PatientData = 0,
    Capture = 1,
    Registration = 2,
    Tracking = 3,
    AccuracyTest = 4
  };
  Q_ENUM(Step)

  explicit WorkflowManager(QObject *parent = nullptr);

  // Navigation
  Step currentStep() const { return m_currentStep; }
  bool canGoNext() const;
  bool canGoPrevious() const;
  bool goToStep(Step step);
  bool goNext();
  bool goPrevious();

  // Step completion
  bool isStepComplete(Step step) const;
  void setStepComplete(Step step, bool complete);

  // Workflow context data
  void setPatientId(const QString &id);
  QString patientId() const { return m_patientId; }

  void setStudyFolder(const QString &folder);
  QString studyFolder() const { return m_studyFolder; }

  void setApJsonPath(const QString &path);
  QString apJsonPath() const { return m_apJsonPath; }

  void setLpJsonPath(const QString &path);
  QString lpJsonPath() const { return m_lpJsonPath; }

  void setRegisteredApPath(const QString &path);
  QString registeredApPath() const { return m_registeredApPath; }

  void setRegisteredLpPath(const QString &path);
  QString registeredLpPath() const { return m_registeredLpPath; }

  void setProjectionMatrixPath(const QString &path);
  QString projectionMatrixPath() const { return m_projectionMatrixPath; }

  // Shared camera/tracker configuration (set in Capture, reused in Tracking)
  void setTrackerUrl(const QString &url);
  QString trackerUrl() const { return m_trackerUrl; }

  void setToolId(const QString &id);
  QString toolId() const { return m_toolId; }

  void setRefId(const QString &id);
  QString refId() const { return m_refId; }

  void setDdMarkerId(const QString &id);
  QString ddMarkerId() const { return m_ddMarkerId; }

  bool isCameraConnected() const { return m_cameraConnected; }
  void setCameraConnected(bool connected);

  // Step names for UI
  static QString stepName(Step step);
  static QString stepIcon(Step step);
  static int stepCount() { return 5; }

signals:
  void stepChanged(Step newStep, Step oldStep);
  void stepCompletionChanged(Step step, bool complete);
  void workflowDataChanged();

private:
  Step m_currentStep;
  bool m_stepComplete[5];

  // Workflow context
  QString m_patientId;
  QString m_studyFolder;
  QString m_apJsonPath;
  QString m_lpJsonPath;
  QString m_registeredApPath;
  QString m_registeredLpPath;
  QString m_projectionMatrixPath;

  // Shared camera/tracker settings
  QString m_trackerUrl;
  QString m_toolId;
  QString m_refId;
  QString m_ddMarkerId;
  bool m_cameraConnected = false;
};

#endif // WORKFLOWMANAGER_H
