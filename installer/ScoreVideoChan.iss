; Makes ScoreVideoChan-<version>-Setup.exe from out/app. Run "./build.ps1 -Installer".
#ifndef Version
  #error Run build.ps1 -Installer, which passes the version.
#endif

[Setup]
AppId={{6E0B8C52-6C0C-4C0D-9F0C-6B8A5D0E7A31}
AppName=ScoreVideoChan
AppVersion={#Version}
AppVerName=ScoreVideoChan {#Version}
UninstallDisplayName=ScoreVideoChan
UninstallDisplayIcon={app}\ScoreVideoChan.exe
SetupIconFile=..\src\app.ico
; Installs for the current user, so no administrator password is needed.
PrivilegesRequired=lowest
DefaultDirName={autopf}\ScoreVideoChan
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
ChangesAssociations=yes
CloseApplications=yes
WizardStyle=modern
Compression=lzma2/ultra64
SolidCompression=yes
OutputDir=..\out
OutputBaseFilename=ScoreVideoChan-{#Version}-Setup
VersionInfoVersion={#Version}

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "ja"; MessagesFile: "compiler:Languages\Japanese.isl"

[CustomMessages]
en.Project=ScoreVideoChan project
ja.Project=ScoreVideoChanのプロジェクト
en.Associate=Open project files (.svchan) with ScoreVideoChan
ja.Associate=プロジェクト(.svchan)をScoreVideoChanで開く

[Tasks]
Name: "associate"; Description: "{cm:Associate}"
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"

[InstallDelete]
; Files of an older version must not mix with the new libraries.
Type: files; Name: "{app}\*.dll"
Type: files; Name: "{app}\licenses\lgpl-2.1.txt"
Type: filesandordirs; Name: "{app}\platforms"
Type: filesandordirs; Name: "{app}\multimedia"
Type: filesandordirs; Name: "{app}\imageformats"
Type: filesandordirs; Name: "{app}\generic"
Type: filesandordirs; Name: "{app}\iconengines"
Type: filesandordirs; Name: "{app}\networkinformation"
Type: filesandordirs; Name: "{app}\styles"
Type: filesandordirs; Name: "{app}\tls"

[Files]
Source: "..\out\app\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs
Source: "THIRD-PARTY.txt"; DestDir: "{app}\licenses"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}\licenses"; DestName: "ScoreVideoChan.txt"; Flags: ignoreversion
Source: "licenses\*.txt"; DestDir: "{app}\licenses"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\ScoreVideoChan"; Filename: "{app}\ScoreVideoChan.exe"
Name: "{autodesktop}\ScoreVideoChan"; Filename: "{app}\ScoreVideoChan.exe"; Tasks: desktopicon

[Registry]
Root: HKA; Subkey: "Software\Classes\ScoreVideoChan.Project"; ValueType: string; ValueData: "{cm:Project}"; Flags: uninsdeletekey; Tasks: associate
Root: HKA; Subkey: "Software\Classes\ScoreVideoChan.Project\DefaultIcon"; ValueType: string; ValueData: "{app}\ScoreVideoChan.exe,0"; Tasks: associate
Root: HKA; Subkey: "Software\Classes\ScoreVideoChan.Project\shell\open\command"; ValueType: string; ValueData: """{app}\ScoreVideoChan.exe"" ""%1"""; Tasks: associate
Root: HKA; Subkey: "Software\Classes\.svchan"; ValueType: string; ValueData: "ScoreVideoChan.Project"; Flags: uninsdeletevalue uninsdeletekeyifempty; Tasks: associate

[UninstallDelete]
; FFmpeg that was installed from within the program.
Type: filesandordirs; Name: "{localappdata}\ScoreVideoChan\ScoreVideoChan\ffmpeg"
Type: dirifempty; Name: "{localappdata}\ScoreVideoChan\ScoreVideoChan"
Type: dirifempty; Name: "{localappdata}\ScoreVideoChan"

[Run]
Filename: "{app}\ScoreVideoChan.exe"; Description: "{cm:LaunchProgram,ScoreVideoChan}"; Flags: nowait postinstall skipifsilent
