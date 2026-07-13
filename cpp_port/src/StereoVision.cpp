#include "StereoVision.h"
#include <QDebug>
#include <QFile>
#include <QRegularExpression>
#include <QTextStream>

// DCMTK for DICOM support
#include <dcmtk/dcmdata/dctk.h>
#include <dcmtk/dcmimgle/dcmimage.h>

StereoVision::StereoVision(const QString &image1Path, const QString &image2Path,
                           const QString &projectionMatrixPath)
    : m_image1Path(image1Path), m_image2Path(image2Path),
      m_projectionMatrixPath(projectionMatrixPath) {}

cv::Mat StereoVision::loadDicomImage(const QString &path) {
  // Use DCMTK to load DICOM image
  DicomImage *image = new DicomImage(path.toStdString().c_str());

  if (image == nullptr || image->getStatus() != EIS_Normal) {
    qWarning() << "Cannot load DICOM image:" << path;
    if (image)
      delete image;
    return cv::Mat();
  }

  // Get image dimensions
  int width = static_cast<int>(image->getWidth());
  int height = static_cast<int>(image->getHeight());
  int depth = image->getDepth(); // Bits per pixel

  qDebug() << "DICOM image loaded:" << width << "x" << height << "," << depth
           << "bits";

  // Get pixel data
  const void *pixelData = image->getOutputData(depth);
  if (pixelData == nullptr) {
    qWarning() << "Cannot get pixel data from DICOM image";
    delete image;
    return cv::Mat();
  }

  // Create OpenCV matrix based on bit depth
  cv::Mat result;
  if (depth <= 8) {
    result =
        cv::Mat(height, width, CV_8UC1, const_cast<void *>(pixelData)).clone();
  } else if (depth <= 16) {
    result =
        cv::Mat(height, width, CV_16UC1, const_cast<void *>(pixelData)).clone();
  } else {
    // For higher bit depths, normalize to 16-bit
    result =
        cv::Mat(height, width, CV_16UC1, const_cast<void *>(pixelData)).clone();
  }

  delete image;
  return result;
}

bool StereoVision::loadImages() {
  try {
    // Check if files are DICOM format
    bool isDicom1 = m_image1Path.endsWith(".dcm", Qt::CaseInsensitive);
    bool isDicom2 = m_image2Path.endsWith(".dcm", Qt::CaseInsensitive);

    if (isDicom1 || isDicom2) {
      qDebug() << "Loading DICOM images using DCMTK...";

      if (isDicom1) {
        m_image1Original = loadDicomImage(m_image1Path);
      } else {
        m_image1Original =
            cv::imread(m_image1Path.toStdString(), cv::IMREAD_UNCHANGED);
      }

      if (isDicom2) {
        m_image2Original = loadDicomImage(m_image2Path);
      } else {
        m_image2Original =
            cv::imread(m_image2Path.toStdString(), cv::IMREAD_UNCHANGED);
      }
    } else {
      // Use OpenCV for non-DICOM images
      m_image1Original =
          cv::imread(m_image1Path.toStdString(), cv::IMREAD_UNCHANGED);
      m_image2Original =
          cv::imread(m_image2Path.toStdString(), cv::IMREAD_UNCHANGED);
    }

    if (m_image1Original.empty() || m_image2Original.empty()) {
      qWarning() << "Error loading images.";
      qWarning() << "Image 1:" << m_image1Path
                 << "- empty:" << m_image1Original.empty();
      qWarning() << "Image 2:" << m_image2Path
                 << "- empty:" << m_image2Original.empty();
      return false;
    }

    qDebug() << "Image 1 size:" << m_image1Original.cols << "x"
             << m_image1Original.rows;
    qDebug() << "Image 2 size:" << m_image2Original.cols << "x"
             << m_image2Original.rows;

    // Normalize to 0-255 for display
    cv::normalize(m_image1Original, m_image1Vis, 0, 255, cv::NORM_MINMAX,
                  CV_8U);
    cv::normalize(m_image2Original, m_image2Vis, 0, 255, cv::NORM_MINMAX,
                  CV_8U);

    return true;
  } catch (const std::exception &e) {
    qWarning() << "Error loading images:" << e.what();
    return false;
  }
}

bool StereoVision::loadProjectionMatrices() {
  try {
    QFile file(m_projectionMatrixPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
      qWarning() << "Cannot open projection matrix file:"
                 << m_projectionMatrixPath;
      return false;
    }

    QTextStream in(&file);
    QString content = in.readAll().trimmed();
    file.close();

    // Parse all numbers
    QStringList parts =
        content.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);

    if (parts.size() != 24) {
      qWarning() << "Expected 24 numbers, found" << parts.size();
      return false;
    }

    // Create projection matrices
    m_P1 = cv::Mat(3, 4, CV_64F);
    m_P2 = cv::Mat(3, 4, CV_64F);

    for (int i = 0; i < 12; ++i) {
      m_P1.at<double>(i / 4, i % 4) = parts[i].toDouble();
    }
    for (int i = 0; i < 12; ++i) {
      m_P2.at<double>(i / 4, i % 4) = parts[12 + i].toDouble();
    }

    return true;
  } catch (const std::exception &e) {
    qWarning() << "Error loading projection matrices:" << e.what();
    return false;
  }
}

