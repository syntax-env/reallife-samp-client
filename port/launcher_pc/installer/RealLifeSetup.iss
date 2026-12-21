; Real Life Roleplay — Windows PC Dist Installer (Inno Setup 6)
; Installs the Flutter PC Launcher in {app}, packs gtasa.exe + all runtime DLLs into {app}\gamedata,
; creates Desktop & Start Menu shortcuts, and launches the app on finish.

#ifndef AppVersion
  #define AppVersion "2.6.0"
#endif
#ifndef StageDir
  #define StageDir "..\..\..\build\windows-launcher\dist-stage"
#endif
#ifndef OutputDir
  #define OutputDir "..\..\..\dist"
#endif

[Setup]
AppId={{8D6B4A2E-51C2-4F9A-9D7A-2E7B8C4F1A01}
AppName=Real Life Roleplay
AppVersion={#AppVersion}
AppVerName=Real Life Roleplay {#AppVersion}
AppPublisher=Real Life Roleplay
DefaultDirName={localappdata}\Programs\Real Life Roleplay
DefaultGroupName=Real Life Roleplay
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
OutputDir={#OutputDir}
OutputBaseFilename=RealLife-SA-MP-Setup-{#AppVersion}
SetupIconFile=..\windows\runner\resources\app_icon.ico
UninstallDisplayIcon={app}\reallife_pc_launcher.exe
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Create a &Desktop shortcut for Real Life Roleplay"; GroupDescription: "Additional shortcuts:"

[Files]
; Clean launcher root
Source: "{#StageDir}\reallife_pc_launcher.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#StageDir}\flutter_windows.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#StageDir}\data\*"; DestDir: "{app}\data"; Flags: ignoreversion recursesubdirs createallsubdirs

; Game engine + all runtime DLLs packed directly into %LOCALAPPDATA%\RealLifeRoleplay
Source: "{#StageDir}\gamedata\*"; DestDir: "{localappdata}\RealLifeRoleplay"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\Real Life Roleplay"; Filename: "{app}\reallife_pc_launcher.exe"; WorkingDir: "{app}"; IconFilename: "{app}\reallife_pc_launcher.exe"
Name: "{group}\Uninstall Real Life Roleplay"; Filename: "{uninstallexe}"
Name: "{autodesktop}\Real Life Roleplay"; Filename: "{app}\reallife_pc_launcher.exe"; WorkingDir: "{app}"; IconFilename: "{app}\reallife_pc_launcher.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\reallife_pc_launcher.exe"; Description: "Launch Real Life Roleplay"; Flags: nowait postinstall skipifsilent
