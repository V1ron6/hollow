; Inno Setup script. Build: ISCC /DAppVersion=0.5.0 installer\hollow.iss  (CI does this)
; Expects the packaged app in ..\dist\hollow (exe, DLLs, models\, config\).
#ifndef AppVersion
  #define AppVersion "0.6.0"
#endif

[Setup]
AppId={{6F1D2A58-3B7C-4E0A-9C41-5D8E7A2B90F3}
AppName=Hollow
AppVersion={#AppVersion}
AppPublisher=V1ron
AppPublisherURL=https://github.com/V1ron6
DefaultDirName={autopf}\Hollow
DefaultGroupName=Hollow
; Installs for the current user: no admin prompt, and config\gestures.json stays editable.
PrivilegesRequired=lowest
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
OutputDir=..\dist
OutputBaseFilename=hollow-setup-{#AppVersion}
SetupIconFile=..\assets\hollow.ico
UninstallDisplayIcon={app}\hollow.exe
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; Flags: unchecked
Name: "startup"; Description: "Start Hollow when I sign in (tray only, control starts paused)"; Flags: unchecked

[Files]
; Keep the user's edited config on upgrades.
Source: "..\dist\hollow\config\gestures.json"; DestDir: "{app}\config"; Flags: onlyifdoesntexist uninsneveruninstall
Source: "..\dist\hollow\*"; DestDir: "{app}"; Excludes: "config\gestures.json"; Flags: recursesubdirs createallsubdirs ignoreversion

[Icons]
Name: "{group}\Hollow"; Filename: "{app}\hollow.exe"
Name: "{group}\Hollow (tray only)"; Filename: "{app}\hollow.exe"; Parameters: "--minimized"
Name: "{group}\Edit gestures.json"; Filename: "notepad.exe"; Parameters: """{app}\config\gestures.json"""
Name: "{autodesktop}\Hollow"; Filename: "{app}\hollow.exe"; Tasks: desktopicon
Name: "{userstartup}\Hollow"; Filename: "{app}\hollow.exe"; Parameters: "--minimized"; Tasks: startup

[Run]
Filename: "{app}\hollow.exe"; Description: "Start Hollow now"; Flags: nowait postinstall skipifsilent
