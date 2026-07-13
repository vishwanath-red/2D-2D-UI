#include "AccuracyCalculator.h"
#include <QDebug>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <cmath>
#include <opencv2/calib3d.hpp>

bool AccuracyCalculator::calculateAccuracy(
    const QString &jsonPath, const cv::Point2d &apPoint,
    const cv::Point2d &lpPoint, const cv::Mat &projectionMatrixAP,
    const cv::Mat &projectionMatrixLP, double &outputError,
    double &outputReprojError, cv::Mat &outputTriangulatedPoint,
    double &outputAngle, QString &errorMessage) {

  qDebug() << "=== AccuracyCalculator: Starting Calculation ===";
  qDebug() << "JSON Path:" << jsonPath;
  qDebug() << "AP Point:" << apPoint.x << "," << apPoint.y;
  qDebug() << "LP Point:" << lpPoint.x << "," << lpPoint.y;

  try {
    // Step 1: Read JSON file
    qDebug() << "\n--- Step 1: Reading JSON file ---";
    QFile file(jsonPath);
    if (!file.open(QIODevice::ReadOnly)) {
      qWarning() << "[ERROR] Cannot open JSON file:" << jsonPath;
      qWarning() << "  File exists:" << QFile::exists(jsonPath);
      return false;
    }

    QByteArray data = file.readAll();
    file.close();
    qDebug() << "[OK] JSON file read successfully, size:" << data.size()
             << "bytes";

    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (!doc.isObject()) {
      qWarning() << "[ERROR] Invalid JSON content - not an object";
      return false;
    }

    QJsonObject root = doc.object();
    qDebug() << "[OK] JSON parsed successfully";
    qDebug() << "  Available keys:" << root.keys();

    // Step 2: Extract marker names (matching MATLAB format)
    qDebug() << "\n--- Step 2: Extracting marker names ---";
    QString refMarker = root["ReferenceMarker"].toString();
    QString toolMarker = root["ToolMarker"].toString();

    qDebug() << "  Reference Marker:" << refMarker;
    qDebug() << "  Tool Marker:" << toolMarker;

    if (refMarker.isEmpty() || toolMarker.isEmpty()) {
      qWarning() << "[ERROR] Marker names are empty";
      return false;
    }

    // Step 3: Parse transformation matrices
    qDebug() << "\n--- Step 3: Parsing transformation matrices ---";

    QJsonArray markersList;
    if (root.contains("RegisteredMarkersList")) {
      markersList = root["RegisteredMarkersList"].toArray();
    } else if (root.contains("CameraMarkerData")) {
      QJsonObject cameraData = root["CameraMarkerData"].toObject();
      if (cameraData.contains("RegisteredMarkersList")) {
        markersList = cameraData["RegisteredMarkersList"].toArray();
      }
    }

    if (markersList.isEmpty()) {
      qWarning() << "[ERROR] JSON does not contain RegisteredMarkersList "
                    "(checked root and CameraMarkerData)";
      return false;
    }

    qDebug() << "  Found" << markersList.size() << "markers in list";

    cv::Mat tf_ref2cam = parseMarkerTransform(markersList, refMarker);
    cv::Mat tf_tool2cam = parseMarkerTransform(markersList, toolMarker);

    // Extract angle from tool marker
    outputAngle = extractMarkerAngle(markersList, toolMarker);
    qDebug() << "  Tool marker angle:" << outputAngle << "degrees";

    if (tf_ref2cam.empty() || tf_tool2cam.empty()) {
      qWarning() << "[ERROR] Failed to parse marker transformations";
      return false;
    }

    // Step 4: Calculate ground truth tool position in reference frame
    qDebug() << "\n--- Step 4: Computing ground truth ---";
    qDebug() << "  Computing tf_cam2ref = inv(tf_ref2cam)";

    cv::Mat tf_cam2ref;
    if (!cv::invert(tf_ref2cam, tf_cam2ref)) {
      qWarning() << "[ERROR] Failed to invert tf_ref2cam matrix";
      return false;
    }
    qDebug() << "  [OK] Inverted successfully";

    // Extract tool position in camera frame (4th column)
    cv::Mat tool_pos_cam = tf_tool2cam.col(3).clone(); // 4x1
    qDebug() << "  Tool position in camera frame:"
             << tool_pos_cam.at<double>(0, 0) << ","
             << tool_pos_cam.at<double>(1, 0) << ","
             << tool_pos_cam.at<double>(2, 0);

    // Transform to reference frame: tool_ref = tf_cam2ref * tool_pos_cam
    cv::Mat tool_ref = tf_cam2ref * tool_pos_cam; // 4x1
    qDebug() << "  Tool position in reference frame (ground truth):"
             << tool_ref.at<double>(0, 0) << "," << tool_ref.at<double>(1, 0)
             << "," << tool_ref.at<double>(2, 0);

    // Step 5: Triangulate the selected point
    qDebug() << "\n--- Step 5: Triangulating selected point ---";

    cv::Mat estimated_pt = triangulatePoint(
        apPoint, lpPoint, projectionMatrixAP, projectionMatrixLP);

    qDebug() << "  Triangulated 3D point:" << estimated_pt.at<double>(0, 0)
             << "," << estimated_pt.at<double>(1, 0) << ","
             << estimated_pt.at<double>(2, 0);

    outputTriangulatedPoint = estimated_pt.clone();

    // Step 6: Calculate 3D error
    qDebug() << "\n--- Step 6: Computing 3D error ---";

    // Extract first 3 rows of ground truth (ignore homogeneous coordinate)
    cv::Mat truth_pt = tool_ref(cv::Rect(0, 0, 1, 3)); // First 3 rows

    qDebug() << "  Ground truth (first 3 coords):" << truth_pt.at<double>(0, 0)
             << "," << truth_pt.at<double>(1, 0) << ","
             << truth_pt.at<double>(2, 0);

    // Compute Euclidean distance: error = norm(estimated - truth)
    outputError = cv::norm(estimated_pt - truth_pt);
    qDebug() << "  [OK] 3D Error:" << outputError << "mm";

    // Step 7: Calculate reprojection error
    qDebug() << "\n--- Step 7: Computing reprojection error ---";

    outputReprojError = calculateReprojectionError(
        estimated_pt, apPoint, lpPoint, projectionMatrixAP, projectionMatrixLP);

    qDebug() << "  [OK] Average reprojection error:" << outputReprojError
             << "pixels";

    qDebug() << "\n=== Accuracy Calculation Complete ===";
    qDebug() << "RESULTS:";
    qDebug() << "  3D Error:" << outputError << "mm";
    qDebug() << "  Reprojection Error:" << outputReprojError << "pixels";

    return true;

  } catch (const std::exception &e) {
    qWarning() << "[EXCEPTION] Error during accuracy calculation:" << e.what();
    return false;
  } catch (...) {
    qWarning() << "[EXCEPTION] Unknown error during accuracy calculation";
    return false;
  }
}

