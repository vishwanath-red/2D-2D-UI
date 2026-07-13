#include "STLLoader.h"
#include <QDataStream>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QTextStream>
#include <QVector3D>
#include <QDebug>


STLLoader::STLLoader() {}

STLLoader::~STLLoader() {}

bool STLLoader::loadSTL(const QString &filePath) {
  m_vertices.clear();
  m_faces.clear();
  m_triangles.clear();
  m_lastError.clear();

  QFile file(filePath);
  if (!file.exists()) {
    m_lastError = "File does not exist: " + filePath;
    return false;
  }

  bool binary = isBinarySTL(filePath);
  qDebug() << "STLLoader: detected" << (binary ? "BINARY" : "ASCII") << "format for" << filePath;

  bool ok = binary ? loadBinarySTL(filePath) : loadASCIISTL(filePath);

  // Fallback: if detection was wrong and we got 0 triangles, try the other format
  if (ok && m_triangles.isEmpty()) {
    qDebug() << "STLLoader: 0 triangles with" << (binary ? "binary" : "ASCII")
             << "parser, retrying with" << (binary ? "ASCII" : "binary");
    m_vertices.clear();
    m_faces.clear();
    m_triangles.clear();
    ok = binary ? loadASCIISTL(filePath) : loadBinarySTL(filePath);
  }

  qDebug() << "STLLoader: loaded" << m_triangles.size() << "triangles," << m_vertices.size() << "vertices";
  return ok && !m_triangles.isEmpty();
}

bool STLLoader::isBinarySTL(const QString &filePath) {
  QFile file(filePath);
  if (!file.open(QIODevice::ReadOnly))
    return false;

  qint64 fileSize = file.size();

  // Binary STL format: exactly 80 (header) + 4 (triangle count) + 50*N bytes.
  // Read the 4-byte triangle count at offset 80 and verify the size matches.
  if (fileSize >= 84) {
    file.seek(80);
    QByteArray countBytes = file.read(4);
    if (countBytes.size() == 4) {
      quint32 n = (quint8)countBytes[0]
                | ((quint8)countBytes[1] << 8)
                | ((quint8)countBytes[2] << 16)
                | ((quint8)countBytes[3] << 24);

      qint64 expectedBinarySize = 84LL + (qint64)n * 50LL;
      if (n > 0 && fileSize == expectedBinarySize) {
        file.close();
        return true;   // Size matches binary STL exactly
      }
    }
  }

  // Fall back to header text check: ASCII STL always begins with "solid"
  file.seek(0);
  QByteArray header = file.read(256);
  file.close();
  return !header.trimmed().startsWith("solid");
}

bool STLLoader::loadBinarySTL(const QString &filePath) {
  QFile file(filePath);
  if (!file.open(QIODevice::ReadOnly)) {
    m_lastError = "Cannot open file: " + filePath;
    return false;
  }

  QDataStream in(&file);
  in.setByteOrder(QDataStream::LittleEndian);
  in.setFloatingPointPrecision(QDataStream::SinglePrecision);

  // Skip 80-byte header
  file.seek(80);

  // Read number of triangles
  quint32 numTriangles;
  in >> numTriangles;

  if (numTriangles == 0 || numTriangles > 10000000u) {
    m_lastError = "Invalid triangle count in binary STL: " + QString::number(numTriangles);
    file.close();
    return false;
  }

  m_triangles.reserve(numTriangles);

  // Track unique vertices and build face connectivity
  QMap<QString, int> vertexMap;
  int vertexIndex = 0;

  for (quint32 i = 0; i < numTriangles; ++i) {
    Triangle tri;

    // Read normal (3 floats)
    float nx, ny, nz;
    in >> nx >> ny >> nz;
    tri.normal = QVector3D(nx, ny, nz);

    // Read 3 vertices (9 floats total)
    QVector<int> faceIndices;
    for (int v = 0; v < 3; ++v) {
      float x, y, z;
      in >> x >> y >> z;
      tri.vertices[v] = QVector3D(x, y, z);

      // Create unique key for vertex
      QString key = QString("%1,%2,%3").arg(x).arg(y).arg(z);

      if (!vertexMap.contains(key)) {
        vertexMap[key] = vertexIndex++;
        m_vertices.append(QVector3D(x, y, z));
      }
      faceIndices.append(vertexMap[key]);
    }

    m_faces.append(faceIndices);
    m_triangles.append(tri);

    // Skip attribute byte count (2 bytes)
    quint16 attrByteCount;
    in >> attrByteCount;
  }

  file.close();
  return true;
}

bool STLLoader::loadASCIISTL(const QString &filePath) {
  QFile file(filePath);
  if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
    m_lastError = "Cannot open file: " + filePath;
    return false;
  }

  QTextStream in(&file);
  QMap<QString, int> vertexMap;
  int vertexIndex = 0;

  Triangle currentTri;
  int vertexCount = 0;
  QVector<int> faceIndices;

  while (!in.atEnd()) {
    QString line = in.readLine().trimmed();

    if (line.startsWith("facet normal")) {
      // Parse normal
      QStringList parts = line.split(" ", Qt::SkipEmptyParts);
      if (parts.size() >= 4) {
        currentTri.normal = QVector3D(parts[2].toFloat(), parts[3].toFloat(),
                                      parts[4].toFloat());
      }
      vertexCount = 0;
      faceIndices.clear();
    } else if (line.startsWith("vertex")) {
      // Parse vertex
      QStringList parts = line.split(" ", Qt::SkipEmptyParts);
      if (parts.size() >= 4) {
        float x = parts[1].toFloat();
        float y = parts[2].toFloat();
        float z = parts[3].toFloat();

        currentTri.vertices[vertexCount] = QVector3D(x, y, z);

        // Create unique key
        QString key = QString("%1,%2,%3").arg(x).arg(y).arg(z);

        if (!vertexMap.contains(key)) {
          vertexMap[key] = vertexIndex++;
          m_vertices.append(QVector3D(x, y, z));
        }
        faceIndices.append(vertexMap[key]);

        vertexCount++;
      }
    } else if (line.startsWith("endfacet")) {
      // Complete triangle
      m_triangles.append(currentTri);
      m_faces.append(faceIndices);
    }
  }

  file.close();
  return true;
}

