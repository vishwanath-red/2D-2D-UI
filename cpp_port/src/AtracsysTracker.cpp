#include "AtracsysTracker.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkRequest>
#include <QUrl>
#include <QtMath>
#include <algorithm>
#include <cmath>
#include <QFile>
#include <QTextStream>
#include <QDateTime>

static void logDebug(const QString &msg) {
  QFile file("C:/Users/vishw/Desktop/vishwa/cpp_port/build/Release/tracking_debug.log");
  if (file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
    QTextStream out(&file);
    out << QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss.zzz ") << msg << "\n";
  }
}

AtracsysTracker::AtracsysTracker(QObject *parent)
    : QObject(parent), m_networkManager(new QNetworkAccessManager(this)),
      m_timer(new QTimer(this)),
      m_trackerUrl("http://127.0.0.1:8081/GetCameraData"), m_tracking(false),
      m_currentReply(nullptr) {

  connect(m_networkManager, &QNetworkAccessManager::finished, this,
          &AtracsysTracker::handleNetworkReply);
  connect(m_timer, &QTimer::timeout, this,
          &AtracsysTracker::requestTrackerData);
}

AtracsysTracker::~AtracsysTracker() { stopTracking(); }

void AtracsysTracker::setTrackerUrl(const QString &url) { m_trackerUrl = url; }

void AtracsysTracker::startTracking(int intervalMs) {
  m_tracking = true;
  m_timer->start(intervalMs);
  requestTrackerData(); // Get first frame immediately
}

void AtracsysTracker::stopTracking() {
  m_tracking = false;
  m_timer->stop();
  if (m_currentReply) {
    m_currentReply->abort();
    m_currentReply = nullptr;
  }
}

void AtracsysTracker::requestTrackerData() {
  if (!m_tracking)
    return;

  // Don't send a new request if the previous one hasn't finished
  if (m_currentReply)
    return;

  QUrl url{m_trackerUrl};
  QNetworkRequest request{url};

  // Set a 5-second timeout so errors appear quickly when camera is unreachable
  request.setTransferTimeout(5000);

  m_currentReply = m_networkManager->get(request);
}

