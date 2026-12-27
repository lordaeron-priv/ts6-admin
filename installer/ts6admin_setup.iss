; Inno Setup script: TS6-Admin — native admin client for TeamSpeak 6
; Builds ts6admin_setup_<version>.exe with:
;   - ts6admin.exe + Qt runtime (from windeployqt output in build\app\Debug)
;   - serverquerydocs\ (command registry for console/autocomplete)
; Prerequisite: run build.bat (windeployqt puts DLLs+plugins next to exe)
; Compile: ISCC.exe ts6admin_setup.iss -> output\ts6admin_setup_<v>.exe
; VC++ runtime: private copies — build.bat copies %VCToolsRedistDir%x64\
; Microsoft.VC*.CRT\*.dll next to the exe -> included here via *.dll pattern

#define SRC "..\build\app\Release"
#define VER "0.2.0-rc1" ; keep in sync with APP_VERSION in app/CMakeLists.txt!

[Setup]
AppId={{7E3A2F41-9B5C-4D8E-A2F1-6C4D8E5A9B02}
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
AppName=TS6-Admin
AppVersion={#VER}
AppVerName=TS6-Admin {#VER}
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
; While the app is running: setup/uninstaller ask to close it (locked
; files were a cause of leftovers on uninstall)
CloseApplications=yes
RestartApplications=no
; Update mode (same AppId): skip destination-dir page,
; earlier directory is reused anyway
DisableDirPage=auto
UsePreviousAppDir=yes

[Languages]
Name: "german"; MessagesFile: "compiler:Languages\German.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "french"; MessagesFile: "compiler:Languages\French.isl"

[Files]
Source: "{#SRC}\ts6admin.exe"; DestDir: "{app}"; Flags: ignoreversion
; Qt runtime (deposited by windeployqt)
Source: "{#SRC}\*.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SRC}\generic\*"; DestDir: "{app}\generic"; Flags: ignoreversion recursesubdirs
Source: "{#SRC}\iconengines\*"; DestDir: "{app}\iconengines"; Flags: ignoreversion recursesubdirs
Source: "{#SRC}\imageformats\*"; DestDir: "{app}\imageformats"; Flags: ignoreversion recursesubdirs
Source: "{#SRC}\networkinformation\*"; DestDir: "{app}\networkinformation"; Flags: ignoreversion recursesubdirs
Source: "{#SRC}\platforms\*"; DestDir: "{app}\platforms"; Flags: ignoreversion recursesubdirs
Source: "{#SRC}\styles\*"; DestDir: "{app}\styles"; Flags: ignoreversion recursesubdirs
Source: "{#SRC}\tls\*"; DestDir: "{app}\tls"; Flags: ignoreversion recursesubdirs
; Command registry (console autocomplete + command metadata)
Source: "..\resources\serverquerydocs\*"; DestDir: "{app}\serverquerydocs"; Flags: ignoreversion recursesubdirs

[Icons]
Name: "{group}\TS6-Admin"; Filename: "{app}\ts6admin.exe"
Name: "{autodesktop}\TS6-Admin"; Filename: "{app}\ts6admin.exe"; Tasks: desktopicon

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Additional icons:"

[Run]
Filename: "{app}\ts6admin.exe"; Description: "TS6-Admin starten"; Flags: postinstall nowait skipifsilent

[UninstallDelete]
; Everything Inno did not install itself (e.g. files later created
; in the install dir) is removed too -> clean {app}
Type: filesandordirs; Name: "{app}"

[Code]
var
  Upgrading: Boolean;
  OldVer: String;
  ModePage: TInputOptionWizardPage;

// Detect existing installation (uninstall registry key of the AppId)
function InitializeSetup(): Boolean;
var v: String;
begin
  Upgrading := RegQueryStringValue(HKLM,
    'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\{7E3A2F41-9B5C-4D8E-A2F1-6C4D8E5A9B02}_is1',
    'DisplayVersion', v);
  if Upgrading then
    OldVer := v;
  Result := True;
end;

procedure InitializeWizard();
begin
  if Upgrading then
  begin
    ModePage := CreateInputOptionPage(wpWelcome,
      'Vorhandene Installation gefunden',
      'TS6-Admin ' + OldVer + ' ist bereits installiert.',
      'Wie soll fortgefahren werden?', True, False);
    ModePage.Add('Update auf {#VER} — Verbindungsprofile und Einstellungen bleiben erhalten');
    ModePage.Add('Neuinstallation — lokale Profile und Einstellungen werden geloescht');
    ModePage.SelectedValueIndex := 0;
  end;
end;

// "fresh install" chosen -> remove user data too
// (profiles.ini lives in %APPDATA%\TS6Admin, outside {app})
procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then
    if Upgrading then
      if ModePage.SelectedValueIndex = 1 then
        DelTree(ExpandConstant('{userappdata}\TS6Admin'), True, True, True);
end;

// Uninstall: delete profiles only on request (they contain secrets)
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usPostUninstall then
    if DirExists(ExpandConstant('{userappdata}\TS6Admin')) then
      if MsgBox('Auch gespeicherte Verbindungsprofile und Einstellungen entfernen?' + #13#10 +
                '(%APPDATA%\TS6Admin)',
                mbConfirmation, MB_YESNO) = IDYES then
        DelTree(ExpandConstant('{userappdata}\TS6Admin'), True, True, True);
end;
