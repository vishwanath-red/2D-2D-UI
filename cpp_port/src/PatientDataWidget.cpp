#include "PatientDataWidget.h"
#include "MedicalStyle.h"
#include "NativeUtils.h"
#include "WorkflowManager.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QVBoxLayout>

PatientDataWidget::PatientDataWidget(WorkflowManager *workflow, QWidget *parent)
    : QWidget(parent), m_workflow(workflow) {
  m_dataFolder = QDir::homePath() + "/SpineSurgeryPro/Patients";
  QDir().mkpath(m_dataFolder);
  setupUI();
  loadPatientsFromStorage();
}

void PatientDataWidget::setupUI() {
  QVBoxLayout *mainLayout = new QVBoxLayout(this);
  mainLayout->setSpacing(15);
  mainLayout->setContentsMargins(15, 15, 15, 15);

  // Header
  QWidget *header = new QWidget(this);
  header->setStyleSheet(MedicalStyle::getHeaderStyleSheet());
  QHBoxLayout *headerLayout = new QHBoxLayout(header);

  QLabel *titleLabel = new QLabel("PATIENT DATABASE", this);
  titleLabel->setStyleSheet(MedicalStyle::getTitleStyleSheet());
  headerLayout->addWidget(titleLabel);

  headerLayout->addStretch();
  mainLayout->addWidget(header);

  // Content layout
  QHBoxLayout *contentLayout = new QHBoxLayout();
  contentLayout->setSpacing(15);

  // Left side: Patient Details + Table
  QWidget *leftPanel = new QWidget(this);
  QVBoxLayout *leftLayout = new QVBoxLayout(leftPanel);
  leftLayout->setSpacing(15);
  leftLayout->setContentsMargins(0, 0, 0, 0);

  setupInputPanel(leftPanel);
  setupTablePanel(leftPanel);

  contentLayout->addWidget(leftPanel, 3);

  // Right side: Preview
  QWidget *rightPanel = new QWidget(this);
  rightPanel->setMinimumWidth(250);
  rightPanel->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
  setupPreviewPanel(rightPanel);

  contentLayout->addWidget(rightPanel, 1);

  mainLayout->addLayout(contentLayout, 1);
}

