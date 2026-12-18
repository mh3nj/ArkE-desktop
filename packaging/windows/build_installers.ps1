# Builds the native Win32 ARK-E desktop executable and the NSIS installer.
# Requirements: MinGW-w64 g++ + windres, NSIS (makensis).
# Output: builds\windows\ArkE.exe and builds\windows\ArkE-Setup.exe
$ErrorActionPreference = "Stop"

$Root = Resolve-Path (Join-Path $PSScriptRoot "..\..")
Set-Location $Root

function Find-Tool([string]$Name, [string[]]$Fallbacks) {
    $cmd = Get-Command $Name -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    foreach ($p in $Fallbacks) {
        if (Test-Path $p) { return $p }
    }
    throw "$Name was not found. Install MinGW-w64 and NSIS, then run this script again."
}

$Gpp = Find-Tool "g++" @()
$Windres = Find-Tool "windres" @()
$MakeNsis = Find-Tool "makensis" @(
    "C:\Program Files (x86)\NSIS\makensis.exe",
    "C:\Program Files\NSIS\makensis.exe"
)

$OutDir = Join-Path $Root "builds\windows"
$ObjDir = Join-Path $Root "build-win32"
New-Item -ItemType Directory -Force -Path $OutDir, $ObjDir | Out-Null

Push-Location (Join-Path $Root "win32")
& $Windres "resource.rc" -O coff -o (Join-Path $ObjDir "resource.o")
if ($LASTEXITCODE -ne 0) { throw "windres failed" }
Pop-Location

& $Gpp -std=c++20 -O2 -DUNICODE -D_UNICODE -mwindows -static -static-libgcc -static-libstdc++ `
    -Iwin32 -Icore -Isrc/core `
    "win32/main.cpp" (Join-Path $ObjDir "resource.o") `
    -o (Join-Path $OutDir "ArkE.exe") `
    -lcomctl32 -lcomdlg32 -lole32 -lshell32 -lshlwapi -lgdiplus -luuid -lmsimg32
if ($LASTEXITCODE -ne 0) { throw "g++ failed" }

Push-Location (Join-Path $Root "win32")
& $MakeNsis "installer.nsi"
if ($LASTEXITCODE -ne 0) { throw "makensis failed" }
Pop-Location

Write-Host "Built: $OutDir\ArkE.exe"
Write-Host "Installer: $OutDir\ArkE-Setup.exe"