AccuracyCalculator::AccuracyResult AccuracyCalculator::calculateAccuracyEx(
    const QString &jsonPath, const cv::Point2d &apPoint,
    const cv::Point2d &lpPoint, const cv::Mat &projectionMatrixAP,
    const cv::Mat &projectionMatrixLP) {

  AccuracyResult result;
  result.success = false;
  result.error3D = 0.0;
  result.reprojectionError = 0.0;
  result.angle = 0.0;

  result.success = calculateAccuracy(
      jsonPath, apPoint, lpPoint, projectionMatrixAP, projectionMatrixLP,
      result.error3D, result.reprojectionError, result.triangulatedPoint,
      result.angle, result.errorMessage);

  if (result.success) {
    // Categorize angle
    if (result.angle >= 0 && result.angle < 30) {
      result.angleCategory = "0-30°";
    } else if (result.angle >= 30 && result.angle < 60) {
      result.angleCategory = "30-60°";
    } else if (result.angle >= 60 && result.angle <= 90) {
      result.angleCategory = "60-90°";
    } else {
      result.angleCategory = ">90°";
    }
  } else {
    result.errorMessage = "Accuracy calculation failed. Check debug output.";
    result.angleCategory = "Unknown";
  }

  return result;
}

cv::Mat AccuracyCalculator::parseTransformationMatrix(const QJsonObject &parent,
                                                      const QString &key) {
  qDebug() << "  Parsing matrix for key:" << key;
  cv::Mat mat = cv::Mat::eye(4, 4, CV_64F); // Identity matrix as default

  if (!parent.contains(key)) {
    qWarning() << "    [WARNING] Key not found:" << key;
    return mat;
  }

  QJsonValue val = parent[key];
  if (!val.isArray()) {
    qWarning() << "    [WARNING] Value is not an array";
    return mat;
  }

  QJsonArray rows = val.toArray();
  qDebug() << "    Array size:" << rows.size();

  // Handle both 2D array [[...], [...]] and flat array [...]
  if (rows.size() == 4) { // Array of 4 arrays (4x4 matrix)
    for (int i = 0; i < 4; ++i) {
      if (!rows[i].isArray()) {
        qWarning() << "    [WARNING] Row" << i << "is not an array";
        continue;
      }
      QJsonArray cols = rows[i].toArray();
      for (int j = 0; j < 4 && j < cols.size(); ++j) {
        mat.at<double>(i, j) = cols[j].toDouble();
      }
    }
    qDebug() << "    [OK] Parsed as 4x4 array";
  } else if (rows.size() == 16) { // Flat array of 16 elements
    for (int i = 0; i < 16; ++i) {
      mat.at<double>(i / 4, i % 4) = rows[i].toDouble();
    }
    qDebug() << "    [OK] Parsed as flat array";
  } else {
    qWarning() << "    [WARNING] Unexpected array size:" << rows.size();
  }

  // Debug: print matrix
  qDebug() << "    Matrix values:";
  for (int i = 0; i < 4; ++i) {
    QString row = "      [";
    for (int j = 0; j < 4; ++j) {
      row += QString::number(mat.at<double>(i, j), 'f', 4) + " ";
    }
    row += "]";
    qDebug() << row;
  }

  return mat;
}

