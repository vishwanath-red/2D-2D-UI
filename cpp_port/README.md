# Medical X-Ray 2D-2D Registration Interface (C++ Qt6)

Cross-platform C++ Qt6 application for medical X-ray image registration and stereo vision triangulation.

## Quick Start (Windows)

Download `XRay2DRegistration_Windows_Portable.zip`, extract, and run `XRay2DRegistration.exe`.

---

## Features

- ✅ 2D-2D X-ray registration (C++ v1.0, v2.0, MATLAB)
- ✅ Compare All methods with metrics table
- ✅ Stereo vision 3D triangulation
- ✅ Native DICOM support via DCMTK
- ✅ Dark theme UI

---

## Build From Source

### Dependencies

| Library | Install via vcpkg |
|---------|-------------------|
| Qt6 | `vcpkg install qt6-base` |
| OpenCV | `vcpkg install opencv4` |
| DCMTK | `vcpkg install dcmtk` |

### Build Commands

**Windows:**
```powershell
mkdir build && cd build
cmake .. -DCMAKE_TOOLCHAIN_FILE="C:/vcpkg/scripts/buildsystems/vcpkg.cmake" -DCMAKE_BUILD_TYPE=Release
cmake --build . --config Release
windeployqt Release\XRay2DRegistration.exe
```

**Linux/macOS:**
```bash
mkdir build && cd build
cmake .. -DCMAKE_TOOLCHAIN_FILE="~/vcpkg/scripts/buildsystems/vcpkg.cmake" -DCMAKE_BUILD_TYPE=Release
cmake --build .
```

---

## Usage

### Main GUI
```bash
./XRay2DRegistration
```

### Stereo Vision Mode
```bash
./XRay2DRegistration --stereo --image1 "AP.dcm" --image2 "LP.dcm" --proj "projection_matrix.txt"
```

---

## Project Structure

```
src/
├── main.cpp                     # Entry point
├── MedicalStyle.h               # Dark theme
├── XRayGUI.h/.cpp               # Main window
├── XRayCaptureInterface.h/.cpp  # Registration logic
├── MATLABWorker.h/.cpp          # Background MATLAB
├── StereoVision.h/.cpp          # DICOM + triangulation
├── StereoVisionApp.h/.cpp       # Stereo vision window
├── ImageDisplayWidget.h/.cpp    # Interactive display
└── AspectRatioLabel.h/.cpp      # Scaled images
```
