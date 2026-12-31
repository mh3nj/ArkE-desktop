# Builds the native Win32 ARK-E desktop executable, the NSIS installer, and the MSI installer.
# Requirements: MinGW-w64 g++ + windres, NSIS (makensis), and WiX Toolset v3 for the MSI.
# Output: builds\windows\ArkE.exe, builds\windows\ArkE-Setup-<version>.exe, builds\windows\ArkE-<version>.msi
$ErrorActionPreference = "Stop"

$Root = Resolve-Path (Join-Path $PSScriptRoot "..\..")
Set-Location $Root

$CMakeLists = Get-Content (Join-Path $Root "legacy\qt\CMakeLists.txt") -Raw
if ($CMakeLists -notmatch 'project\(arke-desktop VERSION ([0-9.]+)') {
    throw "Could not read the desktop version from legacy\qt\CMakeLists.txt."
}
$Version = $Matches[1]
$OutDir = Join-Path $Root "builds\windows"
$ObjDir = Join-Path $Root "build-win32"
$WinDir = Join-Path $Root "packaging\windows"

function Find-Tool([string]$Name, [string[]]$Fallbacks, [switch]$Optional) {
    $cmd = Get-Command $Name -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    foreach ($p in $Fallbacks) {
        if (Test-Path $p) { return $p }
    }
    if ($Optional) { return $null }
    throw "$Name was not found. Install the required tools, then run this script again."
}

$Gpp = Find-Tool "g++" @()
$Windres = Find-Tool "windres" @()
$MakeNsis = Find-Tool "makensis" @(
    "C:\Program Files (x86)\NSIS\makensis.exe",
    "C:\Program Files\NSIS\makensis.exe"
)
$WixBin = "C:\Program Files (x86)\WiX Toolset v3.14\bin"
$Candle = Find-Tool "candle" @("$WixBin\candle.exe") -Optional
$Light = Find-Tool "light" @("$WixBin\light.exe") -Optional

New-Item -ItemType Directory -Force -Path $OutDir, $ObjDir | Out-Null

& $Windres (Join-Path $WinDir "resource.rc") -O coff -o (Join-Path $ObjDir "resource.o")
if ($LASTEXITCODE -ne 0) { throw "windres failed" }

& $Gpp -std=c++20 -O2 -DUNICODE -D_UNICODE -mwindows -static -static-libgcc -static-libstdc++ `
    -Isrc/win32 -Isrc/core `
    "src/win32/main.cpp" (Join-Path $ObjDir "resource.o") `
    -o (Join-Path $OutDir "ArkE.exe") `
    -lcomctl32 -lcomdlg32 -lole32 -lshell32 -lshlwapi -lgdiplus -luuid -lmsimg32 -lws2_32
if ($LASTEXITCODE -ne 0) { throw "g++ failed" }

Push-Location $WinDir
& $MakeNsis "/DPRODUCT_VERSION=$Version" "installer.nsi"
if ($LASTEXITCODE -ne 0) { throw "makensis failed" }
Pop-Location

if ($Candle -and $Light) {
    $WixObj = Join-Path $ObjDir "ArkE.wix.obj"
    $Msi = Join-Path $OutDir "ArkE-$Version.msi"
    Push-Location $WinDir
    & $Candle "installer.wxs" -o $WixObj -arch x64 -nologo "-dProductVersion=$Version"
    if ($LASTEXITCODE -ne 0) { Pop-Location; throw "candle failed" }
    & $Light $WixObj -o $Msi -nologo -sice:ICE60 -sice:ICE61
    if ($LASTEXITCODE -ne 0) { Pop-Location; throw "light failed" }
    Pop-Location
    Write-Host "MSI: $Msi"
} else {
    Write-Host "WiX Toolset v3 was not found. Skipping the MSI build."
}

Write-Host "Built: $OutDir\ArkE.exe"
Write-Host "Installer: $OutDir\ArkE-Setup-$Version.exe"
