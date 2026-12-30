# Installs the MsiEcDrv kernel driver (test-signed) so MControlCenter can
# talk to the MSI Embedded Controller on Windows.
#
# Run this script from an ELEVATED (Administrator) PowerShell:
#   powershell -ExecutionPolicy Bypass -File .\driver\install.ps1
# It relaunches itself elevated if needed (approve the UAC prompt).
#
# What it does:
#   1. Installs the Visual Studio "Windows Driver Kit" component if missing.
#   2. Builds MsiEcDrv.sys (driver\build.ps1).
#   3. Creates a local test code-signing certificate, trusts it machine-wide,
#      signs the driver + INF catalog with it.
#   4. Enables test-signing mode (needs Secure Boot OFF; on this machine it
#      already is) — a reboot is required the first time.
#   5. Installs the driver (pnputil) and starts the MsiEcDrv service.
#
# Afterwards run MFancontroller.exe. Run it elevated when changing EC
# settings (cooler boost, modes, thresholds, backlight, fan curves).
#
# WARNING: test-signing mode weakens driver load protection (anyone who can
# install a test-signed driver can load kernel code). Only use this script
# on your own machine. To undo: bcdedit /deletevalue testsigning on, then
# pnputil /delete-driver on the published name and reboot.

$ErrorActionPreference = 'Stop'

# --- Self-elevate once if not already Administrator ---
$principal = New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    if ($env:MSIEC_INSTALL_ELEVATED -eq '1') { throw 'Still not elevated after relaunch; aborting.' }
    Write-Host 'Requesting Administrator rights (approve the UAC prompt)...'
    $env:MSIEC_INSTALL_ELEVATED = '1'
    $args = "-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`""
    $proc = Start-Process powershell -ArgumentList $args -Verb RunAs -Wait -PassThru
    Write-Host "Elevated installer exited with code $($proc.ExitCode)."
    return
}

$driverDir = $PSScriptRoot
$buildDir = Join-Path $driverDir 'build'
$kitsRoot = Join-Path ${env:ProgramFiles(x86)} 'Windows Kits\10'

# --- 1. Ensure WDK is present ---
# VS2026 no longer ships a WindowsDriverKit installer component, so the WDK
# is fetched as the Microsoft.Windows.WDK.x64 NuGet package (stable 26100)
# and expanded under %TEMP%\opencode\wdk\x64-26100\c, which build.ps1 finds.
$ntddk = Get-ChildItem (Join-Path $kitsRoot 'Include\*\km\ntddk.h') -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $ntddk) {
    $wdkDir = Join-Path $env:TEMP 'opencode\wdk\x64-26100\c'
    $ntddk = Get-ChildItem (Join-Path $wdkDir 'Include\*\km\ntddk.h') -ErrorAction SilentlyContinue | Select-Object -First 1
}
if (-not $ntddk) {
    $wdkBase = Join-Path $env:TEMP 'opencode\wdk'
    New-Item -ItemType Directory -Force $wdkBase | Out-Null
    $pkg = Join-Path $wdkBase 'microsoft.windows.wdk.x64.10.0.26100.6584.nupkg'
    if (-not (Test-Path $pkg)) {
        Write-Host 'Downloading Microsoft.Windows.WDK.x64 10.0.26100.6584 from nuget.org...'
        Invoke-WebRequest 'https://api.nuget.org/v3-flatcontainer/microsoft.windows.wdk.x64/10.0.26100.6584/microsoft.windows.wdk.x64.10.0.26100.6584.nupkg' -OutFile $pkg
    }
    $zip = Join-Path $wdkBase 'wdk.zip'
    Copy-Item $pkg $zip -Force
    Expand-Archive $zip -DestinationPath (Join-Path $wdkBase 'x64-26100') -Force
    $wdkDir = Join-Path $wdkBase 'x64-26100\c'
    $ntddk = Get-ChildItem (Join-Path $wdkDir 'Include\*\km\ntddk.h') -ErrorAction SilentlyContinue | Select-Object -First 1
    if (-not $ntddk) { throw 'WDK still not found after NuGet download; aborting.' }
}
Write-Host "WDK found: $($ntddk.FullName)"

