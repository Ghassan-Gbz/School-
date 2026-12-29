; ============================================================================
;  School Management System — Windows Setup (NSIS 3.x installer script)
;  ----------------------------------------------------------------------------
;  Builds:  School-Management-System-Setup-1.0.0.exe   (repo root)
;  Installs (per-user, no administrator rights needed):
;      %LOCALAPPDATA%\Programs\School Management System\
;          School.exe          (launcher: serves the app + opens app window)
;          app\index.html      (the complete School Management System app)
;          app.ico, uninstall.exe
;  Desktop + Start Menu shortcuts, Add/Remove Programs entry.
;
;  School data lives in the app's own browser profile:
;      %LOCALAPPDATA%\SchoolManagementSystem\BrowserProfile
;  Uninstalling (or reinstalling/upgrading) does NOT delete that folder,
;  so school records are never lost by reinstalling.
;
;  Build it anywhere with NSIS 3.x:
;      makensis installer\School-Setup.nsi        (Windows)
;      makensis installer/School-Setup.nsi        (Linux/macOS with makensis)
;  Payload files must already exist (see BUILD_EXE.md):
;      installer\payload\School.exe
;      installer\payload\app.ico
;      installer\payload\app\index.html
; ============================================================================

Unicode True
SetCompressor /SOLID lzma

!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "FileFunc.nsh"

!define APP_NAME "School Management System"
!define APP_VERSION "1.0.0"
!define APP_PUBLISHER "School Management System"
!define REG_KEY "Software\School Management System"
!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\SchoolManagementSystem"

Name "${APP_NAME}"
OutFile "..\School-Management-System-Setup-1.0.0.exe"
InstallDir "$LOCALAPPDATA\Programs\School Management System"
InstallDirRegKey HKCU "${REG_KEY}" "InstallDir"
RequestExecutionLevel user
ShowInstDetails show
ShowUninstDetails show

VIProductVersion "1.0.0.0"
VIAddVersionKey "FileVersion"     "1.0.0.0"
VIAddVersionKey "ProductName"     "${APP_NAME}"
VIAddVersionKey "ProductVersion"  "${APP_VERSION}"
VIAddVersionKey "CompanyName"     "${APP_PUBLISHER}"
VIAddVersionKey "FileDescription" "${APP_NAME} Setup"
VIAddVersionKey "LegalCopyright"  "Copyright (C) 2026 ${APP_PUBLISHER}"

; --- Modern UI ---
!define MUI_ABORTWARNING
!define MUI_ICON "..\build\icon.ico"
!define MUI_UNICON "..\build\icon.ico"

!define MUI_WELCOMEPAGE_TITLE "Welcome to ${APP_NAME} Setup"
!define MUI_WELCOMEPAGE_TEXT "This wizard installs School Management System on your computer.$\r$\n$\r$\nComplete school management: admissions, fees & receipts, attendance (manual + barcode/camera), examinations & results, ID cards & vouchers, teachers & salary, expenses, reports, books, backups and printing.$\r$\n$\r$\nFirst login: username admin, password admin — please change it in Settings after first login.$\r$\n$\r$\nClick Next to continue."

!define MUI_FINISHPAGE_RUN "$INSTDIR\School.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Open School Management System"
!define MUI_FINISHPAGE_LINK "School Management System"
!define MUI_FINISHPAGE_LINK_LOCATION "https://github.com/Ghassan-Gbz/School-"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

; ============================================================================
Section "School Management System (required)" SecMain
    SectionIn RO
    SetShellVarContext current

    ; --- files ---
    SetOutPath "$INSTDIR"
    File "payload\School.exe"
    File /oname=app.ico "payload\app.ico"

    SetOutPath "$INSTDIR\app"
    File "payload\app\index.html"

    ; --- shortcuts ---
    CreateShortCut "$DESKTOP\School Management System.lnk" "$INSTDIR\School.exe" "" "$INSTDIR\app.ico" 0
    CreateDirectory "$SMPROGRAMS\School Management System"
    CreateShortCut "$SMPROGRAMS\School Management System\School Management System.lnk" "$INSTDIR\School.exe" "" "$INSTDIR\app.ico" 0
    CreateShortCut "$SMPROGRAMS\School Management System\Uninstall School Management System.lnk" "$INSTDIR\uninstall.exe" "" "$INSTDIR\app.ico" 0

    ; --- registry: install dir + Add/Remove Programs entry ---
    WriteRegStr HKCU "${REG_KEY}" "InstallDir" "$INSTDIR"
    WriteRegStr HKCU "${UNINST_KEY}" "DisplayName" "${APP_NAME}"
    WriteRegStr HKCU "${UNINST_KEY}" "DisplayVersion" "${APP_VERSION}"
    WriteRegStr HKCU "${UNINST_KEY}" "Publisher" "${APP_PUBLISHER}"
    WriteRegStr HKCU "${UNINST_KEY}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKCU "${UNINST_KEY}" "DisplayIcon" "$INSTDIR\app.ico"
    WriteRegStr HKCU "${UNINST_KEY}" "UninstallString" '"$INSTDIR\uninstall.exe"'
    WriteRegStr HKCU "${UNINST_KEY}" "QuietUninstallString" '"$INSTDIR\uninstall.exe" /S'
    WriteRegDWORD HKCU "${UNINST_KEY}" "NoModify" 1
    WriteRegDWORD HKCU "${UNINST_KEY}" "NoRepair" 1
    ${GetSize} "$INSTDIR" "/S=0K" $0 $1 $2
    IntOp $0 $0 + 1024
    WriteRegDWORD HKCU "${UNINST_KEY}" "EstimatedSize" $0

    ; --- uninstaller ---
    WriteUninstaller "$INSTDIR\uninstall.exe"
SectionEnd

; ============================================================================
Section "Uninstall"
    SetShellVarContext current

    Delete "$DESKTOP\School Management System.lnk"
    RMDir /r "$SMPROGRAMS\School Management System"

    Delete "$INSTDIR\School.exe"
    Delete "$INSTDIR\app.ico"
    Delete "$INSTDIR\uninstall.exe"
    RMDir "$INSTDIR\app"
    RMDir "$INSTDIR"

    DeleteRegKey HKCU "${UNINST_KEY}"
    DeleteRegKey HKCU "${REG_KEY}"

    ; NOTE: %LOCALAPPDATA%\SchoolManagementSystem\BrowserProfile is kept on
    ; purpose — it contains all school records. Reinstalling the setup
    ; reuses the same data. Delete that folder manually only if you really
    ; want to erase everything.
SectionEnd