void AtracsysTracker::handleNetworkReply(QNetworkReply *reply) {
  // Clear the active reply pointer
  if (reply == m_currentReply) {
    m_currentReply = nullptr;
  }

  if (reply->error() != QNetworkReply::NoError) {
    if (m_tracking) {
      if (reply->error() == QNetworkReply::OperationCanceledError) {
        // This is typically a timeout from setTransferTimeout or from stopTracking().
        // We shouldn't stop tracking entirely for a single frame timeout.
        qDebug() << "Tracker request dropped/timed out:" << reply->errorString();
      } else {
        // A hard error (like connection refused) should probably still propagate,
        // but maybe we should only emit it if it happens sequentially?
        // For now, emit it so the user knows if the camera is unplugged.
        emit connectionError(reply->errorString());
      }
    }
    reply->deleteLater();
    return;
  }

  QByteArray responseData = reply->readAll();
  reply->deleteLater();

  // MATLAB extracts JSON substring from response:
  // extract_c1=strfind(tracker_data,'{');
  // extract_c2=strfind(tracker_data,'}');
  // tracker_data=tracker_data(extract_c1(1,1):extract_c2(1,end));
  QString responseStr = QString::fromUtf8(responseData);
  int firstBrace = responseStr.indexOf('{');
  int lastBrace = responseStr.lastIndexOf('}');

  if (firstBrace >= 0 && lastBrace > firstBrace) {
    responseData =
        responseStr.mid(firstBrace, lastBrace - firstBrace + 1).toUtf8();
  }

  // Store raw JSON for accuracy calculation
  m_lastJsonString = QString::fromUtf8(responseData);

  // Parse JSON response
  QJsonParseError parseError;
  QJsonDocument doc = QJsonDocument::fromJson(responseData, &parseError);
  if (!doc.isObject()) {
    emit connectionError(
        QString("Invalid JSON response: %1").arg(parseError.errorString()));
    return;
  }

  QJsonObject root = doc.object();
  QJsonArray markersList = root["RegisteredMarkersList"].toArray();

  m_currentMarkers.clear();
  QStringList markerNames;

  for (const QJsonValue &markerValue : markersList) {
    QJsonObject markerObj = markerValue.toObject();
    MarkerData marker;

    marker.markerName = markerObj["MarkerName"].toString();
    markerNames.append(marker.markerName);

    QJsonObject topObj = markerObj["Top"].toObject();
    QJsonObject pointObj = topObj["point"].toObject();
    QJsonObject rotObj = topObj["rotation"].toObject();

    marker.position =
        QVector3D(pointObj["x"].toDouble(), pointObj["y"].toDouble(),
                  pointObj["z"].toDouble());

    marker.rotation = QVector3D(rotObj["x"].toDouble(), rotObj["y"].toDouble(),
                                rotObj["z"].toDouble());
    // Negate w to match Calibration.cpp convention (-w → R_correct^T)
    // Both tracking and registration must use the same reference frame.
    marker.quaternionW = static_cast<float>(rotObj["w"].toDouble());

    // Parse angle if available, otherwise compute from quaternion
    if (topObj.contains("angle")) {
      QJsonObject angleObj = topObj["angle"].toObject();
      marker.angle = angleObj["ang"].toDouble();
      qDebug() << "Extracted angle for" << marker.markerName << ":"
               << marker.angle;
    } else {
      // Compute angle from quaternion: angle of tool axis relative to vertical
      // (Z-axis) The tool axis is assumed to be the X-axis after rotation
      // Rotate unit X-vector by the quaternion, then find angle with Z-axis
      float qw = marker.quaternionW;
      float qx = marker.rotation.x();
      float qy = marker.rotation.y();
      float qz = marker.rotation.z();

      // Rotate unit X-vector (1,0,0) by quaternion
      // Formula: v' = q * v * q^-1 (simplified for unit quaternion)
      float toolX = 1.0f - 2.0f * (qy * qy + qz * qz);
      float toolY = 2.0f * (qx * qy + qw * qz);
      float toolZ = 2.0f * (qx * qz - qw * qy);

      // Angle with vertical (Z-axis) = acos(toolZ / |tool|)
      float toolLen = std::sqrt(toolX * toolX + toolY * toolY + toolZ * toolZ);
      if (toolLen > 0.001f) {
        float cosAngle = std::abs(toolZ) / toolLen; // Use abs for angle from Z
        float angleFromVertical =
            std::acos(std::clamp(cosAngle, 0.0f, 1.0f)) * 180.0 / M_PI;
        // Invert: measure from horizontal plane instead of vertical
        marker.angle = 90.0 - angleFromVertical;
      } else {
        marker.angle = 0.0;
      }
      qDebug() << "Computed angle for" << marker.markerName
               << "from quaternion:" << marker.angle;
    }

    // Check for additional points (tool markers have point1-4)
    if (topObj.contains("point1")) {
      marker.hasPoints = true;
      QJsonObject p1 = topObj["point1"].toObject();
      QJsonObject p2 = topObj["point2"].toObject();
      QJsonObject p3 = topObj["point3"].toObject();
      QJsonObject p4 = topObj["point4"].toObject();

      marker.point1 =
          QVector3D(p1["x"].toDouble(), p1["y"].toDouble(), p1["z"].toDouble());
      marker.point2 =
          QVector3D(p2["x"].toDouble(), p2["y"].toDouble(), p2["z"].toDouble());
      marker.point3 =
          QVector3D(p3["x"].toDouble(), p3["y"].toDouble(), p3["z"].toDouble());
      marker.point4 =
          QVector3D(p4["x"].toDouble(), p4["y"].toDouble(), p4["z"].toDouble());
    }

    // Parse marker balls
    QJsonArray ballsArray = markerObj["MarkerBallsList"].toArray();
    for (const QJsonValue &ballValue : ballsArray) {
      QJsonObject ballObj = ballValue.toObject();
      MarkerBall ball;
      ball.errorStatus = ballObj["ErrorStatus"].toString();
      // Note: ball positions might be in a different format
      marker.balls.append(ball);
    }

    m_currentMarkers[marker.markerName] = marker;
  }

  emit markersDetected(markerNames);
  emit trackerDataReceived();
}

QMatrix4x4 AtracsysTracker::quaternionToMatrix(float w, float x, float y,
                                               float z) {
  QMatrix4x4 R;

  float xx = x * x;
  float xy = x * y;
  float xz = x * z;
  float xw = x * w;
  float yy = y * y;
  float yz = y * z;
  float yw = y * w;
  float zz = z * z;
  float zw = z * w;

  R(0, 0) = 1 - 2 * (yy + zz);
  R(0, 1) = 2 * (xy - zw);
  R(0, 2) = 2 * (xz + yw);
  R(0, 3) = 0;

  R(1, 0) = 2 * (xy + zw);
  R(1, 1) = 1 - 2 * (xx + zz);
  R(1, 2) = 2 * (yz - xw);
  R(1, 3) = 0;

  R(2, 0) = 2 * (xz - yw);
  R(2, 1) = 2 * (yz + xw);
  R(2, 2) = 1 - 2 * (xx + yy);
  R(2, 3) = 0;

  R(3, 0) = 0;
  R(3, 1) = 0;
  R(3, 2) = 0;
  R(3, 3) = 1;

  return R;
}

