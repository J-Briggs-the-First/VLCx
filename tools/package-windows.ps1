# Builds VLCx for Windows and gathers everything it needs into one folder and a .zip (INSTALL_WINDOWS.md):
#
#   powershell -ExecutionPolicy Bypass -File tools\package-windows.ps1 -Qt C:\Qt\6.5.3\msvc2019_64 -Vlc C:\vlc-3.0.21
#
#   -Qt   Qt for Windows, MSVC 64-bit (from the Qt online installer). Qt 6.4 or later.
#   -Vlc  VLC 3 for Windows, 64-bit, unpacked from the .7z or .zip on videolan.org (the folder that has
#         libvlc.dll, plugins\ and sdk\).
#
# Result: dist\VLCx-<version>-win64\vlcx.exe (run it from there, or copy the folder anywhere) and
#         dist\VLCx-<version>-win64.zip.
# Needs Visual Studio 2022 (or its Build Tools) with "Desktop development with C++", and CMake.
param(
    [Parameter(Mandatory = $true)][string]$Qt,
    [Parameter(Mandatory = $true)][string]$Vlc,
    [string]$Generator = "Visual Studio 17 2022"
)
$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root "build-win"
$dist = Join-Path $root "dist"

if (-not (Test-Path (Join-Path $Qt "bin\windeployqt.exe"))) { throw "No bin\windeployqt.exe in ${Qt}: pass Qt's msvc2019_64 (or msvc2022_64) folder." }
if (-not (Test-Path (Join-Path $Vlc "sdk\include\vlc\vlc.h"))) { throw "No sdk\include\vlc\vlc.h in ${Vlc}: pass the unpacked VLC 3 64-bit folder." }
if (-not (Test-Path (Join-Path $Vlc "libvlc.dll"))) { throw "No libvlc.dll in $Vlc." }

$version = (Select-String -Path (Join-Path $root "CMakeLists.txt") -Pattern '^\s*VERSION\s+([0-9.]+)').Matches[0].Groups[1].Value
$stage = Join-Path $dist "VLCx-$version-win64"

Write-Host "== Building VLCx $version (Release)"
cmake -S $root -B $build -G $Generator -A x64 "-DCMAKE_PREFIX_PATH=$Qt" "-DVLC_SDK_DIR=$(Join-Path $Vlc 'sdk')" -DVLCX_BUILD_TESTS=OFF
if ($LASTEXITCODE -ne 0) { throw "cmake configure failed" }
cmake --build $build --config Release --parallel
if ($LASTEXITCODE -ne 0) { throw "build failed" }

Write-Host "== Gathering files in $stage"
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
New-Item -ItemType Directory -Force -Path $stage | Out-Null
Copy-Item (Join-Path $build "Release\vlcx.exe") $stage

# Qt's DLLs, plugins and the QML modules the app imports.
& (Join-Path $Qt "bin\windeployqt.exe") --release --no-translations --qmldir (Join-Path $root "qml") (Join-Path $stage "vlcx.exe")
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed" }

# The VLC engine: its two DLLs and every plugin (codecs, formats, outputs).
Copy-Item (Join-Path $Vlc "libvlc.dll") $stage
Copy-Item (Join-Path $Vlc "libvlccore.dll") $stage
Copy-Item -Recurse (Join-Path $Vlc "plugins") (Join-Path $stage "plugins")

# Visualisations added later go here (and in %APPDATA%\VLCx\VLCx\visualisations).
New-Item -ItemType Directory -Force -Path (Join-Path $stage "visualisations") | Out-Null

foreach ($doc in "README.md", "INSTALL_WINDOWS.md") { Copy-Item (Join-Path $root $doc) $stage }
Copy-Item (Join-Path $root "assets\README.md") (Join-Path $stage "DESIGN-CREDITS.md")

$zip = "$stage.zip"
if (Test-Path $zip) { Remove-Item -Force $zip }
Write-Host "== Zipping"
Compress-Archive -Path $stage -DestinationPath $zip

Write-Host ""
Write-Host "Done: $stage\vlcx.exe"
Write-Host "      $zip"
