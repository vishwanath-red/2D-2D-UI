#include "StereoVisionApp.h"
#include "XRayCaptureInterface.h"
#include "XRayGUI.h"
#include <QApplication>
#include <QCommandLineParser>

int main(int argc, char *argv[]) {
  QApplication app(argc, argv);
  app.setStyle("Fusion");
  app.setApplicationName("XRay 2D Registration");
  app.setApplicationVersion("1.0.0");

  // Parse command line arguments
  QCommandLineParser parser;
  parser.setApplicationDescription(
      "Medical X-Ray 2D-2D Registration Interface");
  parser.addHelpOption();
  parser.addVersionOption();

  // Stereo vision mode options
  QCommandLineOption stereoOption("stereo", "Launch stereo vision mode");
  parser.addOption(stereoOption);

  QCommandLineOption image1Option("image1", "Path to AP image (DICOM)", "path");
  parser.addOption(image1Option);

  QCommandLineOption image2Option("image2", "Path to LP image (DICOM)", "path");
  parser.addOption(image2Option);

  QCommandLineOption projOption("proj", "Path to projection matrix file",
                                "path");
  parser.addOption(projOption);

  parser.process(app);

  // Check if stereo vision mode is requested
  if (parser.isSet(stereoOption)) {
    QString image1 = parser.value(image1Option);
    QString image2 = parser.value(image2Option);
    QString proj = parser.value(projOption);

    if (image1.isEmpty() || image2.isEmpty() || proj.isEmpty()) {
      qWarning() << "Stereo vision mode requires --image1, --image2, and "
                    "--proj options";
      return 1;
    }

    StereoVisionApp stereoApp(image1, image2, proj);
    stereoApp.show();
    return app.exec();
  }

  // Normal mode - launch main GUI
  XRayCaptureInterface interface;
  XRayGUI gui(&interface);
  gui.show();

  return app.exec();
}
