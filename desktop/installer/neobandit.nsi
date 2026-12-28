; SPDX-License-Identifier: GPL-3.0-or-later
; NeoBandit's installer for Windows, for the current user only: it needs no administrator. Made by package.sh, which defines:
;   APP       the folder with the files to install
;   FILES     a list of them, to remove them (InstalledFiles)
;   OUTPUT, VERSION, SIZE (in KB), ICON
; NeoBandit-setup.exe /S installs it without asking anything, and /D=FOLDER (the last one) somewhere else.
Unicode true
Target amd64-unicode
ManifestDPIAware true
ManifestSupportedOS Win10
RequestExecutionLevel user
SetCompressor /SOLID lzma
SetCompressorDictSize 64

!include MUI2.nsh
!include FileFunc.nsh
!include LogicLib.nsh
!include "${FILES}"

!define REGISTRY "Software\Microsoft\Windows\CurrentVersion\Uninstall\NeoBandit"

Name "NeoBandit"
OutFile "${OUTPUT}"
BrandingText " "
InstallDir "$LOCALAPPDATA\Programs\NeoBandit"
InstallDirRegKey HKCU "${REGISTRY}" "InstallLocation"

VIProductVersion "${VERSION}.0.0"
VIAddVersionKey /LANG=0 "ProductName" "NeoBandit"
VIAddVersionKey /LANG=0 "FileDescription" "NeoBandit Setup"
VIAddVersionKey /LANG=0 "FileVersion" "${VERSION}"
VIAddVersionKey /LANG=0 "ProductVersion" "${VERSION}"
VIAddVersionKey /LANG=0 "LegalCopyright" "GNU GPL version 3"

!define MUI_ICON "${ICON}"
!define MUI_UNICON "${ICON}"
!define MUI_ABORTWARNING
!define MUI_WELCOMEFINISHPAGE_BITMAP "side-100.bmp"
!define MUI_CUSTOMFUNCTION_GUIINIT sidePicture
!define MUI_WELCOMEFINISHPAGE_BITMAP_STRETCH AspectFitHeight
!define MUI_FINISHPAGE_RUN "$INSTDIR\NeoBandit.exe"
; MUI has no box for a shortcut: the one for the readme does it.
!define MUI_FINISHPAGE_SHOWREADME
!define MUI_FINISHPAGE_SHOWREADME_TEXT "$(DESKTOP_SHORTCUT)"
!define MUI_FINISHPAGE_SHOWREADME_FUNCTION desktopShortcut
!define MUI_UNCONFIRMPAGE_TEXT_TOP "$(FILES_KEPT)"

!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!include languages.nsh

; Its files can't be replaced while it's open.
!macro waitUntilClosed
    ${DoWhile} ${FileExists} "$INSTDIR\NeoBandit.exe"
        ClearErrors
        FileOpen $0 "$INSTDIR\NeoBandit.exe" a
        ${IfNot} ${Errors}
            FileClose $0
            ${ExitDo}
        ${EndIf}
        ${If} ${Cmd} `MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "$(CLOSE_FIRST)" /SD IDCANCEL IDCANCEL`
            SetErrorLevel 2
            Quit
        ${EndIf}
    ${Loop}
!macroend

; MUI's own is for screens at 100%, and Windows enlarges it badly.
!macro sidePictureFrom DPI SCALE
    ${If} $0 >= ${DPI}
        File "/oname=$PLUGINSDIR\modern-wizard.bmp" "side-${SCALE}.bmp"
    ${EndIf}
!macroend
Function sidePicture
    System::Call "user32::GetDpiForSystem() i .r0"
    !insertmacro sidePictureFrom 120 125
    !insertmacro sidePictureFrom 144 150
    !insertmacro sidePictureFrom 168 200
FunctionEnd

Function desktopShortcut
    CreateShortcut "$DESKTOP\NeoBandit.lnk" "$INSTDIR\NeoBandit.exe"
FunctionEnd

Section
    ; The version that is there takes its own files away, which may not be the same as this one's.
    ReadRegStr $1 HKCU "${REGISTRY}" "InstallLocation"
    ${If} $1 != ""
    ${AndIf} ${FileExists} "$1\Uninstall.exe"
        Push $INSTDIR
        StrCpy $INSTDIR $1
        !insertmacro waitUntilClosed
        ExecWait '"$1\Uninstall.exe" /S /UPDATE _?=$1'
        Delete "$1\Uninstall.exe"
        Pop $INSTDIR
        ${If} $1 != $INSTDIR
            RMDir "$1"
        ${EndIf}
    ${EndIf}
    !insertmacro waitUntilClosed

    SetOutPath "$INSTDIR"
    File /r "${APP}/*"
    WriteUninstaller "$INSTDIR\Uninstall.exe"
    CreateShortcut "$SMPROGRAMS\NeoBandit.lnk" "$INSTDIR\NeoBandit.exe"
    ${If} ${FileExists} "$DESKTOP\NeoBandit.lnk"
        Call desktopShortcut
    ${EndIf}

    WriteRegStr HKCU "${REGISTRY}" "DisplayName" "NeoBandit"
    WriteRegStr HKCU "${REGISTRY}" "DisplayVersion" "${VERSION}"
    WriteRegStr HKCU "${REGISTRY}" "DisplayIcon" "$INSTDIR\NeoBandit.exe"
    WriteRegStr HKCU "${REGISTRY}" "Publisher" "DCXZero"
    WriteRegStr HKCU "${REGISTRY}" "URLInfoAbout" "https://github.com/DCXZero/NeoBandit"
    WriteRegStr HKCU "${REGISTRY}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKCU "${REGISTRY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
    WriteRegStr HKCU "${REGISTRY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
    WriteRegDWORD HKCU "${REGISTRY}" "EstimatedSize" ${SIZE}
    WriteRegDWORD HKCU "${REGISTRY}" "NoModify" 1
    WriteRegDWORD HKCU "${REGISTRY}" "NoRepair" 1
SectionEnd

Section Uninstall
    !insertmacro waitUntilClosed
    ; Only what was installed: the folder may have files of the user's.
    !insertmacro InstalledFiles
    ${GetParameters} $0
    ClearErrors
    ${GetOptions} $0 "/UPDATE" $1
    ${If} ${Errors}
        Delete "$SMPROGRAMS\NeoBandit.lnk"
        Delete "$DESKTOP\NeoBandit.lnk"
        DeleteRegKey HKCU "${REGISTRY}"
        ; What the app downloads or makes again (DataFolder's local folder). When it can't write in Documents, the saves
        ; are here too, and they stay.
        StrCpy $2 "$LOCALAPPDATA\NeoBandit"
        RMDir /r "$2\covers"
        RMDir /r "$2\cache"
        Delete "$2\games.sqlite*"
        Delete "$2\drive.json"
        Delete "$2\vulkan-starts.txt"
        Delete "$2\starting.txt"
        Delete "$2\log.txt"
        RMDir "$2"
        Delete "$INSTDIR\Uninstall.exe"
    ${EndIf}
    SetOutPath "$TEMP"
    RMDir "$INSTDIR"
SectionEnd
