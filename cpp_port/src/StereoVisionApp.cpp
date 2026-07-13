#include "StereoVisionApp.h"
#include <QHBoxLayout>
#include <QMessageBox>
#include <QVBoxLayout>

StereoVisionApp::StereoVisionApp(const QString &image1Path,
                                 const QString &image2Path,
                                 const QString &projectionMatrixPath,
                                 QWidget *parent)
    : QMainWindow(parent), m_stereoVision(new StereoVision(
                               image1Path, image2Path, projectionMatrixPath)) {
  setWindowTitle("Stereo Vision Triangulation");
  setMinimumSize(1200, 800);
  showMaximized();

  initUI();
  loadDataAndSetup();
  setStyleSheet(getStyleSheet());
}

QString StereoVisionApp::getStyleSheet() {
  return R"(
        QWidget { background-color: #1a1a1a; color: #e0e0e0; font-family: 'Segoe UI', 'Arial', sans-serif; font-size: 15px; }
        QPushButton { background-color: #007acc; color: white; padding: 10px 15px; border-radius: 6px; border: none; font-weight: bold; text-transform: uppercase; margin: 5px 0; }
        QPushButton:hover { background-color: #005f9a; }
        QPushButton:disabled { background-color: #333333; color: #888888; border: 1px solid #555555; }
        QGroupBox { font-weight: bold; border: 1px solid #444; border-radius: 8px; margin-top: 10px; padding: 10px; background-color: #2a2a2a; }
        QGroupBox::title { subcontrol-origin: margin; subcontrol-position: top center; padding: 0 8px; color: #a0a0a0; font-size: 15px; }
        QLabel { border: 1px solid #333; border-radius: 5px; padding: 5px; color: #c0c0c0; }
    )";
}

void StereoVisionApp::initUI() {
  QWidget *centralWidget = new QWidget(this);
  setCentralWidget(centralWidget);
  QVBoxLayout *mainLayout = new QVBoxLayout(centralWidget);

  m_imageDisplay = new ImageDisplayWidget(this);
  m_imageDisplay->setAlignment(Qt::AlignCenter);
  m_imageDisplay->setStereoVision(m_stereoVision);
  connect(m_imageDisplay, &ImageDisplayWidget::pointSelected, this,
          &StereoVisionApp::handlePointSelected);
  connect(m_imageDisplay, &ImageDisplayWidget::lineDrawn, this,
          &StereoVisionApp::handleLineDrawn);
  mainLayout->addWidget(m_imageDisplay);

  QHBoxLayout *buttonLayout = new QHBoxLayout();

  m_clearButton = new QPushButton("Clear All", this);
  connect(m_clearButton, &QPushButton::clicked, m_imageDisplay,
          &ImageDisplayWidget::clearAllPoints);
  buttonLayout->addWidget(m_clearButton);

  mainLayout->addLayout(buttonLayout);

  m_statusBar = new QStatusBar(this);
  setStatusBar(m_statusBar);
  m_statusBar->showMessage(
      "Ready. Left-click to select points, right-click to draw lines.");
}

void StereoVisionApp::loadDataAndSetup() {
  m_statusBar->showMessage("Loading images...");
  if (!m_stereoVision->loadImages()) {
    QMessageBox::critical(
        this, "Error",
        "Failed to load images. Check paths and file integrity.");
    m_statusBar->showMessage("Error loading images.");
    return;
  }

  m_statusBar->showMessage("Loading projection matrices...");
  if (!m_stereoVision->loadProjectionMatrices()) {
    QMessageBox::critical(this, "Error",
                          "Failed to load or parse projection matrix file.");
    m_statusBar->showMessage("Error loading projection matrices.");
    return;
  }

  m_statusBar->showMessage("Computing fundamental matrix...");
  if (!m_stereoVision->computeFundamentalMatrix()) {
    QMessageBox::critical(this, "Error",
                          "Failed to compute fundamental matrix.");
    m_statusBar->showMessage("Error computing fundamental matrix.");
    return;
  }

  m_imageDisplay->setImages(m_stereoVision->image1Vis(),
                            m_stereoVision->image2Vis());
  m_statusBar->showMessage("Images and matrices loaded. Left-click to select "
                           "points, right-click to draw lines.");
}

void StereoVisionApp::handlePointSelected(QPointF point, int imageId) {
  if (imageId == 1) {
    m_stereoVision->selectedPointsImage1.append(point);
    m_stereoVision->APPoints.append(point);
    m_statusBar->showMessage(
        QString("Point added to Image 1. Total AP points: %1")
            .arg(m_stereoVision->APPoints.size()));
  } else if (imageId == 2) {
    m_stereoVision->selectedPointsImage2.append(point);
    m_stereoVision->LPPoints.append(point);
    m_statusBar->showMessage(
        QString("Point added to Image 2. Total LP points: %1")
            .arg(m_stereoVision->LPPoints.size()));
  }

  // Auto-triangulate if matching points on both images
  if (!m_stereoVision->selectedPointsImage1.isEmpty() &&
      m_stereoVision->selectedPointsImage1.size() ==
          m_stereoVision->selectedPointsImage2.size()) {
    performTriangulation();
  }
}

void StereoVisionApp::handleLineDrawn(QPointF start, QPointF end, int imageId) {
  if (imageId == 1) {
    m_stereoVision->selectedLinesImage1.append({start, end});
    m_stereoVision->APPoints.append(start);
    m_stereoVision->APPoints.append(end);
    m_statusBar->showMessage(
        QString("Line added to Image 1. Total AP points: %1")
            .arg(m_stereoVision->APPoints.size()));
  } else if (imageId == 2) {
    m_stereoVision->selectedLinesImage2.append({start, end});
    m_stereoVision->LPPoints.append(start);
    m_stereoVision->LPPoints.append(end);
    m_statusBar->showMessage(
        QString("Line added to Image 2. Total LP points: %1")
            .arg(m_stereoVision->LPPoints.size()));
  }

  // Auto-triangulate if matching lines on both images
  if (!m_stereoVision->selectedLinesImage1.isEmpty() &&
      m_stereoVision->selectedLinesImage1.size() ==
          m_stereoVision->selectedLinesImage2.size()) {
    performTriangulation();
  }
}

void StereoVisionApp::performTriangulation() {
  if (m_stereoVision->APPoints.isEmpty() ||
      m_stereoVision->LPPoints.isEmpty()) {
    m_statusBar->showMessage("Triangulation failed: No points selected.");
    return;
  }

  if (m_stereoVision->APPoints.size() != m_stereoVision->LPPoints.size()) {
    m_statusBar->showMessage(
        "Warning: Point count mismatch. Using minimum available points.");
  }

  m_statusBar->showMessage("Performing triangulation...");
  if (m_stereoVision->triangulatePoints()) {
    if (m_stereoVision->save3DPoints("x-raypoint.txt")) {
      m_statusBar->showMessage(
          "Triangulation complete. 3D points saved to x-raypoint.txt");
    } else {
      m_statusBar->showMessage(
          "Triangulation complete, but failed to save points.");
    }
  } else {
    m_statusBar->showMessage("Triangulation failed.");
  }
}