# The WDK NuGet package intentionally depends on the matching Windows SDK.
# Download the SDK C++ package as well when the machine has no global SDK.
$sdkDir = Join-Path $env:TEMP 'opencode\wdk\sdk-26100'
$sdkHeader = Get-ChildItem (Join-Path $sdkDir 'c\Include\*\shared\ntdef.h') -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $sdkHeader) {
    $wdkBase = Join-Path $env:TEMP 'opencode\wdk'
    $sdkPkg = Join-Path $wdkBase 'microsoft.windows.sdk.cpp.10.0.26100.6584.nupkg'
    $sdkZip = Join-Path $wdkBase 'sdk.zip'
    # A previous interrupted download can leave a file with the right name
    # but no valid ZIP central directory. Validate by opening it before reuse.
    $validPackage = $false
    if (Test-Path $sdkPkg) {
        try {
            $archive = [System.IO.Compression.ZipFile]::OpenRead($sdkPkg)
            $validPackage = $archive.Entries.Count -gt 0
            $archive.Dispose()
        } catch {
            $validPackage = $false
        }
    }
    if (-not $validPackage) {
        Remove-Item $sdkPkg -Force -ErrorAction SilentlyContinue
        Write-Host 'Downloading Microsoft.Windows.SDK.CPP 10.0.26100.6584 from nuget.org...'
        Invoke-WebRequest 'https://api.nuget.org/v3-flatcontainer/microsoft.windows.sdk.cpp/10.0.26100.6584/microsoft.windows.sdk.cpp.10.0.26100.6584.nupkg' -OutFile $sdkPkg
    }
    Copy-Item $sdkPkg $sdkZip -Force
    Expand-Archive $sdkZip -DestinationPath $sdkDir -Force
    $sdkHeader = Get-ChildItem (Join-Path $sdkDir 'c\Include\*\shared\ntdef.h') -ErrorAction SilentlyContinue | Select-Object -First 1
    if (-not $sdkHeader) { throw 'Windows SDK headers still not found after NuGet download; aborting.' }
}
Write-Host "Windows SDK found: $($sdkHeader.FullName)"

# --- 2. Build ---
& (Join-Path $driverDir 'build.ps1')

# --- 3. Test-signing certificate + sign sys and catalog ---
$subject = 'CN=MControlCenter Test Signing'
$cert = Get-ChildItem 'Cert:\LocalMachine\My' -ErrorAction SilentlyContinue |
    Where-Object Subject -eq $subject | Select-Object -First 1
if (-not $cert) {
    $cert = New-SelfSignedCertificate -Type CodeSigningCert -Subject $subject `
        -CertStoreLocation 'Cert:\LocalMachine\My' -KeyUsage DigitalSignature `
        -HashAlgorithm SHA256 -NotAfter (Get-Date).AddYears(10)
    Write-Host "Created test certificate $($cert.Thumbprint)"
}
$certFile = Join-Path $buildDir 'MsiEcDrvTest.cer'
Export-Certificate -Cert $cert -FilePath $certFile | Out-Null
Import-Certificate -FilePath $certFile -CertStoreLocation 'Cert:\LocalMachine\Root' | Out-Null
Import-Certificate -FilePath $certFile -CertStoreLocation 'Cert:\LocalMachine\TrustedPeople' | Out-Null

$toolRoots = @($kitsRoot,
    (Join-Path $env:TEMP 'opencode\wdk\x64-26100\c'),
    (Join-Path $env:TEMP 'opencode\wdk\x64-28000\c'),
    (Join-Path $env:TEMP 'opencode\wdk\sdk-26100\c'))
$signtool = $toolRoots | ForEach-Object {
        Get-ChildItem (Join-Path $_ 'bin\*\*\signtool.exe') -ErrorAction SilentlyContinue
    } | Sort-Object FullName -Descending | Select-Object -First 1
if (-not $signtool) { throw 'signtool.exe not found in Windows Kits / WDK NuGet package' }
$inf2cat = $toolRoots | ForEach-Object {
        Get-ChildItem (Join-Path $_ 'bin\*\*\inf2cat.exe') -ErrorAction SilentlyContinue
    } | Sort-Object FullName -Descending | Select-Object -First 1