cv::Mat AccuracyCalculator::parseMarkerTransform(const QJsonArray &markersList,
                                                 const QString &markerName) {
  qDebug() << "  Searching for marker:" << markerName;
  cv::Mat mat = cv::Mat::eye(4, 4, CV_64F); // Identity matrix as default

  // Search for marker in RegisteredMarkersList
  for (int i = 0; i < markersList.size(); ++i) {
    QJsonObject marker = markersList[i].toObject();
    QString name = marker["MarkerName"].toString();

    if (name == markerName) {
      qDebug() << "    [OK] Found marker at index" << i;

      // Extract Top.point and Top.rotation
      if (!marker.contains("Top")) {
        qWarning() << "    [WARNING] Marker does not contain 'Top' field";
        return mat;
      }

      QJsonObject top = marker["Top"].toObject();

      // Parse point {x, y, z}
      if (!top.contains("point") || !top.contains("rotation")) {
        qWarning() << "    [WARNING] Top does not contain point or rotation";
        return mat;
      }

      QJsonObject point = top["point"].toObject();
      QJsonObject rotation = top["rotation"].toObject();

      double tx = point["x"].toDouble();
      double ty = point["y"].toDouble();
      double tz = point["z"].toDouble();

      qDebug() << "    Translation:" << tx << "," << ty << "," << tz;

      // Parse quaternion {w, x, y, z}
      // MATLAB uses [-w, x, y, z] format, so we need to negate w
      double qw = rotation["w"].toDouble();
      double qx = rotation["x"].toDouble();
      double qy = rotation["y"].toDouble();
      double qz = rotation["z"].toDouble();

      qDebug() << "    Quaternion (negated w):" << qw << "," << qx << "," << qy
               << "," << qz;

      // Convert quaternion to rotation matrix
      // R = [1-2(qy²+qz²)   2(qxqy-qwqz)   2(qxqz+qwqy)  ]
      //     [2(qxqy+qwqz)   1-2(qx²+qz²)   2(qyqz-qwqx)  ]
      //     [2(qxqz-qwqy)   2(qyqz+qwqx)   1-2(qx²+qy²)  ]

      double qx2 = qx * qx;
      double qy2 = qy * qy;
      double qz2 = qz * qz;
      double qxqy = qx * qy;
      double qxqz = qx * qz;
      double qyqz = qy * qz;
      double qwqx = qw * qx;
      double qwqy = qw * qy;
      double qwqz = qw * qz;

      mat.at<double>(0, 0) = 1.0 - 2.0 * (qy2 + qz2);
      mat.at<double>(0, 1) = 2.0 * (qxqy - qwqz);
      mat.at<double>(0, 2) = 2.0 * (qxqz + qwqy);
      mat.at<double>(0, 3) = tx;

      mat.at<double>(1, 0) = 2.0 * (qxqy + qwqz);
      mat.at<double>(1, 1) = 1.0 - 2.0 * (qx2 + qz2);
      mat.at<double>(1, 2) = 2.0 * (qyqz - qwqx);
      mat.at<double>(1, 3) = ty;

      mat.at<double>(2, 0) = 2.0 * (qxqz - qwqy);
      mat.at<double>(2, 1) = 2.0 * (qyqz + qwqx);
      mat.at<double>(2, 2) = 1.0 - 2.0 * (qx2 + qy2);
      mat.at<double>(2, 3) = tz;

      mat.at<double>(3, 0) = 0.0;
      mat.at<double>(3, 1) = 0.0;
      mat.at<double>(3, 2) = 0.0;
      mat.at<double>(3, 3) = 1.0;

      // Debug: print matrix
      qDebug() << "    Transformation matrix:";
      for (int row = 0; row < 4; ++row) {
        QString rowStr = "      [";
        for (int col = 0; col < 4; ++col) {
          rowStr += QString::number(mat.at<double>(row, col), 'f', 4) + " ";
        }
        rowStr += "]";
        qDebug() << rowStr;
      }

      return mat;
    }
  }

  qWarning() << "    [WARNING] Marker not found:" << markerName;
  return mat;
}

