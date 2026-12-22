#ifndef BuildArch
  #define BuildArch "x64"
#endif

#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif

#define AppName "Flash Studio"
#define AppPublisher "GregVido"
#define AppExeName "FlashStudio.exe"
#define AppURL "https://github.com/GregVido/Flash-Studio"

[Setup]
AppId=GregVido.FlashStudio
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher={#AppPublisher}

AppPublisherURL={#AppURL}
AppSupportURL={#AppURL}/issues
AppUpdatesURL={#AppURL}/releases

DefaultDirName={autopf}\Flash Studio
DefaultGroupName=Flash Studio
DisableProgramGroupPage=yes

OutputDir=..\dist
OutputBaseFilename=FlashStudio-Windows-{#BuildArch}-Setup

SetupIconFile=..\src\FlashStudio\Assets\FlashStudio.ico
UninstallDisplayIcon={app}\FlashStudio\{#AppExeName}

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
Source: "..\staging\FlashStudio\*"; DestDir: "{app}\FlashStudio"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\staging\FlashTool\*"; DestDir: "{app}\FlashTool"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\Flash Studio"; Filename: "{app}\FlashStudio\{#AppExeName}"; WorkingDir: "{app}\FlashStudio"
Name: "{autodesktop}\Flash Studio"; Filename: "{app}\FlashStudio\{#AppExeName}"; WorkingDir: "{app}\FlashStudio"; Tasks: desktopicon

[Run]
Filename: "{app}\FlashStudio\{#AppExeName}"; Description: "{cm:LaunchProgram,Flash Studio}"; WorkingDir: "{app}\FlashStudio"; Flags: nowait postinstall skipifsilent runasoriginaluser
