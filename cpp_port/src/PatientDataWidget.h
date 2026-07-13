#ifndef PATIENTDATAWIDGET_H
#define PATIENTDATAWIDGET_H

#include <QComboBox>
#include <QDateEdit>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QWidget>

class WorkflowManager;

/**
 * PatientDataWidget - Step 1: Patient Data Management
 * Professional patient database interface with table, search, and preview
 */
class PatientDataWidget : public QWidget {
  Q_OBJECT

public:
  explicit PatientDataWidget(WorkflowManager *workflow,
                             QWidget *parent = nullptr);

signals:
  void studyCreated(const QString &studyFolder);
  void studyLoaded(const QString &studyFolder);

private slots:
  void onAddPatient();
  void onClearForm();
  void onUpdatePatient();
  void onLoadPatient();
  void onPatientSelected(int row, int column);
  void onSearchTextChanged(const QString &text);
  void refreshPatientTable();

private:
  void setupUI();
  void setupInputPanel(QWidget *parent);
  void setupTablePanel(QWidget *parent);
  void setupPreviewPanel(QWidget *parent);
  bool validateInputs();
  void addPatientToTable(const QString &id, const QString &name,
                         const QString &gender, const QString &dob,
                         const QString &regDate, const QString &time);
  void loadPatientsFromStorage();
  void savePatientToStorage();
  void updatePreviewPanel(int row);

  WorkflowManager *m_workflow;

  // Input fields - Patient Details
  QLineEdit *m_patientIdEdit;
  QLineEdit *m_patientNameEdit;
  QComboBox *m_genderCombo;
  QDateEdit *m_dobEdit;

  // Buttons
  QPushButton *m_addPatientBtn;
  QPushButton *m_clearBtn;
  QPushButton *m_updateBtn;
  QPushButton *m_loadBtn;

  // Search
  QLineEdit *m_searchEdit;

  // Patient table
  QTableWidget *m_patientTable;

  // Preview panel
  QLabel *m_previewPatientName;
  QLabel *m_previewPatientId;
  QLabel *m_previewGender;
  QLabel *m_previewDob;
  QLabel *m_previewRegDate;
  QLabel *m_previewTime;

  // Status
  QLabel *m_statusLabel;
  QString m_dataFolder;
};

#endif // PATIENTDATAWIDGET_H
