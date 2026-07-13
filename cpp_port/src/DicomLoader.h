#ifndef DICOMLOADER_H
#define DICOMLOADER_H

#include <QImage>
#include <QString>

/**
 * DicomLoader - Utility class to load DICOM images using DCMTK
 * Converts DICOM pixel data to QImage for Qt display
 */
class DicomLoader {
public:
  /**
   * Load a DICOM file and convert to QImage
   * @param filePath Path to the .dcm file
   * @return QImage ready for display, null image on failure
   */
  static QImage loadDicomImage(const QString &filePath);

  /**
   * Load and scale DICOM to fit in preview size
   * @param filePath Path to the .dcm file
   * @param maxWidth Maximum width for preview
   * @param maxHeight Maximum height for preview
   * @return Scaled QImage for preview display
   */
  static QImage loadDicomPreview(const QString &filePath, int maxWidth = 300,
                                 int maxHeight = 250);

  /**
   * Check if file is a valid DICOM file
   */
  static bool isDicomFile(const QString &filePath);
};

#endif // DICOMLOADER_H
