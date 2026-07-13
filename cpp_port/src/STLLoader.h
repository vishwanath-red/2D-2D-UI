#ifndef STLLOADER_H
#define STLLOADER_H

#include <QString>
#include <QVector3D>
#include <QVector>


/**
 * STL file loader for surgical tool models
 * Supports both binary and ASCII STL formats
 */
class STLLoader {
public:
  struct Triangle {
    QVector3D vertices[3];
    QVector3D normal;
  };

  STLLoader();
  ~STLLoader();

  // Load STL file (auto-detects binary vs ASCII)
  bool loadSTL(const QString &filePath);

  // Get mesh data
  QVector<QVector3D> getVertices() const { return m_vertices; }
  QVector<QVector<int>> getFaces() const { return m_faces; }
  QVector<Triangle> getTriangles() const { return m_triangles; }

  // Mesh stats
  int getVertexCount() const { return m_vertices.size(); }
  int getTriangleCount() const { return m_triangles.size(); }

  QString getLastError() const { return m_lastError; }

private:
  bool loadBinarySTL(const QString &filePath);
  bool loadASCIISTL(const QString &filePath);
  bool isBinarySTL(const QString &filePath);

  QVector<QVector3D> m_vertices;
  QVector<QVector<int>> m_faces;
  QVector<Triangle> m_triangles;
  QString m_lastError;
};

#endif // STLLOADER_H