QMatrix4x4 AtracsysTracker::invertTransform(const QMatrix4x4 &T) {
  // For rigid transforms: inv([R t; 0 1]) = [R' -R't; 0 1]
  QMatrix4x4 inv;

  // Transpose rotation part
  for (int i = 0; i < 3; ++i) {
    for (int j = 0; j < 3; ++j) {
      inv(i, j) = T(j, i);
    }
  }

  // -R' * t
  QVector3D t(T(0, 3), T(1, 3), T(2, 3));
  QVector3D invT =
      -(QVector3D(inv(0, 0) * t.x() + inv(0, 1) * t.y() + inv(0, 2) * t.z(),
                  inv(1, 0) * t.x() + inv(1, 1) * t.y() + inv(1, 2) * t.z(),
                  inv(2, 0) * t.x() + inv(2, 1) * t.y() + inv(2, 2) * t.z()));

  inv(0, 3) = invT.x();
  inv(1, 3) = invT.y();
  inv(2, 3) = invT.z();
  inv(3, 0) = 0;
  inv(3, 1) = 0;
  inv(3, 2) = 0;
  inv(3, 3) = 1;

  return inv;
}

AtracsysTracker::ToolPose
AtracsysTracker::calculateToolPose(const MarkerData &tool,
                                   const MarkerData &ref) {

  ToolPose pose;
  pose.valid = false;

  logDebug(QString("--- calculateToolPose ---"));
  logDebug(QString("Tool Marker: %1 | Pos: (%2, %3, %4)").arg(tool.markerName)
           .arg(tool.position.x()).arg(tool.position.y()).arg(tool.position.z()));
  logDebug(QString("Ref Marker: %1 | Pos: (%2, %3, %4)").arg(ref.markerName)
           .arg(ref.position.x()).arg(ref.position.y()).arg(ref.position.z()));
  logDebug(QString("Ref Rot (x,y,z,w): (%1, %2, %3, %4)").arg(ref.rotation.x()).arg(ref.rotation.y()).arg(ref.rotation.z()).arg(ref.quaternionW));

  // Use -w convention to match registration pipeline (Calibration.cpp also
  // negates w), ensuring both pipelines use the same reference frame.
  QMatrix4x4 R_ref = quaternionToMatrix(ref.quaternionW,
                                        ref.rotation.x(),
                                        ref.rotation.y(),
                                        ref.rotation.z());

  // Build Rt_ref transform matrix
  QMatrix4x4 Rt_ref;
  for (int i = 0; i < 3; ++i) {
    for (int j = 0; j < 3; ++j) {
      Rt_ref(i, j) = R_ref(i, j);
    }
  }
  Rt_ref(0, 3) = ref.position.x();
  Rt_ref(1, 3) = ref.position.y();
  Rt_ref(2, 3) = ref.position.z();
  Rt_ref(3, 3) = 1;

  // MATLAB then does: Rt = inv(Rt) - this gives cam2ref transform
  Rt_ref = invertTransform(Rt_ref);

  logDebug(QString("Rt_ref row0: %1 %2 %3 %4").arg(Rt_ref(0,0)).arg(Rt_ref(0,1)).arg(Rt_ref(0,2)).arg(Rt_ref(0,3)));
  logDebug(QString("Rt_ref row1: %1 %2 %3 %4").arg(Rt_ref(1,0)).arg(Rt_ref(1,1)).arg(Rt_ref(1,2)).arg(Rt_ref(1,3)));
  logDebug(QString("Rt_ref row2: %1 %2 %3 %4").arg(Rt_ref(2,0)).arg(Rt_ref(2,1)).arg(Rt_ref(2,2)).arg(Rt_ref(2,3)));

  // Transform tooltip to reference frame
  QVector4D tooltip_hom(tool.position.x(), tool.position.y(), tool.position.z(),
                        1);
  QVector4D tooltip_ref = Rt_ref * tooltip_hom;
  tooltip_ref /= tooltip_ref.w();
  pose.tooltip = tooltip_ref.toVector3D();

  logDebug(QString("Tooltip in reference frame: (%1, %2, %3)").arg(pose.tooltip.x()).arg(pose.tooltip.y()).arg(pose.tooltip.z()));

  // If tool doesn't have point data, use simplified pose with just tooltip
  // position
  if (!tool.hasPoints) {
    // Use identity rotation - tool aligned with world axes
    pose.xtool = QVector3D(1, 0, 0);
    pose.ytool = QVector3D(0, 1, 0);
    pose.ztool = QVector3D(0, 0, 1);

    // Build transformation matrix with just translation
    QMatrix4x4 T_tool;
    T_tool.setToIdentity();
    T_tool(0, 3) = pose.tooltip.x();
    T_tool(1, 3) = pose.tooltip.y();
    T_tool(2, 3) = pose.tooltip.z();

    pose.transform = T_tool;
    pose.valid = true;
    return pose;
  }

  // Transform marker points to reference frame
  auto transformPoint = [&](const QVector3D &p) -> QVector3D {
    QVector4D ph(p.x(), p.y(), p.z(), 1);
    QVector4D pr = Rt_ref * ph;
    pr /= pr.w();
    return pr.toVector3D();
  };

  QVector3D m1 = transformPoint(tool.point3); // Note: MATLAB uses point3 as m_1
  QVector3D m2 = transformPoint(tool.point1);
  QVector3D m3 = transformPoint(tool.point2);
  QVector3D m4 = transformPoint(tool.point4);

  // Calculate tool coordinate system (matching MATLAB logic)
  QVector3D marker_centroid = (m1 + m2 + m3 + m4) / 4.0f;
  QVector3D xtool = (pose.tooltip - marker_centroid);
  xtool.normalize();

  QVector3D marker_width_vector = (m2 - m4);
  QVector3D ytool = marker_width_vector -
                    QVector3D::dotProduct(marker_width_vector, xtool) * xtool;
  ytool.normalize();

  QVector3D ztool = QVector3D::crossProduct(xtool, ytool);
  ztool.normalize();

  pose.xtool = xtool;
  pose.ytool = ytool;
  pose.ztool = ztool;

  // Store marker points for visualization (matching MATLAB m_11, m_22, m_33,
  // m_44)
  pose.m1 = m1;
  pose.m2 = m2;
  pose.m3 = m3;
  pose.m4 = m4;

  // Build transformation matrix
  // Alignment correction: The STL 'Needle_orient_y' has the mesh along the
  // Y-axis. The calculated 'xtool' vector represents the shaft (Centroid->Tip).
  // So we must map the Input Y-axis (Column 1) to the Output 'xtool' vector.
  // We map Input X-axis (Column 0) to 'ytool' (Lateral).
  // We map Input Z-axis (Column 2) to 'ztool' (Up).

  QMatrix4x4 T_tool;
  T_tool(0, 0) = ytool.x(); // Input X -> ytool
  T_tool(0, 1) = xtool.x(); // Input Y -> xtool (Shaft)
  T_tool(0, 2) = ztool.x();
  T_tool(0, 3) = pose.tooltip.x();

  T_tool(1, 0) = ytool.y();
  T_tool(1, 1) = xtool.y();
  T_tool(1, 2) = ztool.y();
  T_tool(1, 3) = pose.tooltip.y();

  T_tool(2, 0) = ytool.z();
  T_tool(2, 1) = xtool.z();
  T_tool(2, 2) = ztool.z();
  T_tool(2, 3) = pose.tooltip.z();

  T_tool(3, 0) = 0;
  T_tool(3, 1) = 0;
  T_tool(3, 2) = 0;
  T_tool(3, 3) = 1;

  pose.transform = T_tool;
  pose.valid = true;

  return pose;
}

