# =============================================================================
# Create Portable Windows Package for XRay2DRegistration
# Run this script from: C:\Users\vishw\OneDrive\Desktop\cpp_port
# =============================================================================

# Configuration - Update these paths as needed
$projectDir = "C:\Users\vishw\OneDrive\Desktop\cpp_port"
$vcpkgBin = "C:\Users\vishw\vcpkg\installed\x64-windows\bin"
$opencvBin = "C:\opencv\build\x64\vc16\bin"
$windeployqt = "C:\Users\vishw\vcpkg\installed\x64-windows\tools\Qt6\bin\windeployqt.exe"
$releaseDir = "$projectDir\build\Release"
$outputZip = "C:\Users\vishw\OneDrive\Desktop\XRay2DRegistration_Windows_Portable.zip"

Write-Host "=== Creating Portable Windows Package ===" -ForegroundColor Cyan

# Step 1: Build the project (optional - skip if already built)
Write-Host "`n[1/6] Building project..." -ForegroundColor Yellow
cd "$projectDir\build"
cmake --build . --config Release

# Step 2: Run windeployqt to copy Qt dependencies
Write-Host "`n[2/6] Running windeployqt..." -ForegroundColor Yellow
& $windeployqt "$releaseDir\XRay2DRegistration.exe"

# Step 3: Copy vcpkg DLLs (Qt, DCMTK, etc.)
Write-Host "`n[3/6] Copying vcpkg DLLs..." -ForegroundColor Yellow
Copy-Item "$vcpkgBin\*.dll" $releaseDir -Force -ErrorAction SilentlyContinue
Write-Host "  Copied $(( Get-ChildItem "$releaseDir\*.dll" ).Count) DLLs"

# Step 4: Copy OpenCV DLLs
Write-Host "`n[4/6] Copying OpenCV DLLs..." -ForegroundColor Yellow
if (Test-Path $opencvBin) {
    Copy-Item "$opencvBin\*.dll" $releaseDir -Force -ErrorAction SilentlyContinue
    Write-Host "  Copied OpenCV DLLs"
}
else {
    Write-Host "  OpenCV bin not found at $opencvBin" -ForegroundColor Red
}

# Step 5: Copy registration executables
Write-Host "`n[5/6] Copying registration executables..." -ForegroundColor Yellow

# 2d_2d v2.0
if (Test-Path "$projectDir\2d_2d-2.0.0-win64") {
    Copy-Item "$projectDir\2d_2d-2.0.0-win64" "$releaseDir\2d_2d-2.0.0-win64" -Recurse -Force
    Write-Host "  Copied 2d_2d-2.0.0-win64 (C++ v2.0)"
}

# Copy README
Copy-Item "$projectDir\README.md" "$releaseDir\README.md" -Force -ErrorAction SilentlyContinue

# Step 6: Create ZIP archive
Write-Host "`n[6/6] Creating ZIP archive..." -ForegroundColor Yellow
if (Test-Path $outputZip) { Remove-Item $outputZip -Force }
Compress-Archive -Path "$releaseDir\*" -DestinationPath $outputZip -Force

# Summary
Write-Host "`n=== Package Created Successfully ===" -ForegroundColor Green
$zipInfo = Get-Item $outputZip
Write-Host "File: $outputZip"
Write-Host "Size: $([math]::Round($zipInfo.Length/1MB, 1)) MB"
Write-Host "`nContents:"
Write-Host "  - XRay2DRegistration.exe (main GUI)"
Write-Host "  - $(( Get-ChildItem "$releaseDir\*.dll" ).Count) DLLs"
Write-Host "  - 2d_2d-2.0.0-win64/ (C++ v2.0)"
Write-Host "  - platforms/ (Qt plugins)"
Write-Host "  - README.md"
