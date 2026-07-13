#ifndef MATLABWORKER_H
#define MATLABWORKER_H

#include <QString>
#include <QThread>
#include <QVariantMap>


/**
 * Worker thread for running MATLAB registration without blocking UI
 */
class MATLABWorker : public QThread {
  Q_OBJECT

public:
  MATLABWorker(const QString &matlabExe, const QString &apJson,
               const QString &lpJson, const QString &workingDir,
               QObject *parent = nullptr);

signals:
  void progress(const QString &message);
  void finished(const QVariantMap &results);
  void error(const QString &errorMessage);

protected:
  void run() override;

private:
  QString m_matlabExe;
  QString m_apJson;
  QString m_lpJson;
  QString m_workingDir;
};

#endif // MATLABWORKER_H