AtracsysTracker::ToolPose
AtracsysTracker::getToolPose(const QString &toolMarkerId,
                             const QString &refMarkerId) {

  ToolPose result;
  result.valid = false;

  qDebug() << "[Tracker] getToolPose called. Tool ID:" << toolMarkerId << "Ref ID:" << refMarkerId;
  qDebug() << "[Tracker] Currently detected markers:" << m_currentMarkers.keys();

  if (!m_currentMarkers.contains(toolMarkerId) ||
      !m_currentMarkers.contains(refMarkerId)) {
    qDebug() << "[Tracker] Marker missing from detected list! Tool in list:"
             << m_currentMarkers.contains(toolMarkerId)
             << "Ref in list:" << m_currentMarkers.contains(refMarkerId);
    return result;
  }

  AtracsysTracker::ToolPose pose = calculateToolPose(m_currentMarkers[toolMarkerId],
                                                     m_currentMarkers[refMarkerId]);
  qDebug() << "[Tracker] calculateToolPose result valid:" << pose.valid
           << "tooltip pos in ref frame:" << pose.tooltip;
  return pose;
}

bool AtracsysTracker::hasMarkerData(const QString &markerId) const {
  return m_currentMarkers.contains(markerId);
}

AtracsysTracker::MarkerData
AtracsysTracker::getMarkerData(const QString &markerId) const {
  return m_currentMarkers.value(markerId);
}

QJsonObject AtracsysTracker::generateAccuracyJSON(const QString &refId,
                                                  const QString &toolId) const {
  if (m_lastJsonString.isEmpty()) {
    return QJsonObject();
  }
  QJsonObject root =
      QJsonDocument::fromJson(m_lastJsonString.toUtf8()).object();

  // Inject marker names for AccuracyCalculator
  root["ReferenceMarker"] = refId;
  root["ToolMarker"] = toolId;

  return root;
}
