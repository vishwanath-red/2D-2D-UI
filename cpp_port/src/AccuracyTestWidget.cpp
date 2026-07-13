#include "AccuracyTestWidget.h"
#include "MedicalStyle.h"
#include "WorkflowManager.h"

#include <QDateTime>
#include <QFile>
#include <QFileDialog>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QTextStream>
#include <QVBoxLayout>
#include <cmath>

AccuracyTestWidget::AccuracyTestWidget(WorkflowManager *workflow,
                                       QWidget *parent)
    : QWidget(parent), m_workflow(workflow) {
  setupUI();
}

void AccuracyTestWidget::setupUI() {
  QVBoxLayout *mainLayout = new QVBoxLayout(this);
  mainLayout->setSpacing(20);
  mainLayout->setContentsMargins(15, 15, 15, 15);

  // Header
  QWidget *header = new QWidget(this);
  header->setStyleSheet(MedicalStyle::getHeaderStyleSheet());
  QHBoxLayout *headerLayout = new QHBoxLayout(header);

  QLabel *titleLabel = new QLabel("ACCURACY VALIDATION", this);
  titleLabel->setStyleSheet(MedicalStyle::getTitleStyleSheet());
  headerLayout->addWidget(titleLabel);

  headerLayout->addStretch();
  mainLayout->addWidget(header);

  // Control Bar
  QWidget *controlBar = new QWidget(this);
  controlBar->setStyleSheet(MedicalStyle::getHeaderStyleSheet());
  QHBoxLayout *controlLayout = new QHBoxLayout(controlBar);
  controlLayout->setContentsMargins(20, 15, 20, 15);
  controlLayout->setSpacing(15);

  // Removed Capture/Calculate buttons as integration is automatic now

  m_clearPointsBtn = new QPushButton("CLEAR", this);
  m_clearPointsBtn->setMinimumSize(90, 42);
  m_clearPointsBtn->setCursor(Qt::PointingHandCursor);
  m_clearPointsBtn->setStyleSheet(MedicalStyle::getSecondaryButtonStyleSheet());
  connect(m_clearPointsBtn, &QPushButton::clicked, this,
          &AccuracyTestWidget::onClearPoints);
  controlLayout->addWidget(m_clearPointsBtn);

  m_exportBtn = new QPushButton("EXPORT CSV", this);
  m_exportBtn->setMinimumSize(120, 42);
  m_exportBtn->setCursor(Qt::PointingHandCursor);
  m_exportBtn->setStyleSheet(MedicalStyle::getSecondaryButtonStyleSheet());
  connect(m_exportBtn, &QPushButton::clicked, this,
          &AccuracyTestWidget::onExportResults);
  controlLayout->addWidget(m_exportBtn);

  controlLayout->addStretch();
  mainLayout->addWidget(controlBar);

  // Results Panel
  QWidget *resultsPanel = new QWidget(this);
  resultsPanel->setStyleSheet(MedicalStyle::getPanelStyleSheet());
  QVBoxLayout *resultsLayout = new QVBoxLayout(resultsPanel);
  resultsLayout->setSpacing(15);
  resultsLayout->setContentsMargins(20, 15, 20, 15);

  QLabel *resultsTitle = new QLabel("MEASUREMENT RESULTS", this);
  resultsTitle->setStyleSheet(MedicalStyle::getSectionTitleStyleSheet());
  resultsLayout->addWidget(resultsTitle);

  m_resultsTable = new QTableWidget(0, 5, this); // 5 Columns
  m_resultsTable->setHorizontalHeaderLabels(
      {"Test #", "Angle", "Category", "3D Error (mm)", "Reproj Error (px)"});
  m_resultsTable->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);
  m_resultsTable->horizontalHeader()->setStretchLastSection(true);
  m_resultsTable->setMinimumHeight(80);
  m_resultsTable->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  m_resultsTable->setStyleSheet(
      "QTableWidget { background-color: #080808; border: 2px solid #404040; "
      "border-radius: 6px; gridline-color: #404040; color: #e8e8e8; font-size: "
      "13px; }"
      "QTableWidget::item { padding: 10px; }"
      "QTableWidget::item:selected { background-color: #1a3a3a; }"
      "QHeaderView::section { background-color: #0d0d0d; color: #888888; "
      "padding: 10px; border: none; border-bottom: 2px solid #404040; "
      "font-weight: bold; font-size: 13px; }");
  resultsLayout->addWidget(m_resultsTable, 1);

  // Average 3D Error Display
  m_rmsLabel = new QLabel("AVG 3D ERROR: --", this);
  m_rmsLabel->setFont(QFont("Consolas", 20, QFont::Bold));
  m_rmsLabel->setAlignment(Qt::AlignCenter);
  m_rmsLabel->setStyleSheet(MedicalStyle::getRmsLabelStyleSheet());
  resultsLayout->addWidget(m_rmsLabel);

  mainLayout->addWidget(resultsPanel, 3);
}

