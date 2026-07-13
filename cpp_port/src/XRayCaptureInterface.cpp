#include "XRayCaptureInterface.h"
#include <QCoreApplication>
#include <QDebug>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QTextStream>

XRayCaptureInterface::XRayCaptureInterface() : m_baseOutputDir(".") {}

bool XRayCaptureInterface::checkRegistrationReady(
    const QString &folderPath) const {
  QString path = folderPath.isEmpty() ? m_outputDir : folderPath;

  bool apExists = !getJsonFile(path, "AP").isEmpty();
  bool lpExists = !getJsonFile(path, "LP").isEmpty();

  // Return true if at least one view is ready
  return apExists || lpExists;
}

QString XRayCaptureInterface::getJsonFile(const QString &folderPath,
                                          const QString &viewType) const {
  QStringList names = {QString("input%1.json").arg(viewType),
                       QString("input_%1.json").arg(viewType)};

  QDir dir(folderPath);
  for (const QString &name : names) {
    QString filePath = dir.filePath(name);
    if (QFileInfo::exists(filePath)) {
      return filePath;
    }
  }
  return QString();
}

QString XRayCaptureInterface::getExePath(const QString &version) const {
  QString appDir = QCoreApplication::applicationDirPath();
  QString parentDir = QFileInfo(appDir).absolutePath();

  // Only v2.0 (with spline) is supported
  QString exeSubPath = "2D 2D V 1.2/2d_2d.exe";

  // Try current directory first, then parent
  QStringList searchPaths = {QDir::currentPath() + "/" + exeSubPath,
                             parentDir + "/" + exeSubPath,
                             appDir + "/" + exeSubPath};

  for (const QString &path : searchPaths) {
    if (QFileInfo::exists(path)) {
      return path;
    }
  }

  return QString();
}

XRayCaptureInterface::RegistrationResult
XRayCaptureInterface::perform2DRegistration(const QString &folderPath,
                                            const QString &version) {
  RegistrationResult result;
  result.success = false;

  QString path = folderPath.isEmpty() ? m_outputDir : folderPath;
  QString exePath = getExePath(version);

  if (exePath.isEmpty()) {
    result.errorMessage =
        QString("2d_2d.exe not found for version %1").arg(version);
    return result;
  }

  QString apJson = getJsonFile(path, "AP");
  QString lpJson = getJsonFile(path, "LP");

  if (apJson.isEmpty() && lpJson.isEmpty()) {
    result.errorMessage = "No JSON files found (need AP or LP)";
    return result;
  }

  int apReturnCode = 0;
  QString apStdout, apStderr;
  
  if (!apJson.isEmpty()) {
    // Run AP registration
    QProcess apProcess;
    apProcess.setWorkingDirectory(path);
    apProcess.start(exePath, QStringList() << apJson);
    apProcess.waitForFinished(300000); // 5 minute timeout

    apStdout = QString::fromLocal8Bit(apProcess.readAllStandardOutput());
    apStderr = QString::fromLocal8Bit(apProcess.readAllStandardError());
    apReturnCode = apProcess.exitCode();

    if (apReturnCode != 0) {
      result.errorMessage = QString("AP registration failed: %1").arg(apStderr);
      return result;
    }
  }

  int lpReturnCode = 0;
  QString lpStdout, lpStderr;

  if (!lpJson.isEmpty()) {
    // Run LP registration
    QProcess lpProcess;
    lpProcess.setWorkingDirectory(path);
    lpProcess.start(exePath, QStringList() << lpJson);
    lpProcess.waitForFinished(300000);

    lpStdout = QString::fromLocal8Bit(lpProcess.readAllStandardOutput());
    lpStderr = QString::fromLocal8Bit(lpProcess.readAllStandardError());
    lpReturnCode = lpProcess.exitCode();

    if (lpReturnCode != 0) {
      result.errorMessage = QString("LP registration failed: %1").arg(lpStderr);
      return result;
    }
  }

  // Set output paths
  QDir outputDir(path);
  result.apFlipPath = outputDir.filePath("Output/AP/IP/APFlip.dcm");
  result.lpFlipPath = outputDir.filePath("Output/LP/IP/LPFlip.dcm");

  // Combine projection matrices
  QString apProjPath = outputDir.filePath("Output/AP/P_ImfAP.txt");
  QString lpProjPath = outputDir.filePath("Output/LP/P_ImfLP.txt");
  QString combinedProjPath = outputDir.filePath("Output/projection_matrix.txt");

  QFile::remove(combinedProjPath);
  QFile combinedFile(combinedProjPath);
  
  if (combinedFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
    QTextStream out(&combinedFile);
    
    if (QFileInfo::exists(apProjPath)) {
      QFile apFile(apProjPath);
      if (apFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        out << QTextStream(&apFile).readAll() << "\n";
        apFile.close();
      }
    }
    
    if (QFileInfo::exists(lpProjPath)) {
      QFile lpFile(lpProjPath);
      if (lpFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        out << QTextStream(&lpFile).readAll();
        lpFile.close();
      }
    }
    combinedFile.close();
  }

  // Store outputs
  result.exeOutputs["ap_stdout"] = apStdout;
  result.exeOutputs["ap_stderr"] = apStderr;
  result.exeOutputs["ap_returncode"] = apReturnCode;
  result.exeOutputs["lp_stdout"] = lpStdout;
  result.exeOutputs["lp_stderr"] = lpStderr;
  result.exeOutputs["lp_returncode"] = lpReturnCode;
  result.exeOutputs["version"] = version;

  result.success = true;
  return result;
}