bool StereoVision::computeFundamentalMatrix() {
  try {
    // Get camera centers C1 and C2
    cv::Mat P1_33 = m_P1(cv::Rect(0, 0, 3, 3));
    cv::Mat P1_col4 = m_P1.col(3);
    cv::Mat C1 = -P1_33.inv() * P1_col4;

    cv::Mat P2_33 = m_P2(cv::Rect(0, 0, 3, 3));
    cv::Mat P2_col4 = m_P2.col(3);

    // Epipole e2 in second image: e2 = P2 * [C1; 1]
    cv::Mat C1_hom = cv::Mat::zeros(4, 1, CV_64F);
    C1.copyTo(C1_hom(cv::Rect(0, 0, 1, 3)));
    C1_hom.at<double>(3, 0) = 1.0;
    cv::Mat e2 = m_P2 * C1_hom;

    // Skew-symmetric matrix of e2
    cv::Mat e2_x = cv::Mat::zeros(3, 3, CV_64F);
    e2_x.at<double>(0, 1) = -e2.at<double>(2, 0);
    e2_x.at<double>(0, 2) = e2.at<double>(1, 0);
    e2_x.at<double>(1, 0) = e2.at<double>(2, 0);
    e2_x.at<double>(1, 2) = -e2.at<double>(0, 0);
    e2_x.at<double>(2, 0) = -e2.at<double>(1, 0);
    e2_x.at<double>(2, 1) = e2.at<double>(0, 0);

    // Pseudo-inverse of P1
    cv::Mat P1_pinv;
    cv::invert(m_P1, P1_pinv, cv::DECOMP_SVD);

    // Fundamental matrix F = [e2]x * P2 * P1_pinv
    m_F = e2_x * m_P2 * P1_pinv;

    return true;
  } catch (const std::exception &e) {
    qWarning() << "Error computing fundamental matrix:" << e.what();
    return false;
  }
}

bool StereoVision::triangulatePoints() {
  if (APPoints.isEmpty() || LPPoints.isEmpty()) {
    qWarning() << "No points selected for triangulation.";
    return false;
  }

  try {
    int minPoints = qMin(APPoints.size(), LPPoints.size());

    // Convert QVector<QPointF> to cv::Mat
    cv::Mat points1(2, minPoints, CV_64F);
    cv::Mat points2(2, minPoints, CV_64F);

    for (int i = 0; i < minPoints; ++i) {
      points1.at<double>(0, i) = APPoints[i].x();
      points1.at<double>(1, i) = APPoints[i].y();
      points2.at<double>(0, i) = LPPoints[i].x();
      points2.at<double>(1, i) = LPPoints[i].y();
    }

    // Triangulate
    cv::Mat points4D;
    cv::triangulatePoints(m_P1, m_P2, points1, points2, points4D);

    // Convert from homogeneous coordinates
    m_points3D = cv::Mat(minPoints, 3, CV_64F);
    for (int i = 0; i < minPoints; ++i) {
      double w = points4D.at<double>(3, i);
      if (std::abs(w) < 1e-9)
        w = 1e-9;
      m_points3D.at<double>(i, 0) = points4D.at<double>(0, i) / w;
      m_points3D.at<double>(i, 1) = points4D.at<double>(1, i) / w;
      m_points3D.at<double>(i, 2) = points4D.at<double>(2, i) / w;
    }

    return true;
  } catch (const std::exception &e) {
    qWarning() << "Error during triangulation:" << e.what();
    return false;
  }
}

bool StereoVision::save3DPoints(const QString &filename) {
  if (m_points3D.empty()) {
    qWarning() << "No 3D points to save.";
    return false;
  }

  try {
    QFile file(filename);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
      qWarning() << "Cannot open file for writing:" << filename;
      return false;
    }

    QTextStream out(&file);
    out << "X\tY\tZ\n";

    for (int i = 0; i < m_points3D.rows; ++i) {
      out << QString::number(m_points3D.at<double>(i, 0), 'f', 6) << "\t"
          << QString::number(m_points3D.at<double>(i, 1), 'f', 6) << "\t"
          << QString::number(m_points3D.at<double>(i, 2), 'f', 6) << "\n";
    }

    file.close();
    qDebug() << "3D points saved to" << filename;
    return true;
  } catch (const std::exception &e) {
    qWarning() << "Error saving 3D points:" << e.what();
    return false;
  }
}

void StereoVision::drawEpiline(cv::Mat &image, const cv::Mat &F,
                               const QPointF &point, const cv::Scalar &color,
                               int thickness) {
  if (F.empty())
    return;

  cv::Mat pt = (cv::Mat_<double>(3, 1) << point.x(), point.y(), 1.0);
  cv::Mat line = F * pt;

  double a = line.at<double>(0, 0);
  double b = line.at<double>(1, 0);
  double c = line.at<double>(2, 0);

  int h = image.rows;
  int w = image.cols;

  int x0, y0, x1, y1;
  if (std::abs(b) > 1e-6) {
    x0 = 0;
    y0 = static_cast<int>(-c / b);
    x1 = w - 1;
    y1 = static_cast<int>((-a * (w - 1) - c) / b);
  } else {
    y0 = 0;
    x0 = static_cast<int>(-c / a);
    y1 = h - 1;
    x1 = static_cast<int>((-b * (h - 1) - c) / a);
  }

  cv::line(image, cv::Point(x0, y0), cv::Point(x1, y1), color, thickness);
}
