; One-click installer for DeskNest (no Windhawk).
; Per-user: no admin prompt. Installs to %LOCALAPPDATA%\Programs, starts with
; Windows, and starts right away. Upgrades the earlier "Floating Folders"
; install in place (same AppId).
;
; Build: ISCC /DAppVersion=1.7.0 /DSrcDir=..\out FloatingFoldersApp.iss

#ifndef AppVersion
  #define AppVersion "1.7.0"
#endif
#ifndef SrcDir
  #define SrcDir "..\out"
#endif

[Setup]
AppId={{9B0C7E3A-5D61-4F2B-8E7A-3C1D2F4A6B85}
AppName=DeskNest
AppVersion={#AppVersion}
AppPublisher=DeskNest
AppPublisherURL=https://github.com/TOP-SHEBAMITMACHIM/desknest
DefaultDirName={localappdata}\Programs\DeskNest
PrivilegesRequired=lowest
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableWelcomePage=yes
DisableReadyPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputBaseFilename=DeskNestSetup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
SetupIconFile=..\assets\app.ico
UninstallDisplayName=DeskNest
UninstallDisplayIcon={app}\DeskNest.exe
CloseApplications=force
SetupLogging=yes

[Languages]
Name: "he"; MessagesFile: "compiler:Languages\Hebrew.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[CustomMessages]
he.Done=DeskNest פועל ויעלה אוטומטית עם Windows.%n%nתיקייה חדשה: לחיצה ימנית על שולחן העבודה > תיקייה מרחפת חדשה.%nהגדרות: לחיצה ימנית על תיקייה > הגדרות.
en.Done=DeskNest is running and starts with Windows.%n%nNew folder: right-click the desktop > New floating folder.%nSettings: right-click a folder > Settings.

[Files]
Source: "{#SrcDir}\DeskNest.exe"; DestDir: "{app}"; Flags: ignoreversion restartreplace

[InstallDelete]
; The exe's name before the rename.
Type: files; Name: "{app}\FloatingFolders.exe"

[Registry]
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: none; ValueName: "FloatingFolders"; Flags: deletevalue
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; ValueName: "DeskNest"; ValueData: """{app}\DeskNest.exe"""; Flags: uninsdeletevalue

[Run]
Filename: "{app}\DeskNest.exe"; Flags: nowait runasoriginaluser

[UninstallRun]
Filename: "{sys}\taskkill.exe"; Parameters: "/F /IM DeskNest.exe"; Flags: runhidden; RunOnceId: "StopApp"

[UninstallDelete]
Type: files; Name: "{app}\DeskNest.exe"

[Code]
procedure CurStepChanged(CurStep: TSetupStep);
var
  ResultCode: Integer;
begin
  // Replace a running copy (also the one from before the rename).
  if CurStep = ssInstall then begin
    Exec(ExpandConstant('{sys}\taskkill.exe'), '/F /IM DeskNest.exe', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
    Exec(ExpandConstant('{sys}\taskkill.exe'), '/F /IM FloatingFolders.exe', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
  end;
  if (CurStep = ssPostInstall) and not WizardSilent then
    WizardForm.FinishedLabel.Caption := CustomMessage('Done');
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  // The app removes these on a clean exit; taskkill doesn't give it the chance.
  if CurUninstallStep = usPostUninstall then begin
    RegDeleteKeyIncludingSubkeys(HKCU, 'Software\Classes\.ffolder');
    RegDeleteKeyIncludingSubkeys(HKCU, 'Software\Classes\FloatingFolders.NewFolder');
    RegDeleteKeyIncludingSubkeys(HKCU, 'Software\Classes\DesktopBackground\Shell\DeskNest');
  end;
end;