void PatientDataWidget::setupInputPanel(QWidget *parent) {
  QWidget *inputPanel = new QWidget(this);
  inputPanel->setStyleSheet(MedicalStyle::getPanelStyleSheet());

  QVBoxLayout *panelLayout = new QVBoxLayout(inputPanel);
  panelLayout->setSpacing(15);
  panelLayout->setContentsMargins(20, 20, 20, 20);

  QLabel *sectionTitle = new QLabel("PATIENT DETAILS", this);
  sectionTitle->setStyleSheet(MedicalStyle::getSectionTitleStyleSheet());
  panelLayout->addWidget(sectionTitle);

  QGridLayout *inputLayout = new QGridLayout();
  inputLayout->setSpacing(12);

  // Row 1: Patient ID, Name
  QLabel *idLabel = new QLabel("PATIENT ID", this);
  idLabel->setStyleSheet(MedicalStyle::getMutedLabelStyleSheet());
  inputLayout->addWidget(idLabel, 0, 0);

  m_patientIdEdit = new QLineEdit(this);
  m_patientIdEdit->setPlaceholderText("Enter ID");
  m_patientIdEdit->setMinimumWidth(120);
  m_patientIdEdit->setStyleSheet(
      QString(
          "QLineEdit { background-color: #080808; border: 2px solid #404040; "
          "border-radius: 6px; padding: 10px; color: #e8e8e8; font-size: 13px; "
          "}"
          "QLineEdit:focus { border-color: %1; }")
          .arg(MedicalStyle::TEAL));
  inputLayout->addWidget(m_patientIdEdit, 0, 1);

  QLabel *nameLabel = new QLabel("NAME", this);
  nameLabel->setStyleSheet(MedicalStyle::getMutedLabelStyleSheet());
  inputLayout->addWidget(nameLabel, 0, 2);

  m_patientNameEdit = new QLineEdit(this);
  m_patientNameEdit->setPlaceholderText("Full Name");
  m_patientNameEdit->setMinimumWidth(200);
  m_patientNameEdit->setStyleSheet(
      QString(
          "QLineEdit { background-color: #080808; border: 2px solid #404040; "
          "border-radius: 6px; padding: 10px; color: #e8e8e8; font-size: 13px; "
          "}"
          "QLineEdit:focus { border-color: %1; }")
          .arg(MedicalStyle::TEAL));
  inputLayout->addWidget(m_patientNameEdit, 0, 3);

  // Row 2: Gender, DOB
  QLabel *genderLabel = new QLabel("GENDER", this);
  genderLabel->setStyleSheet(MedicalStyle::getMutedLabelStyleSheet());
  inputLayout->addWidget(genderLabel, 1, 0);

  m_genderCombo = new QComboBox(this);
  m_genderCombo->addItems({"Male", "Female", "Other"});
  m_genderCombo->setMinimumWidth(100);
  m_genderCombo->setStyleSheet(
      "QComboBox { background-color: #080808; border: 2px solid #404040; "
      "border-radius: 6px; padding: 10px; color: #e8e8e8; font-size: 13px; }"
      "QComboBox::drop-down { border: none; width: 24px; }"
      "QComboBox QAbstractItemView { background-color: #080808; color: "
      "#e8e8e8; font-size: 13px; "
      "selection-background-color: #1a3a3a; }");
  inputLayout->addWidget(m_genderCombo, 1, 1);

  QLabel *dobLabel = new QLabel("DOB", this);
  dobLabel->setStyleSheet(MedicalStyle::getMutedLabelStyleSheet());
  inputLayout->addWidget(dobLabel, 1, 2);

  m_dobEdit = new QDateEdit(this);
  m_dobEdit->setCalendarPopup(true);
  m_dobEdit->setDate(QDate(1990, 1, 1));
  m_dobEdit->setDisplayFormat("dd.MM.yyyy");
  m_dobEdit->setMinimumWidth(130);
  m_dobEdit->setStyleSheet(
      "QDateEdit { background-color: #080808; border: 2px solid #404040; "
      "border-radius: 6px; padding: 10px; color: #e8e8e8; font-size: 13px; }");
  inputLayout->addWidget(m_dobEdit, 1, 3);

  panelLayout->addLayout(inputLayout);

  // Buttons
  QHBoxLayout *btnLayout = new QHBoxLayout();
  btnLayout->setSpacing(10);

  m_clearBtn = new QPushButton("CLEAR", this);
  m_clearBtn->setMinimumSize(90, 42);
  m_clearBtn->setCursor(Qt::PointingHandCursor);
  m_clearBtn->setStyleSheet(MedicalStyle::getSecondaryButtonStyleSheet());
  connect(m_clearBtn, &QPushButton::clicked, this,
          &PatientDataWidget::onClearForm);
  btnLayout->addWidget(m_clearBtn);

  m_updateBtn = new QPushButton("UPDATE", this);
  m_updateBtn->setMinimumSize(90, 42);
  m_updateBtn->setCursor(Qt::PointingHandCursor);
  m_updateBtn->setStyleSheet(MedicalStyle::getSecondaryButtonStyleSheet());
  connect(m_updateBtn, &QPushButton::clicked, this,
          &PatientDataWidget::onUpdatePatient);
  btnLayout->addWidget(m_updateBtn);

  btnLayout->addStretch();

  m_addPatientBtn = new QPushButton("ADD PATIENT", this);
  m_addPatientBtn->setMinimumSize(140, 42);
  m_addPatientBtn->setCursor(Qt::PointingHandCursor);
  m_addPatientBtn->setStyleSheet(MedicalStyle::getPrimaryButtonStyleSheet());
  connect(m_addPatientBtn, &QPushButton::clicked, this,
          &PatientDataWidget::onAddPatient);
  btnLayout->addWidget(m_addPatientBtn);

  panelLayout->addLayout(btnLayout);

  static_cast<QVBoxLayout *>(parent->layout())->addWidget(inputPanel);
}

