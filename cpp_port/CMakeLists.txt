cmake_minimum_required(VERSION 3.16)

# Use vcpkg for package management (set before project())
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE "C:/Users/vishw/Desktop/vishwa/vcpkg/vcpkg/scripts/buildsystems/vcpkg.cmake"
        CACHE STRING "Vcpkg toolchain file")
endif()

project(XRay2DRegistration VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network)
find_package(OpenCV REQUIRED)
find_package(DCMTK CONFIG REQUIRED)

# --- NativeUtils Library (Independent of Qt) ---
# Depends ONLY on Windows SDK headers/libraries
add_library(NativeUtils STATIC src/NativeUtils.cpp src/NativeUtils.h)
# REMOVED: target_link_libraries(NativeUtils PRIVATE Qt6::Core)
target_include_directories(NativeUtils PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

if(WIN32)
    target_link_libraries(NativeUtils PRIVATE ole32 shell32)
endif()

# --- Main Application ---
set(SOURCES
    src/main.cpp
    src/AspectRatioLabel.cpp
    src/XRayCaptureInterface.cpp
    src/MATLABWorker.cpp
    src/XRayGUI.cpp
    src/StereoVision.cpp
    src/ImageDisplayWidget.cpp
    src/StereoVisionApp.cpp
    src/STLLoader.cpp
    src/AtracsysTracker.cpp
    src/TrackingOverlay.cpp
    # Workflow modules
    src/WorkflowManager.cpp
    src/PatientDataWidget.cpp
    src/CaptureWidget.cpp
    src/RegistrationWidget.cpp
    src/TrackingWidget.cpp
    src/AccuracyTestWidget.cpp
    src/DicomLoader.cpp
    src/AccuracyCalculator.cpp
    # NativeUtils linked as library
)

set(HEADERS
    src/MedicalStyle.h
    src/AspectRatioLabel.h
    src/XRayCaptureInterface.h
    src/MATLABWorker.h
    src/XRayGUI.h
    src/StereoVision.h
    src/ImageDisplayWidget.h
    src/StereoVisionApp.h
    src/STLLoader.h
    src/AtracsysTracker.h
    src/TrackingOverlay.h
    # Workflow modules
    src/WorkflowManager.h
    src/PatientDataWidget.h
    src/CaptureWidget.h
    src/RegistrationWidget.h
    src/TrackingWidget.h
    src/AccuracyTestWidget.h
    src/AccuracyCalculator.h
)

add_executable(${PROJECT_NAME} ${SOURCES} ${HEADERS})

target_link_libraries(${PROJECT_NAME} PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
    ${OpenCV_LIBS}
    DCMTK::dcmimgle
    DCMTK::dcmdata
    DCMTK::ofstd
    NativeUtils
)

# Windows SDK system libraries required by Qt6 rendering backend (Direct3D/DXGI)
if(WIN32)
    target_link_libraries(${PROJECT_NAME} PRIVATE
        d3d11
        dxgi
        dxguid
        d3dcompiler
        dwmapi
        imm32
        winmm
        wtsapi32
    )
endif()

# Explicitly add Windows SDK lib directory so MSVC can find d3d11.lib etc.
# Using target_link_options ensures the /LIBPATH is injected into the link command directly.
if(WIN32 AND MSVC)
    set(WIN_SDK_LIB_DIR "C:/Program Files (x86)/Windows Kits/10/Lib/10.0.26100.0/um/x64")
    if(EXISTS "${WIN_SDK_LIB_DIR}")
        target_link_options(${PROJECT_NAME} PRIVATE
            "/LIBPATH:${WIN_SDK_LIB_DIR}"
        )
    endif()
endif()

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${OpenCV_INCLUDE_DIRS}
)

if(WIN32)
    set_target_properties(${PROJECT_NAME} PROPERTIES
        WIN32_EXECUTABLE TRUE
    )

    # Auto-run windeployqt after build to copy Qt DLLs
    find_program(WINDEPLOYQT_EXECUTABLE windeployqt HINTS "${_qt_bin_dir}")
    if(WINDEPLOYQT_EXECUTABLE)
        add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
            COMMAND "${WINDEPLOYQT_EXECUTABLE}"
                    --no-translations
                    --no-compiler-runtime
                    "$<TARGET_FILE:${PROJECT_NAME}>"
            COMMENT "Running windeployqt to copy Qt DLLs..."
        )
    endif()
endif()

# --- Test Executable ---
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/test_file_dialog.cpp")
    add_executable(test_file_dialog src/test_file_dialog.cpp)
    if(WIN32)
        target_link_libraries(test_file_dialog PRIVATE ole32 shell32)
    endif()
endif()

# --- Copy STL file ---
# Copy "Passive Blunt Probe_Needle_orient_y.stl" from parent directory to build directory
# We assume the STL is at the root of the "test" folder
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../Passive Blunt Probe_Needle_orient_y.stl")
    file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/../Passive Blunt Probe_Needle_orient_y.stl"
         DESTINATION "${CMAKE_BINARY_DIR}/Release")
    file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/../Passive Blunt Probe_Needle_orient_y.stl"
         DESTINATION "${CMAKE_BINARY_DIR}/Debug")
endif()

# --- Copy External Registration Executables ---
# 2d_2d v2.0 C++ registration (only version supported)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/2d_2d-2.0.0-win64")
    file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/2d_2d-2.0.0-win64"
         DESTINATION "${CMAKE_BINARY_DIR}/Release")
    file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/2d_2d-2.0.0-win64"
         DESTINATION "${CMAKE_BINARY_DIR}/Debug")
endif()
