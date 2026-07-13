#ifndef ACCURACYCALCULATOR_H
#define ACCURACYCALCULATOR_H

#include <QJsonObject>
#include <QString>
#include <opencv2/core.hpp>

/**
 * @brief AccuracyCalculator - Standalone class for stereo vision accuracy
 * calculation
 *
 * This class provides static methods to calculate the accuracy of 3D point
 * triangulation by comparing estimated positions with ground truth data from
 * optical tracking markers.
 *
 * The calculation follows these steps:
 * 1. Read marker poses from JSON file
 * 2. Extract transformation matrices
 * 3. Compute ground truth position in reference frame
 * 4. Triangulate 2D points to 3D
 * 5. Calculate 3D position error
 * 6. Calculate reprojection error
 */
class AccuracyCalculator {
public:
  /**
   * @brief Calculate accuracy by comparing triangulated point with ground truth
   *
   * @param jsonPath Path to JSON file containing marker transformation matrices
   * @param apPoint 2D point in AP (Anterior-Posterior) image
   * @param lpPoint 2D point in LP (Lateral-Posterior) image
   * @param projectionMatrixAP 3x4 projection matrix for AP camera
   * @param projectionMatrixLP 3x4 projection matrix for LP camera
   * @param outputError Output parameter for 3D position error (mm)
   * @param outputReprojError Output parameter for reprojection error (pixels)
   * @param outputTriangulatedPoint Output parameter for triangulated 3D point
   * @param outputAngle Output parameter for reference marker angle (degrees)
   * @return true if calculation succeeded, false otherwise
   */
  static bool calculateAccuracy(const QString &jsonPath,
                                const cv::Point2d &apPoint,
                                const cv::Point2d &lpPoint,
                                const cv::Mat &projectionMatrixAP,
                                const cv::Mat &projectionMatrixLP,
                                double &outputError, double &outputReprojError,
                                cv::Mat &outputTriangulatedPoint,
                                double &outputAngle, QString &errorMessage);

  /**
   * @brief Result structure for accuracy calculation
   */
  struct AccuracyResult {
    bool success;
    double error3D;            // 3D position error in mm
    double reprojectionError;  // Average reprojection error in pixels
    cv::Mat triangulatedPoint; // 3D point (3x1 matrix)
    double angle;              // Reference marker angle in degrees
    QString angleCategory;     // Angle category: "0-60°", "60-90°", ">90°"
    QString errorMessage;      // Error message if failed
  };

  /**
   * @brief Calculate accuracy with result structure (alternative interface)
   *
   * @param jsonPath Path to JSON file
   * @param apPoint 2D point in AP image
   * @param lpPoint 2D point in LP image
   * @param projectionMatrixAP 3x4 projection matrix for AP camera
   * @param projectionMatrixLP 3x4 projection matrix for LP camera
   * @return AccuracyResult structure with all results
   */
  static AccuracyResult calculateAccuracyEx(const QString &jsonPath,
                                            const cv::Point2d &apPoint,
                                            const cv::Point2d &lpPoint,
                                            const cv::Mat &projectionMatrixAP,
                                            const cv::Mat &projectionMatrixLP);

private:
  /**
   * @brief Parse 4x4 transformation matrix from JSON
   *
   * Supports both formats:
   * - 2D array: [[r11,r12,r13,tx], [r21,r22,r23,ty], ...]
   * - Flat array: [r11,r12,r13,tx,r21,r22,r23,ty,...]
   *
   * @param parent JSON object containing the matrix
   * @param key Key name for the matrix
   * @return 4x4 transformation matrix (identity if parsing fails)
   */
  static cv::Mat parseTransformationMatrix(const QJsonObject &parent,
                                           const QString &key);

  /**
   * @brief Parse marker transformation from RegisteredMarkersList
   *
   * Extracts transformation matrix from MATLAB-style JSON format with
   * point {x, y, z} and rotation {w, x, y, z} quaternion
   *
   * @param markersList JSON array of registered markers
   * @param markerName Name of the marker to find
   * @return 4x4 transformation matrix (identity if not found)
   */
  static cv::Mat parseMarkerTransform(const QJsonArray &markersList,
                                      const QString &markerName);

  /**
   * @brief Extract angle from marker in RegisteredMarkersList
   *
   * @param markersList JSON array of registered markers
   * @param markerName Name of the marker to find
   * @return Angle in degrees (0.0 if not found)
   */
  static double extractMarkerAngle(const QJsonArray &markersList,
                                   const QString &markerName);

  /**
   * @brief Triangulate 3D point from 2D correspondences
   *
   * @param pt1 2D point in first image
   * @param pt2 2D point in second image
   * @param P1 3x4 projection matrix for first camera
   * @param P2 3x4 projection matrix for second camera
   * @return 3D point (3x1 matrix)
   */
  static cv::Mat triangulatePoint(const cv::Point2d &pt1,
                                  const cv::Point2d &pt2, const cv::Mat &P1,
                                  const cv::Mat &P2);

  /**
   * @brief Calculate reprojection error for a 3D point
   *
   * @param point3D 3D point (3x1 matrix)
   * @param point2D_AP Original 2D point in AP image
   * @param point2D_LP Original 2D point in LP image
   * @param P_AP Projection matrix for AP camera
   * @param P_LP Projection matrix for LP camera
   * @return Average reprojection error in pixels
   */
  static double calculateReprojectionError(const cv::Mat &point3D,
                                           const cv::Point2d &point2D_AP,
                                           const cv::Point2d &point2D_LP,
                                           const cv::Mat &P_AP,
                                           const cv::Mat &P_LP);
};

#endif // ACCURACYCALCULATOR_H