void PatientDataWidget::setupTablePanel(QWidget *parent) {
  QWidget *tablePanel = new QWidget(this);
  tablePanel->setStyleSheet(MedicalStyle::getPanelStyleSheet());

  QVBoxLayout *tableLayout = new QVBoxLayout(tablePanel);
  tableLayout->setSpacing(15);
  tableLayout->setContentsMargins(20, 20, 20, 20);

  // Header with search
  QHBoxLayout *headerLayout = new QHBoxLayout();

  QLabel *tableTitle = new QLabel("PATIENT RECORDS", this);
  tableTitle->setStyleSheet(MedicalStyle::getSectionTitleStyleSheet());
  headerLayout->addWidget(tableTitle);

  headerLayout->addStretch();

  QLabel *searchLabel = new QLabel("SEARCH", this);
  searchLabel->setStyleSheet(MedicalStyle::getMutedLabelStyleSheet());
  ;
  headerLayout->addWidget(searchLabel);

  m_searchEdit = new QLineEdit(this);
  m_searchEdit->setPlaceholderText("Keyword");
  m_searchEdit->setMinimumWidth(150);
  m_searchEdit->setStyleSheet(
      QString(
          "QLineEdit { background-color: #080808; border: 2px solid #404040; "
          "border-radius: 6px; padding: 10px; color: #e8e8e8; font-size: 13px; "
          "}"
          "QLineEdit:focus { border-color: %1; }")
          .arg(MedicalStyle::TEAL));
  connect(m_searchEdit, &QLineEdit::textChanged, this,
          &PatientDataWidget::onSearchTextChanged);
  headerLayout->addWidget(m_searchEdit);

  tableLayout->addLayout(headerLayout);

  // Table
  m_patientTable = new QTableWidget(this);
  m_patientTable->setColumnCount(7);
  m_patientTable->setHorizontalHeaderLabels({"#", "Patient ID", "Patient Name",
                                             "Gender", "DOB", "Reg. Date",
                                             "Time"});
  m_patientTable->setSelectionBehavior(QAbstractItemView::SelectRows);
  m_patientTable->setSelectionMode(QAbstractItemView::SingleSelection);
  m_patientTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
  m_patientTable->setAlternatingRowColors(false);
  m_patientTable->verticalHeader()->setVisible(false);
  m_patientTable->horizontalHeader()->setStretchLastSection(true);
  m_patientTable->setMinimumHeight(280);

  m_patientTable->setColumnWidth(0, 40);
  m_patientTable->setColumnWidth(1, 90);
  m_patientTable->setColumnWidth(2, 160);
  m_patientTable->setColumnWidth(3, 70);
  m_patientTable->setColumnWidth(4, 90);
  m_patientTable->setColumnWidth(5, 90);
  m_patientTable->setColumnWidth(6, 70);

  m_patientTable->setStyleSheet(
      "QTableWidget { background-color: #080808; border: 2px solid #404040; "
      "border-radius: 6px; gridline-color: #404040; color: #e8e8e8; font-size: "
      "13px; }"
      "QTableWidget::item { padding: 10px; }"
      "QTableWidget::item:selected { background-color: #1a3a3a; }"
      "QHeaderView::section { background-color: #0d0d0d; color: #888888; "
      "padding: 10px; border: none; border-bottom: 2px solid #404040; "
      "font-weight: bold; font-size: 13px; }");

  connect(m_patientTable, &QTableWidget::cellClicked, this,
          &PatientDataWidget::onPatientSelected);

  tableLayout->addWidget(m_patientTable);

  static_cast<QVBoxLayout *>(parent->layout())->addWidget(tablePanel);
}