$sys = Join-Path $buildDir 'MsiEcDrv.sys'
& $signtool.FullName sign /fd SHA256 /s My /sm /sha1 $cert.Thumbprint $sys
if ($LASTEXITCODE) { throw "signtool (sys) failed (exit $LASTEXITCODE)" }

if ($inf2cat) {
    & $inf2cat.FullName /driver:$buildDir /os:10_X64 | Out-Null
    if (-not (Test-Path (Join-Path $buildDir 'MsiEcDrv.cat'))) { throw 'inf2cat did not produce MsiEcDrv.cat' }
} else {
    Write-Warning 'inf2cat.exe not found; driver will be installed without a catalog (pnputil may still accept the signed .sys in test-signing mode).'
}
$cat = Join-Path $buildDir 'MsiEcDrv.cat'
if (Test-Path $cat) {
    & $signtool.FullName sign /fd SHA256 /s My /sm /sha1 $cert.Thumbprint $cat
    if ($LASTEXITCODE) { throw "signtool (cat) failed (exit $LASTEXITCODE)" }
}
Write-Host 'Driver test-signed.'

# --- 4. Test-signing mode ---
$secureBoot = (Get-ItemProperty 'HKLM:\SYSTEM\CurrentControlSet\Control\SecureBoot\State' -Name UEFISecureBootEnabled -ErrorAction SilentlyContinue).UEFISecureBootEnabled
if ($secureBoot -eq 1) {
    Write-Warning 'Secure Boot is ON: test-signed drivers will NOT load. Disable Secure Boot in BIOS/UEFI setup, then reboot and re-run this script.'
}
$before = (bcdedit | Select-String 'testsigning').Line
& bcdedit /set testsigning on | Out-Null
$needsReboot = $before -notmatch 'Yes'

# --- 5. Install + start service ---
$inf = Join-Path $buildDir 'MsiEcDrv.inf'
# Release an older loaded image before replacing it with the newly signed one.
# This also makes repeated upgrades deterministic instead of leaving the first
# installed MsiEcDrv.sys in System32\drivers.
& sc.exe stop MsiEcDrv | Out-Null
Start-Sleep -Seconds 1
& pnputil /add-driver $inf /install
Write-Host 'pnputil exit code:' $LASTEXITCODE
Start-Sleep -Seconds 2
$stagedDriver = Get-ChildItem "$env:SystemRoot\System32\DriverStore\FileRepository" `
    -Recurse -Filter MsiEcDrv.sys -ErrorAction SilentlyContinue | Select-Object -First 1
if ($stagedDriver) {
    # Root-enumerated legacy services are not always copied to %12% by
    # pnputil on current Windows builds, although the package is accepted.
    # Copy the exact signed file from DriverStore before starting the service.
    Copy-Item $stagedDriver.FullName "$env:SystemRoot\System32\drivers\MsiEcDrv.sys" -Force
}
$svc = Get-Service MsiEcDrv -ErrorAction SilentlyContinue
if (-not $svc) {
    # Fallback: register the kernel service manually.
    & sc.exe create MsiEcDrv type= kernel start= demand binPath= "$env:SystemRoot\System32\drivers\MsiEcDrv.sys"
}
& sc.exe start MsiEcDrv
Start-Sleep -Seconds 1
$svc = Get-Service MsiEcDrv -ErrorAction SilentlyContinue
if ($svc) { Write-Host "Service MsiEcDrv status: $($svc.Status)" } else { Write-Warning 'MsiEcDrv service not found - check the pnputil output above.' }

Write-Host ''
Write-Host 'Done. Launch MFancontroller.exe (as Administrator to change settings).'
if ($needsReboot) {
    Write-Host ''
    Write-Host 'NOTE: test-signing was just enabled - REBOOT now, then start the service/app again:'
    Write-Host '  sc start MsiEcDrv'
    $answer = Read-Host 'Reboot now? [y/N]'
    if ($answer -match '^[Yy]') { Restart-Computer -Force }
}
