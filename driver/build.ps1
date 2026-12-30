# Builds MsiEcDrv.sys with the VS2026 MSVC compiler against the WDK headers
# (direct cl/link invocation, no .vcxproj needed). Does not need admin.
# Output: driver\build\MsiEcDrv.sys (+ MsiEcDrv.inf copied next to it).
#
# Prerequisites: Visual Studio with the "Windows Driver Kit" component.
# install.ps1 installs it automatically when run elevated.

$ErrorActionPreference = 'Stop'

$driverDir = $PSScriptRoot
$outDir = Join-Path $driverDir 'build'
New-Item -ItemType Directory -Force $outDir | Out-Null

# --- Locate cl.exe via vswhere ---
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path $vswhere)) { throw "vswhere.exe not found; install Visual Studio first" }
$vsPath = (& $vswhere -latest -products * -property installationPath | Select-Object -First 1)
if (-not $vsPath) { throw "Visual Studio installation not found" }
$msvcDir = Get-ChildItem (Join-Path $vsPath 'VC\Tools\MSVC') -Directory | Sort-Object Name -Descending | Select-Object -First 1
$cl = Join-Path $msvcDir.FullName 'bin\Hostx64\x64\cl.exe'
$link = Join-Path $msvcDir.FullName 'bin\Hostx64\x64\link.exe'
if (-not (Test-Path $cl)) { throw "cl.exe not found under $vsPath" }

# --- Locate the newest WDK/SDK version with kernel headers ---
# Candidates: a regular Kits install, an explicit WDK_PATH override, or the
# Microsoft.Windows.WDK.x64 NuGet package expanded by install.ps1 (the VS2026
# installer no longer ships the WindowsDriverKit component, so the NuGet
# package is the supported route there).
$candidateRoots = @()
if ($env:WDK_PATH) { $candidateRoots += $env:WDK_PATH }
$candidateRoots += (Join-Path ${env:ProgramFiles(x86)} 'Windows Kits\10')
$candidateRoots += (Join-Path $env:TEMP 'opencode\wdk\x64-26100\c')
$candidateRoots += (Join-Path $env:TEMP 'opencode\wdk\x64-28000\c')

$kitRoot = $null
$kitVer = $null
foreach ($root in $candidateRoots) {
    $found = Get-ChildItem (Join-Path $root 'Include') -Directory -ErrorAction SilentlyContinue |
        Where-Object { Test-Path (Join-Path $_.FullName 'km\ntddk.h') } |
        Sort-Object Name -Descending | Select-Object -First 1
    if ($found) { $kitRoot = $root; $kitVer = $found; break }
}
if (-not $kitVer) {
    throw "WDK not found. Run driver\install.ps1 as Administrator once; it downloads the Microsoft.Windows.WDK.x64 NuGet package."
}
$incKm     = Join-Path $kitVer.FullName 'km'
$incKmCrt  = Join-Path $incKm 'crt'
$incShared = Join-Path $kitVer.FullName 'shared'
$incUcrt   = Join-Path $kitVer.FullName 'ucrt'
$libKm     = Join-Path $kitRoot "Lib\$($kitVer.Name)\km\x64"
$sdkRoot = Join-Path $env:TEMP 'opencode\wdk\sdk-26100\c'
$sdkInclude = Join-Path $sdkRoot "Include\$($kitVer.Name)"
$sdkUcrt = Join-Path $sdkInclude 'ucrt'
$sdkShared = Join-Path $sdkInclude 'shared'
$sdkLib = Join-Path $sdkRoot "Lib\$($kitVer.Name)"

$src = Join-Path $driverDir 'MsiEcDrv.c'
$obj = Join-Path $outDir 'MsiEcDrv.obj'
$sys = Join-Path $outDir 'MsiEcDrv.sys'
# cl.exe invoked directly (no VsDevCmd environment) needs the MSVC CRT
# include/lib dirs explicitly (wdm.h includes <excpt.h> from there).
$msvcInc = Join-Path $msvcDir.FullName 'include'
$msvcLib = Join-Path $msvcDir.FullName 'lib\x64'
$scopeRoot = Join-Path $vsPath 'SDK\ScopeCppSDK\vc15'
$scopeInc = Join-Path $scopeRoot 'SDK\include\shared'
$scopeVcInc = Join-Path $scopeRoot 'VC\include'

Write-Host "Using cl:   $cl"
Write-Host "Using WDK:  $($kitVer.Name)"

& $cl /nologo /c /W3 /WX- /kernel /Zp8 /GS /GR- /EHs-c- `
    /D_AMD64_=1 /DAMD64=1 /D_WIN64=1 /D_WIN32_WINNT=0x0A00 `
    /I$incKm /I$incKmCrt /I$incShared /I$incUcrt /I$sdkShared /I$sdkUcrt /I$msvcInc /I$scopeInc /I$scopeVcInc /I$driverDir `
    /Fo$obj $src
if ($LASTEXITCODE) { throw "cl.exe failed (exit $LASTEXITCODE)" }

& $link /nologo /DRIVER /ENTRY:DriverEntry /SUBSYSTEM:NATIVE /MACHINE:X64 `
    /OUT:$sys /LIBPATH:$libKm /LIBPATH:$sdkLib\um\x64 /LIBPATH:$msvcLib $obj ntoskrnl.lib hal.lib BufferOverflowK.lib
if ($LASTEXITCODE) { throw "link.exe failed (exit $LASTEXITCODE)" }

Copy-Item (Join-Path $driverDir 'MsiEcDrv.inf') $outDir -Force
Write-Host "Built: $sys"
