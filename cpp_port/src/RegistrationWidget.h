#ifndef REGISTRATIONWIDGET_H
#define REGISTRATIONWIDGET_H

#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QTextEdit>
#include <QWidget>

class WorkflowManager;

/**
 * RegistrationWidget - Step 3: 2D-2D Registration
 * Run registration on captured images
 */
class RegistrationWidget : public QWidget {
  Q_OBJECT

public:
  explicit RegistrationWidget(WorkflowManager *workflow,
                              QWidget *parent = nullptr);

public slots:
  void onWorkflowDataChanged();
  void runRegistrationAuto(); // Called automatically after import
  void onRegistrationOutput(const QString &captureType,
                            const QString &outputPath); // From CaptureWidget

signals:
  void registrationComplete(bool success);

private slots:
  void onRunRegistration();
  void onRegistrationFinished(int exitCode);
  void onSelectFolder();

private:
  void setupUI();
  void updateInputPreviews();
  void displayOutputImages();
  void appendLog(const QString &message);
  bool loadJsonsFromFolder(const QString &folderPath);
  void loadDicomPreview(QLabel *label, const QString &jsonPath);
  void loadScaledPreview(QLabel *label, const QString &imagePath);
  void showFullscreenImage(const QString &imagePath); // Double-click zoom

  WorkflowManager *m_workflow;

  // Input previews
  QLabel *m_inputApLabel;
  QLabel *m_inputLpLabel;

  // Output previews
  QLabel *m_outputApLabel;
  QLabel *m_outputLpLabel;

  // Controls
  QPushButton *m_selectFolderBtn;
  QPushButton *m_runRegistrationBtn;
  QProgressBar *m_progressBar;
  QTextEdit *m_logArea;
  QLabel *m_statusLabel;

  // State
  bool m_registrationDone;
  QString m_selectedFolder;

  // Store image paths for auto-scaling on resize
  QString m_inputApImagePath;
  QString m_inputLpImagePath;
  QString m_outputApImagePath;
  QString m_outputLpImagePath;

protected:
  void resizeEvent(QResizeEvent *event) override;
  void rescaleAllPreviews();
  bool eventFilter(QObject *watched, QEvent *event) override;
};

#endif // REGISTRATIONWIDGET_H
