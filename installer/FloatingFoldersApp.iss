; One-click installer for the standalone Floating Folders app (no Windhawk).
; Per-user: no admin prompt. Installs to %LOCALAPPDATA%\Programs, starts with
; Windows, and starts right away.
;
; Build: ISCC /DAppVersion=1.2.0 /DSrcDir=..\out FloatingFoldersApp.iss

#ifndef AppVersion
  #define AppVersion "1.3.0"
#endif
#ifndef SrcDir
  #define SrcDir "..\out"
#endif

[Setup]
AppId={{9B0C7E3A-5D61-4F2B-8E7A-3C1D2F4A6B85}
AppName=Floating Folders
AppVersion={#AppVersion}
AppPublisher=Floating Folders
DefaultDirName={localappdata}\Programs\Floating Folders
PrivilegesRequired=lowest
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableWelcomePage=yes
DisableReadyPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputBaseFilename=FloatingFoldersAppSetup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
SetupIconFile=..\assets\app.ico
UninstallDisplayName=Floating Folders
UninstallDisplayIcon={app}\FloatingFolders.exe
CloseApplications=force
SetupLogging=yes

[Languages]
Name: "he"; MessagesFile: "compiler:Languages\Hebrew.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[CustomMessages]
he.Done=התיקיות המרחפות פועלות ויעלו אוטומטית עם Windows.%n%nתיקייה חדשה: לחיצה ימנית על שולחן העבודה > חדש > תיקייה מרחפת.%nהגדרות: לחיצה ימנית על תיקייה > הגדרות.
en.Done=Floating Folders is running and starts with Windows.%n%nNew folder: right-click the desktop > New > Floating folder.%nSettings: right-click a folder > Settings.

[Files]
Source: "{#SrcDir}\FloatingFolders.exe"; DestDir: "{app}"; Flags: ignoreversion restartreplace

[Registry]
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; ValueName: "FloatingFolders"; ValueData: """{app}\FloatingFolders.exe"""; Flags: uninsdeletevalue

[Run]
Filename: "{app}\FloatingFolders.exe"; Flags: nowait runasoriginaluser

[UninstallRun]
Filename: "{sys}\taskkill.exe"; Parameters: "/F /IM FloatingFolders.exe"; Flags: runhidden; RunOnceId: "StopApp"

[UninstallDelete]
Type: files; Name: "{app}\FloatingFolders.exe"

[Code]
procedure CurStepChanged(CurStep: TSetupStep);
var
  ResultCode: Integer;
begin
  // Replace a running copy (update): stop it before files are copied.
  if CurStep = ssInstall then
    Exec(ExpandConstant('{sys}\taskkill.exe'), '/F /IM FloatingFolders.exe', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
  if (CurStep = ssPostInstall) and not WizardSilent then
    WizardForm.FinishedLabel.Caption := CustomMessage('Done');
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  // Remove the "New > Floating folder" entry (the app removes it on a clean
  // exit, but taskkill doesn't give it the chance).
  if CurUninstallStep = usPostUninstall then begin
    RegDeleteKeyIncludingSubkeys(HKCU, 'Software\Classes\.ffolder');
    RegDeleteKeyIncludingSubkeys(HKCU, 'Software\Classes\FloatingFolders.NewFolder');
  end;
end;
