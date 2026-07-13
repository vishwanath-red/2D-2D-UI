#include "MATLABWorker.h"
#include <QElapsedTimer>
#include <QProcess>


MATLABWorker::MATLABWorker(const QString &matlabExe, const QString &apJson,
                           const QString &lpJson, const QString &workingDir,
                           QObject *parent)
    : QThread(parent), m_matlabExe(matlabExe), m_apJson(apJson),
      m_lpJson(lpJson), m_workingDir(workingDir) {}

void MATLABWorker::run() {
  QVariantMap results;

  try {
    // Run AP
    emit progress("  → Running AP...");

    QProcess apProcess;
    apProcess.setWorkingDirectory(m_workingDir);

    QElapsedTimer apTimer;
    apTimer.start();

    apProcess.start(m_matlabExe, QStringList() << m_apJson << "AP" << "DLL");

    // Send newline to stdin
    apProcess.write("\n");
    apProcess.closeWriteChannel();

    if (!apProcess.waitForFinished(300000)) { // 5 minute timeout
      emit error("MATLAB AP execution timed out after 5 minutes");
      return;
    }

    qint64 apTime = apTimer.elapsed();

    QString apStdout =
        QString::fromLocal8Bit(apProcess.readAllStandardOutput());
    QString apStderr = QString::fromLocal8Bit(apProcess.readAllStandardError());
    int apReturnCode = apProcess.exitCode();

    // Run LP
    emit progress("  → Running LP...");

    QProcess lpProcess;
    lpProcess.setWorkingDirectory(m_workingDir);

    QElapsedTimer lpTimer;
    lpTimer.start();

    lpProcess.start(m_matlabExe, QStringList() << m_lpJson << "LP" << "DLL");

    // Send newline to stdin
    lpProcess.write("\n");
    lpProcess.closeWriteChannel();

    if (!lpProcess.waitForFinished(300000)) {
      emit error("MATLAB LP execution timed out after 5 minutes");
      return;
    }

    qint64 lpTime = lpTimer.elapsed();

    QString lpStdout =
        QString::fromLocal8Bit(lpProcess.readAllStandardOutput());
    QString lpStderr = QString::fromLocal8Bit(lpProcess.readAllStandardError());
    int lpReturnCode = lpProcess.exitCode();

    // Store results
    results["ap_stdout"] = apStdout;
    results["ap_stderr"] = apStderr;
    results["ap_returncode"] = apReturnCode;
    results["lp_stdout"] = lpStdout;
    results["lp_stderr"] = lpStderr;
    results["lp_returncode"] = lpReturnCode;
    results["ap_time"] = apTime / 1000.0; // Convert to seconds
    results["lp_time"] = lpTime / 1000.0;

    emit finished(results);

  } catch (...) {
    emit error("MATLAB execution failed with unknown error");
  }
}