void AccuracyTestWidget::addAccuracyResult(
    const AccuracyCalculator::AccuracyResult &result) {
  m_results.append(result);
  updateResultsTable();

  // Update Average Error Label
  double avgError = calculateAverageError();
  m_rmsLabel->setText(QString("AVG 3D ERROR: %1 mm").arg(avgError, 0, 'f', 3));

  // Color coding
  QString color = MedicalStyle::SUCCESS; // Green
  if (avgError > 2.0) {
    color = MedicalStyle::ERROR;
  } else if (avgError > 1.0) {
    color = MedicalStyle::WARNING;
  }
  m_rmsLabel->setStyleSheet(
      QString("letter-spacing: 2px; font-size: 20px; border: 2px solid %1;")
          .arg(color)
          .arg("#080808")); // Using dark bg

  appendLog(QString("New result added. 3D Error: %1 mm").arg(result.error3D));
}

void AccuracyTestWidget::onClearPoints() {
  m_results.clear();
  m_resultsTable->setRowCount(0);
  m_rmsLabel->setText("AVG 3D ERROR: --");
  m_rmsLabel->setStyleSheet(MedicalStyle::getRmsLabelStyleSheet());

  appendLog("All results cleared");
}

void AccuracyTestWidget::onExportResults() {
  if (m_results.isEmpty()) {
    QMessageBox::information(this, "No Data", "No data to export.");
    return;
  }

  QString filename = QFileDialog::getSaveFileName(
      this, "Export Results",
      QString("%1/accuracy_results.csv").arg(m_workflow->studyFolder()),
      "CSV Files (*.csv)");

  if (filename.isEmpty()) {
    return;
  }

  QFile file(filename);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
    QMessageBox::critical(this, "Error", "Could not open file for writing.");
    return;
  }

  QTextStream out(&file);
  out << "Test,Angle,Category,3D_Error_mm,Reproj_Error_px\n";

  for (int i = 0; i < m_results.size(); i++) {
    const AccuracyCalculator::AccuracyResult &r = m_results[i];
    out << QString("%1,%2,%3,%4,%5\n")
               .arg(i + 1)
               .arg(QString::number(r.angle, 'f', 2))
               .arg(r.angleCategory)
               .arg(QString::number(r.error3D, 'f', 4))
               .arg(QString::number(r.reprojectionError, 'f', 4));
  }

  out << QString("\nAverage 3D Error,%1\n")
             .arg(calculateAverageError(), 0, 'f', 4);

  file.close();

  appendLog(QString("Results exported to: %1").arg(filename));
  QMessageBox::information(this, "Export Complete",
                           QString("Results exported to:\n%1").arg(filename));
}

void AccuracyTestWidget::updateResultsTable() {
  m_resultsTable->setRowCount(m_results.size());

  for (int i = 0; i < m_results.size(); i++) {
    const AccuracyCalculator::AccuracyResult &r = m_results[i];

    m_resultsTable->setItem(i, 0, new QTableWidgetItem(QString::number(i + 1)));
    m_resultsTable->setItem(
        i, 1, new QTableWidgetItem(QString::number(r.angle, 'f', 1) + "°"));
    m_resultsTable->setItem(i, 2, new QTableWidgetItem(r.angleCategory));
    m_resultsTable->setItem(
        i, 3, new QTableWidgetItem(QString::number(r.error3D, 'f', 3)));
    m_resultsTable->setItem(
        i, 4,
        new QTableWidgetItem(QString::number(r.reprojectionError, 'f', 3)));
  }
}

double AccuracyTestWidget::calculateAverageError() {
  if (m_results.isEmpty()) {
    return 0.0;
  }

  double sumError = 0.0;
  for (const AccuracyCalculator::AccuracyResult &r : m_results) {
    sumError += r.error3D;
  }

  return sumError / m_results.size();
}

void AccuracyTestWidget::appendLog(const QString &message) {
  // Show accuracy-related messages in RMS label, others via debug
  if (message.contains("Error") || message.contains("result")) {
    if (m_rmsLabel) {
      m_rmsLabel->setText(message);
    }
  }

  // Log to debug output
  qDebug() << "[AccuracyTest]" << message;
}
