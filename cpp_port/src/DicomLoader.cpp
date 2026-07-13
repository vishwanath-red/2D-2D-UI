#include "DicomLoader.h"

#include <QFileInfo>

// DCMTK headers
#include <dcmtk/dcmdata/dctk.h>
#include <dcmtk/dcmimgle/dcmimage.h>

QImage DicomLoader::loadDicomImage(const QString &filePath) {
  if (!QFileInfo::exists(filePath)) {
    return QImage();
  }

  // Load DICOM file using DCMTK
  DicomImage *dcmImage = new DicomImage(filePath.toLocal8Bit().constData());

  if (dcmImage == nullptr || dcmImage->getStatus() != EIS_Normal) {
    delete dcmImage;
    return QImage();
  }

  // Get image dimensions
  int width = static_cast<int>(dcmImage->getWidth());
  int height = static_cast<int>(dcmImage->getHeight());

  if (width <= 0 || height <= 0) {
    delete dcmImage;
    return QImage();
  }

  // Set window/level for optimal display
  dcmImage->setMinMaxWindow();

  // Get 8-bit output data
  const void *pixelData = dcmImage->getOutputData(8); // 8-bit
  if (pixelData == nullptr) {
    delete dcmImage;
    return QImage();
  }

  // Create QImage from pixel data
  QImage image(static_cast<const uchar *>(pixelData), width, height,
               width, // bytes per line for grayscale
               QImage::Format_Grayscale8);

  // Make a deep copy since dcmImage will be deleted
  QImage result = image.copy();

  delete dcmImage;
  return result;
}

QImage DicomLoader::loadDicomPreview(const QString &filePath, int maxWidth,
                                     int maxHeight) {
  QImage image = loadDicomImage(filePath);

  if (image.isNull()) {
    return QImage();
  }

  // If max dimensions are 0 or negative, return original image
  if (maxWidth <= 0 || maxHeight <= 0) {
    return image;
  }

  // Scale to fit preview area while maintaining aspect ratio
  return image.scaled(maxWidth, maxHeight, Qt::KeepAspectRatio,
                      Qt::SmoothTransformation);
}

bool DicomLoader::isDicomFile(const QString &filePath) {
  if (!QFileInfo::exists(filePath)) {
    return false;
  }

  // Try to open as DICOM
  DcmFileFormat fileFormat;
  OFCondition status = fileFormat.loadFile(filePath.toLocal8Bit().constData());
  return status.good();
}
