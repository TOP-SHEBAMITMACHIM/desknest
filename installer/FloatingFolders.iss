; One-click installer for the Floating Folders Windhawk mod.
;
; 1. Installs Windhawk silently if it isn't installed (downloads the official
;    offline installer from GitHub and runs it with /S).
; 2. Registers the precompiled mod with the Windhawk engine exactly like
;    Windhawk's own installer does: DLL in %ProgramData%\Windhawk\Engine\Mods\64,
;    config + default settings in HKLM\SOFTWARE\Windhawk\Engine\Mods\<id>,
;    source in %ProgramData%\Windhawk\ModsSource (so it shows up in Windhawk
;    and can be edited/recompiled there).
; 3. The engine watches that registry key and loads the mod into Explorer
;    right away. No restart needed.
;
; Build: ISCC /DAppVersion=1.1.0 /DBuildId=1 /DSrcDir=..\out FloatingFolders.iss

#ifndef AppVersion
  #define AppVersion "1.1.0"
#endif
#ifndef BuildId
  #define BuildId "0"
#endif
#ifndef SrcDir
  #define SrcDir "..\out"
#endif
#define ModId "local@floating-folders"
#define DllName ModId + "_" + AppVersion + "_" + BuildId + ".dll"
#define ModKey "SOFTWARE\Windhawk\Engine\Mods\" + ModId

