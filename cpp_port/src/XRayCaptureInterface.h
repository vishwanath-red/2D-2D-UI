#ifndef XRAYCAPTUREINTERFACE_H
#define XRAYCAPTUREINTERFACE_H

#include <QDir>
#include <QFileInfo>
#include <QString>
#include <QVariantMap>


/**
 * X-Ray Registration Interface - Core registration logic
 */
class XRayCaptureInterface {
public:
  XRayCaptureInterface();

  // Check if both AP and LP captures are complete for 2D-2D registration
  bool checkRegistrationReady(const QString &folderPath = QString()) const;

  // Get JSON file path for given view type (AP or LP)
  QString getJsonFile(const QString &folderPath, const QString &viewType) const;

  // Perform 2D-2D registration with specified version
  struct RegistrationResult {
    QString apFlipPath;
    QString lpFlipPath;
    QVariantMap exeOutputs;
    bool success;
    QString errorMessage;
  };

  RegistrationResult perform2DRegistration(const QString &folderPath,
                                           const QString &version);

  // Getter/Setter for base output directory
  QString baseOutputDir() const { return m_baseOutputDir; }
  void setBaseOutputDir(const QString &dir) { m_baseOutputDir = dir; }

private:
  QString m_baseOutputDir;
  QString m_outputDir;

  // Helper to find executable path
  QString getExePath(const QString &version) const;
};

#endif // XRAYCAPTUREINTERFACE_H