void PatientDataWidget::setupPreviewPanel(QWidget *parent) {
  QVBoxLayout *previewLayout = new QVBoxLayout(parent);
  previewLayout->setSpacing(0);
  previewLayout->setContentsMargins(0, 0, 0, 0);

  // Main container - plain dark panel without group box
  QWidget *previewContainer = new QWidget(this);
  previewContainer->setStyleSheet(MedicalStyle::getPanelStyleSheet());
  QVBoxLayout *containerLayout = new QVBoxLayout(previewContainer);
  containerLayout->setSpacing(12);
  containerLayout->setContentsMargins(20, 20, 20, 20);

  // Title
  QLabel *titleLabel = new QLabel("PATIENT PREVIEW", this);
  titleLabel->setAlignment(Qt::AlignCenter);
  titleLabel->setStyleSheet(
      QString(
          "color: %1; font-size: 14px; font-weight: bold; "
          "letter-spacing: 2px; padding: 8px; background: transparent; border: "
          "none;")
          .arg(MedicalStyle::TEAL));
  containerLayout->addWidget(titleLabel);

  // Preview image placeholder
  QLabel *previewImage = new QLabel(this);
  previewImage->setMinimumSize(180, 100);
  previewImage->setAlignment(Qt::AlignCenter);
  previewImage->setText(QString::fromUtf8("👤"));
  previewImage->setStyleSheet(
      QString("QLabel { background-color: #080808; border: 1px solid #1a1a1a; "
              "border-radius: 8px; color: %1; font-size: 36px; }")
          .arg(MedicalStyle::TEAL));
  containerLayout->addWidget(previewImage);

  containerLayout->addSpacing(15);

  // Patient Name section
  QLabel *pnLabel = new QLabel("Patient Name", this);
  pnLabel->setStyleSheet(
      "color: #888888; font-size: 11px; font-weight: bold; "
      "letter-spacing: 1px; background: transparent; border: none;");
  containerLayout->addWidget(pnLabel);

  m_previewPatientName = new QLabel("--", this);
  m_previewPatientName->setStyleSheet("color: #ececec; font-size: 14px; "
                                      "background: transparent; border: none;");
  containerLayout->addWidget(m_previewPatientName);

  containerLayout->addSpacing(10);

  // Patient ID section
  QLabel *pidLabel = new QLabel("Patient ID", this);
  pidLabel->setStyleSheet(
      "color: #888888; font-size: 11px; font-weight: bold; "
      "letter-spacing: 1px; background: transparent; border: none;");
  containerLayout->addWidget(pidLabel);

  m_previewPatientId = new QLabel("--", this);
  m_previewPatientId->setStyleSheet(
      QString("color: %1; font-size: 14px; "
              "background: transparent; border: none;")
          .arg(MedicalStyle::TEAL));
  containerLayout->addWidget(m_previewPatientId);

  containerLayout->addSpacing(15);

  // Info grid - Gender, DOB, Reg Date, Time
  QGridLayout *infoGrid = new QGridLayout();
  infoGrid->setSpacing(6);
  infoGrid->setContentsMargins(0, 0, 0, 0);

  QLabel *gLabel = new QLabel("Gender:", this);
  gLabel->setStyleSheet("color: #666666; font-size: 11px; background: "
                        "transparent; border: none;");
  infoGrid->addWidget(gLabel, 0, 0);
  m_previewGender = new QLabel("--", this);
  m_previewGender->setStyleSheet("color: #ececec; font-size: 11px; background: "
                                 "transparent; border: none;");
  infoGrid->addWidget(m_previewGender, 0, 1);

  QLabel *rdLabel = new QLabel("Reg Date:", this);
  rdLabel->setStyleSheet("color: #666666; font-size: 11px; background: "
                         "transparent; border: none;");
  infoGrid->addWidget(rdLabel, 0, 2);
  m_previewRegDate = new QLabel("--", this);
  m_previewRegDate->setStyleSheet(
      QString("color: %1; font-size: 11px; "
              "background: transparent; border: none;")
          .arg(MedicalStyle::TEAL));
  infoGrid->addWidget(m_previewRegDate, 0, 3);

  QLabel *dLabel = new QLabel("DOB:", this);
  dLabel->setStyleSheet("color: #666666; font-size: 11px; background: "
                        "transparent; border: none;");
  infoGrid->addWidget(dLabel, 1, 0);
  m_previewDob = new QLabel("--", this);
  m_previewDob->setStyleSheet("color: #ececec; font-size: 11px; background: "
                              "transparent; border: none;");
  infoGrid->addWidget(m_previewDob, 1, 1);

  QLabel *tLabel = new QLabel("Time:", this);
  tLabel->setStyleSheet("color: #666666; font-size: 11px; background: "
                        "transparent; border: none;");
  infoGrid->addWidget(tLabel, 1, 2);
  m_previewTime = new QLabel("--", this);
  m_previewTime->setStyleSheet(
      QString("color: %1; font-size: 11px; background: "
              "transparent; border: none;")
          .arg(MedicalStyle::TEAL));
  infoGrid->addWidget(m_previewTime, 1, 3);

  containerLayout->addLayout(infoGrid);

  containerLayout->addStretch();

  // Bottom buttons
  QHBoxLayout *btnLayout = new QHBoxLayout();
  btnLayout->setSpacing(12);

  QPushButton *backBtn = new QPushButton("Back", this);
  backBtn->setMinimumSize(90, 36);
  backBtn->setCursor(Qt::PointingHandCursor);
  backBtn->setStyleSheet(
      "QPushButton { background-color: #1a1a1a; color: #888888; "
      "border: 1px solid #333333; border-radius: 6px; font-size: 12px; "
      "font-weight: bold; }"
      "QPushButton:hover { background-color: #252525; color: #ececec; }");
  btnLayout->addWidget(backBtn);

  m_loadBtn = new QPushButton("Load", this);
  m_loadBtn->setMinimumSize(90, 36);
  m_loadBtn->setCursor(Qt::PointingHandCursor);
  m_loadBtn->setStyleSheet(MedicalStyle::getPrimaryButtonStyleSheet());
  connect(m_loadBtn, &QPushButton::clicked, this,
          &PatientDataWidget::onLoadPatient);
  btnLayout->addWidget(m_loadBtn);

  containerLayout->addLayout(btnLayout);

  previewLayout->addWidget(previewContainer);
}

