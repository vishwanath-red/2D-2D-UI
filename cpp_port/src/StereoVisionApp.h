#ifndef STEREOVISIONAPP_H
#define STEREOVISIONAPP_H

#include "ImageDisplayWidget.h"
#include "StereoVision.h"
#include <QMainWindow>
#include <QPushButton>
#include <QStatusBar>


/**
 * Main application window for the Stereo Vision tool
 */
class StereoVisionApp : public QMainWindow {
  Q_OBJECT

public:
  StereoVisionApp(const QString &image1Path, const QString &image2Path,
                  const QString &projectionMatrixPath,
                  QWidget *parent = nullptr);

private slots:
  void handlePointSelected(QPointF point, int imageId);
  void handleLineDrawn(QPointF start, QPointF end, int imageId);

private:
  void initUI();
  void loadDataAndSetup();
  void performTriangulation();
  QString getStyleSheet();

  StereoVision *m_stereoVision;
  ImageDisplayWidget *m_imageDisplay;
  QPushButton *m_clearButton;
  QStatusBar *m_statusBar;
};

#endif // STEREOVISIONAPP_H
