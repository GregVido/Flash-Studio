#ifndef BuildArch
  #define BuildArch "x64"
#endif

#ifndef AppVersion
  #define AppVersion "1.6.0"
#endif

#define AppName "SWF Nova"
#define AppPublisher "GregVido"
#define AppExeName "SWFNova.exe"
#define AppURL "https://github.com/GregVido/Flash-Studio"

[Setup]
AppId=GregVido.FlashStudio
AppName={#AppName}
AppVersion={#AppVersion}
VersionInfoVersion={#AppVersion}
VersionInfoProductName={#AppName}
VersionInfoDescription={#AppName} Setup
AppPublisher={#AppPublisher}

AppPublisherURL={#AppURL}
AppSupportURL={#AppURL}/issues
AppUpdatesURL={#AppURL}/releases

DefaultDirName={autopf}\SWF Nova
DefaultGroupName=SWF Nova
DisableProgramGroupPage=yes

OutputDir=..\dist
OutputBaseFilename=SWFNova-Windows-{#BuildArch}-Setup

SetupIconFile=..\src\FlashStudio\Assets\SWFNova.ico
UninstallDisplayIcon={app}\SWFNova\{#AppExeName}

Compression=lzma2
SolidCompression=yes
WizardStyle=modern

PrivilegesRequired=admin
MinVersion=10.0.17763

CloseApplications=yes
RestartApplications=no

#if BuildArch == "ARM64"
ArchitecturesAllowed=arm64
ArchitecturesInstallIn64BitMode=arm64
#else
ArchitecturesAllowed=x64os
ArchitecturesInstallIn64BitMode=x64os
#endif

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "french"; MessagesFile: "compiler:Languages\French.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked

[Files]
Source: "..\staging\LICENSE*.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\staging\SWFNova\*"; DestDir: "{app}\SWFNova"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\staging\FlashTool\*"; DestDir: "{app}\FlashTool"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\SWF Nova"; Filename: "{app}\SWFNova\{#AppExeName}"; WorkingDir: "{app}\SWFNova"
Name: "{autodesktop}\SWF Nova"; Filename: "{app}\SWFNova\{#AppExeName}"; WorkingDir: "{app}\SWFNova"; Tasks: desktopicon

[Run]
Filename: "{app}\SWFNova\{#AppExeName}"; Description: "{cm:LaunchProgram,SWF Nova}"; WorkingDir: "{app}\SWFNova"; Flags: nowait postinstall skipifsilent runasoriginaluser
