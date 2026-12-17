; Inno Setup script for the Windows installer (built by .github/workflows/windows.yml).
; iscc /DAppVersion=0.1.0 /DSourceDir=<staged folder> /DOutputName=<file name without .exe> /DOutputDir=<dir> windows-installer.iss

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef SourceDir
  #error SourceDir must be defined
#endif
#ifndef OutputName
  #define OutputName "SoftComputingTracker-setup"
#endif
#ifndef OutputDir
  #define OutputDir "."
#endif

[Setup]
AppId={{6F1B7C52-3D0E-4C5A-9B1E-5A0C7E2D8F41}
AppName=Soft Computing Tracker
AppVersion={#AppVersion}
AppPublisher=SoftComputing
DefaultDirName={autopf}\Soft Computing Tracker
DefaultGroupName=Soft Computing Tracker
DisableProgramGroupPage=yes
UninstallDisplayIcon={app}\Soft Computing Tracker.exe
LicenseFile={#SourceDir}\LICENSE
OutputDir={#OutputDir}
OutputBaseFilename={#OutputName}
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequiredOverridesAllowed=dialog
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Tasks]
Name: "desktopicon"; Description: "Create a &desktop shortcut"; Flags: unchecked

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\Soft Computing Tracker"; Filename: "{app}\Soft Computing Tracker.exe"
Name: "{group}\Uninstall Soft Computing Tracker"; Filename: "{uninstallexe}"
Name: "{autodesktop}\Soft Computing Tracker"; Filename: "{app}\Soft Computing Tracker.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\Soft Computing Tracker.exe"; Description: "Launch Soft Computing Tracker"; Flags: nowait postinstall skipifsilent
