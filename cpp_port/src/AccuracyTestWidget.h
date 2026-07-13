#ifndef ACCURACYTESTWIDGET_H
#define ACCURACYTESTWIDGET_H

#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QTextEdit>
#include <QWidget>

#include "AccuracyCalculator.h"
class WorkflowManager;

/**
 * AccuracyTestWidget - Step 5: Accuracy Validation
 * Measure and validate tracking accuracy
 */
class AccuracyTestWidget : public QWidget {
  Q_OBJECT

public:
  explicit AccuracyTestWidget(WorkflowManager *workflow,
                              QWidget *parent = nullptr);

public slots:
  void addAccuracyResult(const AccuracyCalculator::AccuracyResult &result);

signals:
  void testComplete(double rmsError);

private slots:
  void onClearPoints();
  void onExportResults();

private:
  void setupUI();
  void updateResultsTable();
  double calculateAverageError();
  void appendLog(const QString &message);

  WorkflowManager *m_workflow;

  // Controls
  QPushButton *m_clearPointsBtn;
  QPushButton *m_exportBtn;

  // Results
  QTableWidget *m_resultsTable;
  QLabel *m_rmsLabel;
  QTextEdit *m_logArea;

  // Data
  QVector<AccuracyCalculator::AccuracyResult> m_results;
};

#endif // ACCURACYTESTWIDGET_H