void PatientDataWidget::onAddPatient() {
  if (!validateInputs()) {
    return;
  }

  QString id = m_patientIdEdit->text().trimmed();
  QString name = m_patientNameEdit->text().trimmed();
  QString gender = m_genderCombo->currentText();
  QString dob = m_dobEdit->date().toString("dd.MM.yyyy");
  QString regDate = QDate::currentDate().toString("dd.MM.yyyy");
  QString time = QTime::currentTime().toString("h:mm AP");

  addPatientToTable(id, name, gender, dob, regDate, time);
  savePatientToStorage();
  onClearForm();

  QMessageBox::information(this, "Success",
                           QString("Patient %1 added successfully!").arg(name));
}

void PatientDataWidget::onClearForm() {
  m_patientIdEdit->clear();
  m_patientNameEdit->clear();
  m_genderCombo->setCurrentIndex(0);
  m_dobEdit->setDate(QDate(1990, 1, 1));
}

void PatientDataWidget::onUpdatePatient() {
  int row = m_patientTable->currentRow();
  if (row < 0) {
    QMessageBox::warning(this, "No Selection",
                         "Please select a patient to update.");
    return;
  }

  if (!validateInputs()) {
    return;
  }

  m_patientTable->item(row, 1)->setText(m_patientIdEdit->text().trimmed());
  m_patientTable->item(row, 2)->setText(m_patientNameEdit->text().trimmed());
  m_patientTable->item(row, 3)->setText(m_genderCombo->currentText());
  m_patientTable->item(row, 4)->setText(
      m_dobEdit->date().toString("dd.MM.yyyy"));

  savePatientToStorage();
  updatePreviewPanel(row);

  QMessageBox::information(this, "Updated", "Patient record updated.");
}

void PatientDataWidget::onLoadPatient() {
  int row = m_patientTable->currentRow();
  if (row < 0) {
    QMessageBox::warning(this, "No Selection",
                         "Please select a patient to load.");
    return;
  }

  QString patientId = m_patientTable->item(row, 1)->text();
  QString patientName = m_patientTable->item(row, 2)->text();

  // Create study folder for this patient
  QString studyFolder = m_dataFolder + "/" + patientId + "_" +
                        QDate::currentDate().toString("yyyyMMdd");
  QDir().mkpath(studyFolder);

  // Save patient info to study
  QJsonObject patientInfo;
  patientInfo["patient_id"] = patientId;
  patientInfo["patient_name"] = patientName;
  patientInfo["gender"] = m_patientTable->item(row, 3)->text();
  patientInfo["dob"] = m_patientTable->item(row, 4)->text();
  patientInfo["reg_date"] = m_patientTable->item(row, 5)->text();

  QFile file(studyFolder + "/patient_info.json");
  if (file.open(QIODevice::WriteOnly)) {
    file.write(QJsonDocument(patientInfo).toJson());
    file.close();
  }

  m_workflow->setStudyFolder(studyFolder);
  m_workflow->setStepComplete(WorkflowManager::PatientData, true);

  emit studyLoaded(studyFolder);

  QMessageBox::information(this, "Patient Loaded",
                           QString("Loaded patient: %1\nStudy folder: %2")
                               .arg(patientName, studyFolder));
}

void PatientDataWidget::onPatientSelected(int row, int column) {
  Q_UNUSED(column);
  updatePreviewPanel(row);

  // Fill form with selected patient data
  if (row >= 0 && row < m_patientTable->rowCount()) {
    m_patientIdEdit->setText(m_patientTable->item(row, 1)->text());
    m_patientNameEdit->setText(m_patientTable->item(row, 2)->text());

    QString gender = m_patientTable->item(row, 3)->text();
    int genderIndex = m_genderCombo->findText(gender);
    if (genderIndex >= 0)
      m_genderCombo->setCurrentIndex(genderIndex);

    QDate dob =
        QDate::fromString(m_patientTable->item(row, 4)->text(), "dd.MM.yyyy");
    if (dob.isValid())
      m_dobEdit->setDate(dob);
  }
}

