!include "MUI2.nsh"

!ifndef PRODUCT_VERSION
!define PRODUCT_VERSION "3.0.0"
!endif

Name "ARK-E"
OutFile "..\..\builds\windows\ArkE-Setup-${PRODUCT_VERSION}.exe"
Unicode true
VIProductVersion "${PRODUCT_VERSION}.0"
VIAddVersionKey "ProductName" "ARK-E"
VIAddVersionKey "ProductVersion" "${PRODUCT_VERSION}"
VIAddVersionKey "FileDescription" "ARK-E Personal Offline Memory Archive"
VIAddVersionKey "CompanyName" "Dahgan"
VIAddVersionKey "FileVersion" "${PRODUCT_VERSION}"
VIAddVersionKey "LegalCopyright" "Copyright (c) 2026 Mohsen Jafari"
InstallDir "$PROGRAMFILES64\ArkE"
InstallDirRegKey HKCU "Software\Dahgan\ArkE" "InstallDir"
RequestExecutionLevel admin
SetCompressor /SOLID lzma

!define MUI_ICON "..\..\assets\icon.ico"
!define MUI_UNICON "..\..\assets\icon.ico"
!define MUI_ABORTWARNING

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\ArkE.exe"
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

Section "ARK-E Desktop" SecMain
  SetOutPath "$INSTDIR"
  File "..\..\builds\windows\ArkE.exe"
  File "/oname=arke.ico" "..\..\assets\icon.ico"
  WriteRegStr HKCU "Software\Dahgan\ArkE" "InstallDir" "$INSTDIR"
  WriteUninstaller "$INSTDIR\Uninstall.exe"

  CreateDirectory "$SMPROGRAMS\ARK-E"
  CreateShortcut "$SMPROGRAMS\ARK-E\ARK-E.lnk" "$INSTDIR\ArkE.exe" "" "$INSTDIR\arke.ico" 0
  CreateShortcut "$SMPROGRAMS\ARK-E\Uninstall ARK-E.lnk" "$INSTDIR\Uninstall.exe"
  CreateShortcut "$DESKTOP\ARK-E.lnk" "$INSTDIR\ArkE.exe" "" "$INSTDIR\arke.ico" 0
SectionEnd

Section "Uninstall"
  Delete "$SMPROGRAMS\ARK-E\ARK-E.lnk"
  Delete "$SMPROGRAMS\ARK-E\Uninstall ARK-E.lnk"
  RMDir "$SMPROGRAMS\ARK-E"
  Delete "$DESKTOP\ARK-E.lnk"
  DeleteRegValue HKCU "Software\Microsoft\Windows\CurrentVersion\Run" "ArkE"
  DeleteRegKey HKCU "Software\Dahgan\ArkE"
  Delete "$INSTDIR\ArkE.exe"
  Delete "$INSTDIR\arke.ico"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
SectionEnd