double AccuracyCalculator::extractMarkerAngle(const QJsonArray &markersList,
                                              const QString &markerName) {
  qDebug() << "  Extracting angle for marker:" << markerName;
  qDebug() << "  Total markers in list:" << markersList.size();

  // Search for marker in RegisteredMarkersList
  for (int i = 0; i < markersList.size(); ++i) {
    QJsonObject marker = markersList[i].toObject();
    QString name = marker["MarkerName"].toString();

    qDebug() << "    Checking marker" << i << ":" << name;

    if (name == markerName) {
      qDebug() << "    [OK] Found marker at index" << i;

      // Extract Top.angle.ang
      if (!marker.contains("Top")) {
        qWarning() << "    [WARNING] Marker does not contain 'Top' field";
        return 0.0;
      }

      QJsonObject top = marker["Top"].toObject();

      if (top.contains("angle")) {
        QJsonObject angleObj = top["angle"].toObject();

        if (angleObj.contains("ang")) {
          double angle = angleObj["ang"].toDouble();
          qDebug() << "    Angle from JSON:" << angle << "degrees";
          return angle;
        }
      }

      // Fallback: Compute angle from quaternion rotation
      qDebug() << "    'angle' field missing, computing from quaternion...";

      if (!top.contains("rotation")) {
        qWarning() << "    [WARNING] No rotation data available";
        return 0.0;
      }

      QJsonObject rotObj = top["rotation"].toObject();
      double qw = -rotObj["w"].toDouble();
      double qx = rotObj["x"].toDouble();
      double qy = rotObj["y"].toDouble();
      double qz = rotObj["z"].toDouble();

      // Rotate unit X-vector (1,0,0) by quaternion to get tool axis
      // Formula: v' = q * v * q^-1 (simplified for unit quaternion)
      double toolX = 1.0 - 2.0 * (qy * qy + qz * qz);
      double toolY = 2.0 * (qx * qy + qw * qz);
      double toolZ = 2.0 * (qx * qz - qw * qy);

      // Angle with vertical (Z-axis) = acos(|toolZ| / |tool|)
      double toolLen = std::sqrt(toolX * toolX + toolY * toolY + toolZ * toolZ);
      if (toolLen > 0.001) {
        double cosAngle = std::abs(toolZ) / toolLen;
        double angleFromVertical =
            std::acos(std::min(1.0, std::max(0.0, cosAngle))) * 180.0 / M_PI;
        // Invert: measure from horizontal plane instead of vertical
        double angle = 90.0 - angleFromVertical;
        qDebug() << "    Computed angle from quaternion:" << angle << "degrees";
        return angle;
      }

      return 0.0;
    }
  }

  qWarning() << "    [WARNING] Marker not found:" << markerName;
  return 0.0;
}

