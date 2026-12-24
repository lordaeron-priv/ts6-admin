; Inno-Setup-Skript: TS6-Admin — nativer Admin-Client fuer TeamSpeak 6
; Baut ts6admin_setup_<version>.exe mit:
;   - ts6admin.exe + Qt-Runtime (aus windeployqt-Output in build\app\Debug)
;   - serverquerydocs\ (Command-Registry fuer Konsole/Autocomplete)
; Voraussetzung: build.bat ausfuehren (windeployqt legt DLLs+Plugins neben exe)
; Kompilieren: ISCC.exe ts6admin_setup.iss -> output\ts6admin_setup_<v>.exe
; VC++-Runtime: private Kopien — build.bat kopiert %VCToolsRedistDir%x64\
; Microsoft.VC*.CRT\*.dll neben die exe → hier via *.dll-Pattern enthalten

#define SRC "..\build\app\Release"
#define VER "0.2.0-rc1" ; Sync mit APP_VERSION in app/CMakeLists.txt halten!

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
; Bei laufender App: Setup/Uninstaller bitten um Schliessen (gelockte
; Dateien waren eine Ursache fuer Reste bei Deinstallation)
CloseApplications=yes
RestartApplications=no
; Update-Modus (gleiche AppId): Zielordner-Seite ueberspringen,
; frueheres Verzeichnis wird ohnehin wiederverwendet
DisableDirPage=auto
UsePreviousAppDir=yes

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

[UninstallDelete]
; Alles, was Inno nicht selbst installiert hat (z.B. spaeter angelegte
; Dateien im Install-Verzeichnis), geht mit weg → sauberes {app}
Type: filesandordirs; Name: "{app}"

[Code]
var
  Upgrading: Boolean;
  OldVer: String;
  ModePage: TInputOptionWizardPage;

// Vorhandene Installation erkennen (Uninstall-Registry-Key der AppId)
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

// "Neuinstallation" gewaehlt → User-Daten mit entfernen
// (profiles.ini liegt in %APPDATA%\TS6Admin, ausserhalb von {app})
procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then
    if Upgrading then
      if ModePage.SelectedValueIndex = 1 then
        DelTree(ExpandConstant('{userappdata}\TS6Admin'), True, True, True);
end;

// Deinstall: Profile nur auf Nachfrage loeschen (enthalten Secrets)
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usPostUninstall then
    if DirExists(ExpandConstant('{userappdata}\TS6Admin')) then
      if MsgBox('Auch gespeicherte Verbindungsprofile und Einstellungen entfernen?' + #13#10 +
                '(%APPDATA%\TS6Admin)',
                mbConfirmation, MB_YESNO) = IDYES then
        DelTree(ExpandConstant('{userappdata}\TS6Admin'), True, True, True);
end;