[Setup]
AppId={{6E4B1D52-7C1B-4C59-9F0E-FF0A1D0E2B71}
AppName=Floating Folders
AppVersion={#AppVersion}
AppPublisher=Floating Folders
DefaultDirName={autopf}\Floating Folders
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableWelcomePage=yes
DisableReadyPage=yes
DisableFinishedPage=no
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputBaseFilename=FloatingFoldersSetup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName=Floating Folders (Windhawk mod)
SetupLogging=yes

[Languages]
Name: "he"; MessagesFile: "compiler:Languages\Hebrew.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[CustomMessages]
he.DownloadingWindhawk=מוריד את Windhawk...
en.DownloadingWindhawk=Downloading Windhawk...
he.WindhawkFailed=התקנת Windhawk נכשלה.
en.WindhawkFailed=Installing Windhawk failed.
he.DownloadFailed=לא ניתן להוריד את Windhawk:
en.DownloadFailed=Could not download Windhawk:
he.Done=התיקיות המרחפות פועלות. לחיצה ימנית על שולחן העבודה > חדש > תיקייה מרחפת.
en.Done=Floating Folders is running. Right-click the desktop > New > Floating folder.

[Files]
Source: "{#SrcDir}\floating-folders.dll"; DestDir: "{commonappdata}\Windhawk\Engine\Mods\64"; DestName: "{#DllName}"; Flags: ignoreversion uninsrestartdelete
Source: "{#SrcDir}\floating-folders.wh.cpp"; DestDir: "{commonappdata}\Windhawk\ModsSource"; DestName: "{#ModId}.wh.cpp"; Flags: ignoreversion

[Registry]
; Default settings first (kept on reinstall), then the config. LibraryFileName
; is written last-ish; the engine reloads when the key changes.
Root: HKLM; Subkey: "{#ModKey}\Settings"; ValueType: dword; ValueName: "enabled"; ValueData: 1; Flags: createvalueifdoesntexist
Root: HKLM; Subkey: "{#ModKey}\Settings"; ValueType: string; ValueName: "visibilityMode"; ValueData: "desktopLayer"; Flags: createvalueifdoesntexist
Root: HKLM; Subkey: "{#ModKey}\Settings"; ValueType: string; ValueName: "language"; ValueData: "auto"; Flags: createvalueifdoesntexist
Root: HKLM; Subkey: "{#ModKey}\Settings"; ValueType: dword; ValueName: "appearance.opacity"; ValueData: 55; Flags: createvalueifdoesntexist
Root: HKLM; Subkey: "{#ModKey}\Settings"; ValueType: dword; ValueName: "appearance.blurRadius"; ValueData: 24; Flags: createvalueifdoesntexist
Root: HKLM; Subkey: "{#ModKey}\Settings"; ValueType: string; ValueName: "appearance.backgroundColor"; ValueData: "#202428"; Flags: createvalueifdoesntexist
Root: HKLM; Subkey: "{#ModKey}\Settings"; ValueType: string; ValueName: "appearance.textColor"; ValueData: "#FFFFFF"; Flags: createvalueifdoesntexist
Root: HKLM; Subkey: "{#ModKey}\Settings"; ValueType: dword; ValueName: "appearance.iconSize"; ValueData: 48; Flags: createvalueifdoesntexist
Root: HKLM; Subkey: "{#ModKey}\Settings"; ValueType: dword; ValueName: "appearance.iconSpacing"; ValueData: 14; Flags: createvalueifdoesntexist
Root: HKLM; Subkey: "{#ModKey}\Settings"; ValueType: dword; ValueName: "appearance.cornerRadius"; ValueData: 22; Flags: createvalueifdoesntexist
Root: HKLM; Subkey: "{#ModKey}\Settings"; ValueType: dword; ValueName: "appearance.tileSize"; ValueData: 64; Flags: createvalueifdoesntexist
Root: HKLM; Subkey: "{#ModKey}\Settings"; ValueType: dword; ValueName: "appearance.shadow"; ValueData: 1; Flags: createvalueifdoesntexist
Root: HKLM; Subkey: "{#ModKey}\Settings"; ValueType: dword; ValueName: "appearance.animations"; ValueData: 1; Flags: createvalueifdoesntexist
Root: HKLM; Subkey: "{#ModKey}\Settings"; ValueType: dword; ValueName: "appearance.animationDuration"; ValueData: 180; Flags: createvalueifdoesntexist
Root: HKLM; Subkey: "{#ModKey}\Settings"; ValueType: dword; ValueName: "appearance.showLabels"; ValueData: 1; Flags: createvalueifdoesntexist
Root: HKLM; Subkey: "{#ModKey}\Settings"; ValueType: string; ValueName: "behavior.openFolderWith"; ValueData: "doubleClick"; Flags: createvalueifdoesntexist
Root: HKLM; Subkey: "{#ModKey}\Settings"; ValueType: string; ValueName: "behavior.launchItemWith"; ValueData: "doubleClick"; Flags: createvalueifdoesntexist
Root: HKLM; Subkey: "{#ModKey}\Settings"; ValueType: dword; ValueName: "behavior.closeAfterLaunch"; ValueData: 1; Flags: createvalueifdoesntexist
Root: HKLM; Subkey: "{#ModKey}\Settings"; ValueType: string; ValueName: "newFolders[0]"; ValueData: ""; Flags: createvalueifdoesntexist
Root: HKLM; Subkey: "{#ModKey}\Settings"; ValueType: dword; ValueName: "resetAll"; ValueData: 0; Flags: createvalueifdoesntexist
Root: HKLM; Subkey: "{#ModKey}"; ValueType: string; ValueName: "Include"; ValueData: "explorer.exe"
Root: HKLM; Subkey: "{#ModKey}"; ValueType: string; ValueName: "Exclude"; ValueData: ""
Root: HKLM; Subkey: "{#ModKey}"; ValueType: string; ValueName: "Architecture"; ValueData: "x86-64"
Root: HKLM; Subkey: "{#ModKey}"; ValueType: string; ValueName: "Version"; ValueData: "{#AppVersion}"
Root: HKLM; Subkey: "{#ModKey}"; ValueType: dword; ValueName: "Disabled"; ValueData: 0
Root: HKLM; Subkey: "{#ModKey}"; ValueType: dword; ValueName: "LoggingEnabled"; ValueData: 0
Root: HKLM; Subkey: "{#ModKey}"; ValueType: string; ValueName: "LibraryFileName"; ValueData: "{#DllName}"; Flags: uninsdeletekey

[Code]
var
  DownloadPage: TDownloadWizardPage;

function WindhawkInstalled: Boolean;
begin
  Result := FileExists(ExpandConstant('{commonpf64}\Windhawk\windhawk.exe'));
end;

procedure InitializeWizard;
begin
  DownloadPage := CreateDownloadPage(SetupMessage(msgWizardPreparing), CustomMessage('DownloadingWindhawk'), nil);
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  ResultCode: Integer;
  Lang: String;
begin
  Result := '';
  if WindhawkInstalled then
    Exit;
  DownloadPage.Clear;
  DownloadPage.Add('https://github.com/ramensoftware/windhawk/releases/latest/download/windhawk_setup_offline.exe', 'windhawk_setup.exe', '');
  DownloadPage.Show;
  try
    try
      DownloadPage.Download;
    except
      Result := CustomMessage('DownloadFailed') + ' ' + GetExceptionMessage;
      Exit;
    end;
  finally
    DownloadPage.Hide;
  end;
  if not Exec(ExpandConstant('{tmp}\windhawk_setup.exe'), '/S', '', SW_SHOW, ewWaitUntilTerminated, ResultCode) or (ResultCode <> 0) or not WindhawkInstalled then
    Result := CustomMessage('WindhawkFailed') + ' (' + IntToStr(ResultCode) + ')';
  // Windhawk has no Hebrew translation and a silent install on a Hebrew
  // system picks Arabic; use English instead.
  if (Result = '') and RegQueryStringValue(HKLM64, 'SOFTWARE\Windhawk\Settings', 'Language', Lang) and (Lang = 'ar') and (GetUILanguage and $3FF = $0D) then
    RegWriteStringValue(HKLM64, 'SOFTWARE\Windhawk\Settings', 'Language', 'en');
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if (CurStep = ssPostInstall) and not WizardSilent then
    WizardForm.FinishedLabel.Caption := CustomMessage('Done');
end;
