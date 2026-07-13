#ifndef ATRACSYSTRACKER_H
#define ATRACSYSTRACKER_H

#include <QMatrix4x4>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QVector3D>

/**
 * Atracsys optical tracker interface
 * Communicates with tracker via HTTP and parses marker data
 */
class AtracsysTracker : public QObject {
  Q_OBJECT

public:
  struct MarkerBall {
    QVector3D position;
    QString errorStatus;
  };

  struct MarkerData {
    QString markerName;
    QVector3D position;       // Top position
    QVector3D rotation;       // Quaternion (x, y, z)
    float quaternionW = 1.0f; // Quaternion w component
    QVector<MarkerBall> balls;
    double angle = 0.0;

    // Additional marker points (point1-4 for tool markers)
    QVector3D point1, point2, point3, point4;
    bool hasPoints = false;
  };

  struct ToolPose {
    QMatrix4x4 transform;          // 4x4 transformation matrix
    QVector3D tooltip;             // Tool tip position in reference frame
    QVector3D xtool, ytool, ztool; // Tool coordinate axes
    // Marker points in reference frame (for visualization)
    QVector3D m1, m2, m3, m4;
    bool valid = false;
  };

  explicit AtracsysTracker(QObject *parent = nullptr);
  ~AtracsysTracker();

  // Connection
  void setTrackerUrl(const QString &url);
  void startTracking(int intervalMs = 33); // ~30 FPS default
  void stopTracking();
  bool isTracking() const { return m_tracking; }

  // Data access
  ToolPose getToolPose(const QString &toolMarkerId, const QString &refMarkerId);
  bool hasMarkerData(const QString &markerId) const;
  MarkerData getMarkerData(const QString &markerId) const;
  QJsonObject generateAccuracyJSON(const QString &refId,
                                   const QString &toolId) const;

signals:
  void trackerDataReceived();
  void connectionError(QString error);
  void markersDetected(QStringList markerNames);

private slots:
  void requestTrackerData();
  void handleNetworkReply(QNetworkReply *reply);

private:
  QMatrix4x4 quaternionToMatrix(float w, float x, float y, float z);
  QMatrix4x4 invertTransform(const QMatrix4x4 &T);
  ToolPose calculateToolPose(const MarkerData &tool, const MarkerData &ref);

  QNetworkAccessManager *m_networkManager;
  QTimer *m_timer;
  QString m_trackerUrl;
  bool m_tracking;
  QNetworkReply *m_currentReply;

  QMap<QString, MarkerData> m_currentMarkers;
  QString m_lastJsonString;
};

#endif // ATRACSYSTRACKER_H
