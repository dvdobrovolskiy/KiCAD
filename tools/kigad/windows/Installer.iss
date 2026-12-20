; SPDX-License-Identifier: GPL-3.0-or-later
#define Site "https://github.com/dvdobrovolskiy/KiCAD"
[Setup]
AppId={{0897CCA5-1EFC-4D47-91CB-E3C9CFF13DE9}
AppName=KiCad for KiGAD
AppVersion={#Version}
VersionInfoVersion={#Version}
AppPublisher=Dmitry Dobrovolskiy
AppPublisherURL={#Site}
AppUpdatesURL={#Site}/releases/latest
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
DefaultDirName={localappdata}\Programs\KiCad for KiGAD
DisableDirPage=yes
DefaultGroupName=KiCad for KiGAD
AllowNoIcons=yes
DisableProgramGroupPage=yes
UninstallDisplayIcon={app}\bin\kicad.exe
LicenseFile=..\..\..\LICENSE
InfoBeforeFile=Readme.txt
WizardStyle=modern
OutputDir={#Output}
OutputBaseFilename=KiCADSetup
Compression=lzma2/fast
SolidCompression=yes

[Tasks]
Name: desktopicon; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked

[Files]
Source: "{#Runtime}\bin\*"; DestDir: "{app}\bin"; Excludes: "\Lib\test\*,__pycache__,*.pyc,*.pdb,*_d.pyd"; Flags: ignoreversion recursesubdirs
Source: "{#Runtime}\etc\fonts\*"; DestDir: "{app}\etc\fonts"; Flags: ignoreversion recursesubdirs
; Keep one self-contained sample. Some optional demo footprint paths exceed MAX_PATH.
Source: "{#Runtime}\share\kicad\*"; DestDir: "{app}\share\kicad"; Excludes: "\demos\*,__pycache__,*.pyc"; Flags: ignoreversion recursesubdirs
Source: "{#Runtime}\share\kicad\demos\ecc83\*"; DestDir: "{app}\share\kicad\demos\ecc83"; Excludes: "*.kicad_prl,~*.lck"; Flags: ignoreversion recursesubdirs
Source: "{#Stage}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs
Source: "Readme.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "version.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\..\..\LICENSE*"; DestDir: "{app}\licenses"; Flags: ignoreversion

[Icons]
Name: "{group}\KiCad for KiGAD"; Filename: "{app}\Launcher.exe"; IconFilename: "{app}\bin\kicad.exe"
Name: "{group}\PCB Editor"; Filename: "{app}\Launcher.exe"; Parameters: "pcb"; IconFilename: "{app}\bin\pcbnew.exe"
Name: "{group}\Schematic Editor"; Filename: "{app}\Launcher.exe"; Parameters: "sch"; IconFilename: "{app}\bin\eeschema.exe"
Name: "{userdesktop}\KiCad for KiGAD"; Filename: "{app}\Launcher.exe"; IconFilename: "{app}\bin\kicad.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\Launcher.exe"; Description: "Open KiCad for KiGAD"; Flags: postinstall nowait skipifsilent unchecked