void PatientDataWidget::onSearchTextChanged(const QString &text) {
  for (int row = 0; row < m_patientTable->rowCount(); ++row) {
    bool match = false;
    for (int col = 0; col < m_patientTable->columnCount(); ++col) {
      QTableWidgetItem *item = m_patientTable->item(row, col);
      if (item && item->text().contains(text, Qt::CaseInsensitive)) {
        match = true;
        break;
      }
    }
    m_patientTable->setRowHidden(row, !match);
  }
}

void PatientDataWidget::refreshPatientTable() { loadPatientsFromStorage(); }

bool PatientDataWidget::validateInputs() {
  if (m_patientIdEdit->text().trimmed().isEmpty()) {
    QMessageBox::warning(this, "Validation Error", "Patient ID is required.");
    m_patientIdEdit->setFocus();
    return false;
  }
  if (m_patientNameEdit->text().trimmed().isEmpty()) {
    QMessageBox::warning(this, "Validation Error", "Patient Name is required.");
    m_patientNameEdit->setFocus();
    return false;
  }
  return true;
}

void PatientDataWidget::addPatientToTable(
    const QString &id, const QString &name, const QString &gender,
    const QString &dob, const QString &regDate, const QString &time) {
  int row = m_patientTable->rowCount();
  m_patientTable->insertRow(row);

  m_patientTable->setItem(row, 0,
                          new QTableWidgetItem(QString::number(row + 1)));
  m_patientTable->setItem(row, 1, new QTableWidgetItem(id));
  m_patientTable->setItem(row, 2, new QTableWidgetItem(name));
  m_patientTable->setItem(row, 3, new QTableWidgetItem(gender));
  m_patientTable->setItem(row, 4, new QTableWidgetItem(dob));
  m_patientTable->setItem(row, 5, new QTableWidgetItem(regDate));

  // Add arrow icon in last column
  QTableWidgetItem *timeItem =
      new QTableWidgetItem(time + QString::fromUtf8("  →"));
  timeItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
  m_patientTable->setItem(row, 6, timeItem);

  // Center align serial number
  m_patientTable->item(row, 0)->setTextAlignment(Qt::AlignCenter);
}

void PatientDataWidget::loadPatientsFromStorage() {
  m_patientTable->setRowCount(0);

  QString jsonPath = m_dataFolder + "/patients.json";
  QFile file(jsonPath);
  if (!file.open(QIODevice::ReadOnly)) {
    return;
  }

  QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
  file.close();

  QJsonArray patients = doc.array();
  for (const QJsonValue &val : patients) {
    QJsonObject p = val.toObject();
    addPatientToTable(p["id"].toString(), p["name"].toString(),
                      p["gender"].toString(), p["dob"].toString(),
                      p["reg_date"].toString(), p["time"].toString());
  }
}

void PatientDataWidget::savePatientToStorage() {
  QJsonArray patients;

  for (int row = 0; row < m_patientTable->rowCount(); ++row) {
    QJsonObject p;
    p["id"] = m_patientTable->item(row, 1)->text();
    p["name"] = m_patientTable->item(row, 2)->text();
    p["gender"] = m_patientTable->item(row, 3)->text();
    p["dob"] = m_patientTable->item(row, 4)->text();
    p["reg_date"] = m_patientTable->item(row, 5)->text();
    QString timeText = m_patientTable->item(row, 6)->text();
    timeText.remove(QString::fromUtf8("  →"));
    p["time"] = timeText;
    patients.append(p);
  }

  QString jsonPath = m_dataFolder + "/patients.json";
  QFile file(jsonPath);
  if (file.open(QIODevice::WriteOnly)) {
    file.write(QJsonDocument(patients).toJson());
    file.close();
  }
}

void PatientDataWidget::updatePreviewPanel(int row) {
  if (row < 0 || row >= m_patientTable->rowCount()) {
    return;
  }

  m_previewPatientId->setText(m_patientTable->item(row, 1)->text());
  m_previewPatientName->setText(m_patientTable->item(row, 2)->text());
  m_previewGender->setText(m_patientTable->item(row, 3)->text());
  m_previewDob->setText(m_patientTable->item(row, 4)->text());
  m_previewRegDate->setText(m_patientTable->item(row, 5)->text());

  QString timeText = m_patientTable->item(row, 6)->text();
  timeText.remove(QString::fromUtf8("  →"));
  m_previewTime->setText(timeText);
}
