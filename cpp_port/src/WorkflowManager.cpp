#include "WorkflowManager.h"

WorkflowManager::WorkflowManager(QObject *parent)
    : QObject(parent), m_currentStep(PatientData) {
  // Initialize all steps as incomplete
  for (int i = 0; i < 5; i++) {
    m_stepComplete[i] = false;
  }
}

bool WorkflowManager::canGoNext() const {
  // Can go to next step if current step is complete and not at last step
  return m_currentStep < AccuracyTest && isStepComplete(m_currentStep);
}

bool WorkflowManager::canGoPrevious() const {
  return m_currentStep > PatientData;
}

bool WorkflowManager::goToStep(Step step) {
  if (step == m_currentStep) {
    return true;
  }

  // Allow free navigation to any step (like the reference UI)
  Step oldStep = m_currentStep;
  m_currentStep = step;
  emit stepChanged(m_currentStep, oldStep);
  return true;
}

bool WorkflowManager::goNext() {
  if (!canGoNext()) {
    return false;
  }
  return goToStep(static_cast<Step>(static_cast<int>(m_currentStep) + 1));
}

bool WorkflowManager::goPrevious() {
  if (!canGoPrevious()) {
    return false;
  }
  return goToStep(static_cast<Step>(static_cast<int>(m_currentStep) - 1));
}

bool WorkflowManager::isStepComplete(Step step) const {
  if (step < 0 || step > AccuracyTest) {
    return false;
  }
  return m_stepComplete[static_cast<int>(step)];
}

void WorkflowManager::setStepComplete(Step step, bool complete) {
  if (step < 0 || step > AccuracyTest) {
    return;
  }
  int idx = static_cast<int>(step);
  if (m_stepComplete[idx] != complete) {
    m_stepComplete[idx] = complete;
    emit stepCompletionChanged(step, complete);
  }
}

void WorkflowManager::setPatientId(const QString &id) {
  m_patientId = id;
  emit workflowDataChanged();
}

void WorkflowManager::setStudyFolder(const QString &folder) {
  m_studyFolder = folder;
  emit workflowDataChanged();
}

void WorkflowManager::setApJsonPath(const QString &path) {
  m_apJsonPath = path;
  emit workflowDataChanged();
}

void WorkflowManager::setLpJsonPath(const QString &path) {
  m_lpJsonPath = path;
  emit workflowDataChanged();
}

void WorkflowManager::setRegisteredApPath(const QString &path) {
  m_registeredApPath = path;
  emit workflowDataChanged();
}

void WorkflowManager::setRegisteredLpPath(const QString &path) {
  m_registeredLpPath = path;
  emit workflowDataChanged();
}

void WorkflowManager::setProjectionMatrixPath(const QString &path) {
  m_projectionMatrixPath = path;
  emit workflowDataChanged();
}

void WorkflowManager::setTrackerUrl(const QString &url) {
  m_trackerUrl = url;
  emit workflowDataChanged();
}

void WorkflowManager::setToolId(const QString &id) {
  m_toolId = id;
  emit workflowDataChanged();
}

void WorkflowManager::setRefId(const QString &id) {
  m_refId = id;
  emit workflowDataChanged();
}

void WorkflowManager::setDdMarkerId(const QString &id) {
  m_ddMarkerId = id;
  emit workflowDataChanged();
}

void WorkflowManager::setCameraConnected(bool connected) {
  m_cameraConnected = connected;
  emit workflowDataChanged();
}

QString WorkflowManager::stepName(Step step) {
  switch (step) {
  case PatientData:
    return "Patient Data";
  case Capture:
    return "Image Capture";
  case Registration:
    return "Registration";
  case Tracking:
    return "Tracking";
  case AccuracyTest:
    return "Accuracy Test";
  default:
    return "Unknown";
  }
}

QString WorkflowManager::stepIcon(Step step) {
  switch (step) {
  case PatientData:
    return QString::fromUtf8("👤");
  case Capture:
    return QString::fromUtf8("📷");
  case Registration:
    return QString::fromUtf8("🔄");
  case Tracking:
    return QString::fromUtf8("🎯");
  case AccuracyTest:
    return QString::fromUtf8("✓");
  default:
    return QString::fromUtf8("?");
  }
}
