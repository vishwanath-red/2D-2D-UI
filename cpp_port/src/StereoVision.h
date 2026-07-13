#ifndef STEREOVISION_H
#define STEREOVISION_H

#include <QPointF>
#include <QString>
#include <QVector>
#include <opencv2/opencv.hpp>

/**
 * Stereo Vision class for 3D triangulation from biplanar images
 */
class StereoVision {
public:
  StereoVision(const QString &image1Path, const QString &image2Path,
               const QString &projectionMatrixPath);

  // Load and process data
  bool loadImages();
  bool loadProjectionMatrices();
  bool computeFundamentalMatrix();
  bool triangulatePoints();
  bool save3DPoints(const QString &filename = "x-raypoint.txt");

  // Drawing helpers
  void drawEpiline(cv::Mat &image, const cv::Mat &F, const QPointF &point,
                   const cv::Scalar &color = cv::Scalar(0, 255, 0),
                   int thickness = 1);

  // Getters
  const cv::Mat &image1Vis() const { return m_image1Vis; }
  const cv::Mat &image2Vis() const { return m_image2Vis; }
  const cv::Mat &P1() const { return m_P1; }
  const cv::Mat &P2() const { return m_P2; }
  const cv::Mat &F() const { return m_F; }
  const cv::Mat &points3D() const { return m_points3D; }

  // Point/Line storage
  QVector<QPointF> selectedPointsImage1;
  QVector<QPointF> selectedPointsImage2;
  QVector<QPair<QPointF, QPointF>> selectedLinesImage1;
  QVector<QPair<QPointF, QPointF>> selectedLinesImage2;
  QVector<QPointF> APPoints;
  QVector<QPointF> LPPoints;

private:
  QString m_image1Path;
  QString m_image2Path;
  QString m_projectionMatrixPath;

  cv::Mat m_image1Original;
  cv::Mat m_image2Original;
  cv::Mat m_image1Vis;
  cv::Mat m_image2Vis;

  cv::Mat m_P1; // 3x4 projection matrix for image 1
  cv::Mat m_P2; // 3x4 projection matrix for image 2
  cv::Mat m_F;  // Fundamental matrix
  cv::Mat m_points3D;

  // DICOM loading helper (uses DCMTK)
  cv::Mat loadDicomImage(const QString &path);
};

#endif // STEREOVISION_H
