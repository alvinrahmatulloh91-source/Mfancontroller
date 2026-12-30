# Build MControlCenter for Windows (Qt 6.5.3 + LLVM-MinGW + CMake).
# Prerequisites: CMake, LLVM-MinGW (winget: MartinStorsjo.LLVM-MinGW.MSVCRT),
# Qt 6.5.3 MinGW under C:\Qt (override with -QtPath).
param(
    [string]$QtPath = 'C:\Qt\Qt6.5.3-MinGW\Qt6.5.3-Windows-x86_64-llvm-mingw-18.1.8-msvcrt',
    [string]$BuildDir = 'build-win'
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot

$mingw = Get-ChildItem "$env:LOCALAPPDATA\Microsoft\WinGet\Packages" -Directory |
    Where-Object Name -match 'LLVM-MinGW' | Select-Object -First 1
if (-not $mingw) { throw 'LLVM-MinGW not found. Install: winget install MartinStorsjo.LLVM-MinGW.MSVCRT' }
$mingwBin = (Get-ChildItem $mingw.FullName -Recurse -Filter 'mingw32-make.exe' | Select-Object -First 1).Directory.FullName

$env:PATH = "$mingwBin;$QtPath\bin;C:\Program Files\CMake\bin;" + $env:PATH

cmake -S $root -B (Join-Path $root $BuildDir) -G 'MinGW Makefiles' `
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=$QtPath
if ($LASTEXITCODE) { throw 'CMake configure failed' }

cmake --build (Join-Path $root $BuildDir) -j 4
if ($LASTEXITCODE) { throw 'Build failed' }

$dist = Join-Path $root 'dist'
if (Test-Path $dist) { Remove-Item $dist -Recurse -Force }
New-Item -ItemType Directory $dist | Out-Null
Copy-Item (Join-Path $root "$BuildDir\mcontrolcenter.exe") (Join-Path $dist 'MFancontroller.exe')
& (Join-Path $QtPath 'bin\windeployqt.exe') --release (Join-Path $dist 'MFancontroller.exe')
# windeployqt copies the OpenSSL TLS backend plugin but not OpenSSL itself;
# without these two DLLs startup fails with "libcrypto-3-x64.dll was not found".
foreach ($dll in 'libcrypto-3-x64.dll', 'libssl-3-x64.dll') {
    $src = Join-Path $QtPath "bin\$dll"
    if (Test-Path $src) { Copy-Item $src $dist }
}
# Include the Windows EC driver installer beside the app when the driver has
# already been built. The driver itself is intentionally not bundled into the
# executable; install.ps1 performs signing/install with explicit admin consent.
$driverDist = Join-Path $dist 'driver'
if (Test-Path (Join-Path $root 'driver\build\MsiEcDrv.sys')) {
    New-Item -ItemType Directory -Force $driverDist | Out-Null
    Copy-Item (Join-Path $root 'driver\build\MsiEcDrv.sys') $driverDist
    Copy-Item (Join-Path $root 'driver\MsiEcDrv.inf') $driverDist
    Copy-Item (Join-Path $root 'driver\install.ps1') $driverDist
    Copy-Item (Join-Path $root 'driver\build.ps1') $driverDist
    Copy-Item (Join-Path $root 'driver\MsiEcDrv.c') $driverDist
    Copy-Item (Join-Path $root 'driver\msiec_ioctl.h') $driverDist
}
Write-Host "Done: $dist\MFancontroller.exe"