cv::Mat AccuracyCalculator::triangulatePoint(const cv::Point2d &pt1,
                                             const cv::Point2d &pt2,
                                             const cv::Mat &P1,
                                             const cv::Mat &P2) {
  // Convert to OpenCV format (2x1 matrices)
  cv::Mat point1 = (cv::Mat_<double>(2, 1) << pt1.x, pt1.y);
  cv::Mat point2 = (cv::Mat_<double>(2, 1) << pt2.x, pt2.y);

  // Triangulate
  cv::Mat pt4D;
  cv::triangulatePoints(P1, P2, point1, point2, pt4D);

  qDebug() << "  [OK] Triangulation complete";
  qDebug() << "  Homogeneous coordinates:" << pt4D.at<double>(0, 0) << ","
           << pt4D.at<double>(1, 0) << "," << pt4D.at<double>(2, 0) << ","
           << pt4D.at<double>(3, 0);

  // Convert from homogeneous to 3D
  double w = pt4D.at<double>(3, 0);
  if (std::abs(w) < 1e-9) {
    qWarning() << "[WARNING] W coordinate very small:" << w << ", using 1e-9";
    w = 1e-9;
  }

  cv::Mat result = (cv::Mat_<double>(3, 1) << pt4D.at<double>(0, 0) / w,
                    pt4D.at<double>(1, 0) / w, pt4D.at<double>(2, 0) / w);

  return result;
}

double AccuracyCalculator::calculateReprojectionError(
    const cv::Mat &point3D, const cv::Point2d &point2D_AP,
    const cv::Point2d &point2D_LP, const cv::Mat &P_AP, const cv::Mat &P_LP) {

  // Project 3D point back to both images
  cv::Mat pt3D_hom = (cv::Mat_<double>(4, 1) << point3D.at<double>(0, 0),
                      point3D.at<double>(1, 0), point3D.at<double>(2, 0), 1.0);

  cv::Mat proj_AP = P_AP * pt3D_hom; // 3x1
  cv::Mat proj_LP = P_LP * pt3D_hom; // 3x1

  // Convert to pixel coordinates
  double reproj_ap_x = proj_AP.at<double>(0, 0) / proj_AP.at<double>(2, 0);
  double reproj_ap_y = proj_AP.at<double>(1, 0) / proj_AP.at<double>(2, 0);
  double reproj_lp_x = proj_LP.at<double>(0, 0) / proj_LP.at<double>(2, 0);
  double reproj_lp_y = proj_LP.at<double>(1, 0) / proj_LP.at<double>(2, 0);

  qDebug() << "  Reprojected AP:" << reproj_ap_x << "," << reproj_ap_y;
  qDebug() << "  Original AP:   " << point2D_AP.x << "," << point2D_AP.y;
  qDebug() << "  Reprojected LP:" << reproj_lp_x << "," << reproj_lp_y;
  qDebug() << "  Original LP:   " << point2D_LP.x << "," << point2D_LP.y;

  // Compute reprojection errors
  double error_ap = std::sqrt(std::pow(reproj_ap_x - point2D_AP.x, 2) +
                              std::pow(reproj_ap_y - point2D_AP.y, 2));
  double error_lp = std::sqrt(std::pow(reproj_lp_x - point2D_LP.x, 2) +
                              std::pow(reproj_lp_y - point2D_LP.y, 2));

  qDebug() << "  AP reprojection error:" << error_ap << "pixels";
  qDebug() << "  LP reprojection error:" << error_lp << "pixels";

  // Average reprojection error
  return (error_ap + error_lp) / 2.0;
}
