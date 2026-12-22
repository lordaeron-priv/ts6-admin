; Inno-Setup-Skript: TS6-Admin — nativer Admin-Client fuer TeamSpeak 6
; Baut ts6admin_setup_<version>.exe mit:
;   - ts6admin.exe + Qt-Runtime (aus windeployqt-Output in build\app\Debug)
;   - serverquerydocs\ (Command-Registry fuer Konsole/Autocomplete)
; Voraussetzung: build.bat ausfuehren (windeployqt legt DLLs+Plugins neben exe)
; Kompilieren: ISCC.exe ts6admin_setup.iss -> output\ts6admin_setup_<v>.exe
; TODO: VC++-Runtime — entweder vcredist-Check im Setup oder private Kopien
;      

#define SRC "..\build\app\Release"
#define VER "0.1.15" ; Sync mit APP_VERSION in app/CMakeLists.txt halten!

[Setup]
AppId={{7E3A2F41-9B5C-4D8E-A2F1-6C4D8E5A9B02}
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
AppName=TS6-Admin
AppVersion={#VER}
AppPublisher=lordaeron-priv
DefaultDirName={autopf}\TS6Admin
DefaultGroupName=TS6-Admin
OutputDir=output
OutputBaseFilename=ts6admin_setup_{#VER}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
PrivilegesRequired=admin
UninstallDisplayIcon={app}\ts6admin.exe
SetupIconFile=..\app\icon.ico
DisableProgramGroupPage=yes

[Languages]
Name: "german"; MessagesFile: "compiler:Languages\German.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "french"; MessagesFile: "compiler:Languages\French.isl"

[Files]
Source: "{#SRC}\ts6admin.exe"; DestDir: "{app}"; Flags: ignoreversion
; Qt-Runtime (von windeployqt deponiert)
Source: "{#SRC}\*.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SRC}\generic\*"; DestDir: "{app}\generic"; Flags: ignoreversion recursesubdirs
Source: "{#SRC}\iconengines\*"; DestDir: "{app}\iconengines"; Flags: ignoreversion recursesubdirs
Source: "{#SRC}\imageformats\*"; DestDir: "{app}\imageformats"; Flags: ignoreversion recursesubdirs
Source: "{#SRC}\networkinformation\*"; DestDir: "{app}\networkinformation"; Flags: ignoreversion recursesubdirs
Source: "{#SRC}\platforms\*"; DestDir: "{app}\platforms"; Flags: ignoreversion recursesubdirs
Source: "{#SRC}\styles\*"; DestDir: "{app}\styles"; Flags: ignoreversion recursesubdirs
Source: "{#SRC}\tls\*"; DestDir: "{app}\tls"; Flags: ignoreversion recursesubdirs
; Command-Registry (Console-Autocomplete + Befehls-Metadaten)
Source: "..\resources\serverquerydocs\*"; DestDir: "{app}\serverquerydocs"; Flags: ignoreversion recursesubdirs

[Icons]
Name: "{group}\TS6-Admin"; Filename: "{app}\ts6admin.exe"
Name: "{autodesktop}\TS6-Admin"; Filename: "{app}\ts6admin.exe"; Tasks: desktopicon

[Tasks]
Name: "desktopicon"; Description: "Desktop-Verknüpfung erstellen"; GroupDescription: "Zusätzliche Symbole:"

[Run]
Filename: "{app}\ts6admin.exe"; Description: "TS6-Admin starten"; Flags: postinstall nowait skipifsilent
