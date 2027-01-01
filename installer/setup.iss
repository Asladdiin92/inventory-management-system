; Inno Setup 6 Installer Script — Inventory Management System
; Build with:
;   ISCC.exe /DAppVersion=1.0.0 /DStageDir=staging\installer /DOutputDir=dist installer\setup.iss
; Optional code-signing (when certificate is configured in CI):
;   ISCC.exe /DAppVersion=1.0.0 /DSignToolName=mySign ...

#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif
#ifndef StageDir
  #define StageDir "..\staging\installer"
#endif
#ifndef OutputDir
  #define OutputDir "..\dist"
#endif

#define AppName "Inventory Management System"
#define AppShortName "InventoStore"
#define AppPublisher "Asladdiin Abduqaadir"
#define AppURL "https://github.com/Asladdiin92/inventory-management-system"
#define AppExeName "inventory-gui.exe"

[Setup]
AppId={{8F5B1E62-7C2A-4D91-9A34-5D2E7F4B1027}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} v{#AppVersion}
AppPublisher={#AppPublisher}
AppPublisherURL={#AppURL}
AppSupportURL={#AppURL}/issues
AppUpdatesURL={#AppURL}/releases
DefaultDirName={autopf}\{#AppName}
DefaultGroupName={#AppName}
AllowNoIcons=yes
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
OutputDir={#OutputDir}
OutputBaseFilename=Inventory-Management-Setup-v{#AppVersion}
SetupIconFile=..\resources\app.ico
UninstallDisplayIcon={app}\{#AppExeName}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
DisableProgramGroupPage=auto
CloseApplications=yes
#ifdef SignToolName
SignTool={#SignToolName}
SignedUninstaller=yes
#endif

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Dirs]
; Separate user business data directory (preserved across upgrades and uninstall!)
Name: "{localappdata}\{#AppShortName}"; Flags: uninsneveruninstall
Name: "{localappdata}\{#AppShortName}\backups"; Flags: uninsneveruninstall
Name: "{localappdata}\{#AppShortName}\reports"; Flags: uninsneveruninstall

[Files]
Source: "{#StageDir}\inventory-gui.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#StageDir}\inventory.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#StageDir}\app.ico"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#StageDir}\default-settings.dat"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#StageDir}\README.md"; DestDir: "{app}"; Flags: ignoreversion isreadme
Source: "{#StageDir}\USER_GUIDE.md"; DestDir: "{app}"; Flags: ignoreversion
; Bundle any runtime DLLs placed in staging (usually none because binaries are statically linked)
Source: "{#StageDir}\*.dll"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#AppExeName}"; IconFilename: "{app}\app.ico"
Name: "{group}\{#AppName} (CLI)"; Filename: "{app}\inventory.exe"; IconFilename: "{app}\app.ico"
Name: "{group}\User Guide"; Filename: "{app}\USER_GUIDE.md"
Name: "{group}\Open Data Folder"; Filename: "{localappdata}\{#AppShortName}"
Name: "{group}\{cm:UninstallProgram,{#AppName}}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExeName}"; IconFilename: "{app}\app.ico"; Tasks: desktopicon

[Run]
Filename: "{app}\{#AppExeName}"; Description: "{cm:LaunchProgram,{#StringChange(AppName, '&', '&&')}}"; Flags: nowait postinstall skipifsilent

[Code]
// Automatically back up existing user business records before upgrading
function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  DataDir, BackupDir, Stamp, SrcFile, DstFile: String;
  FindRec: TFindRec;
begin
  Result := '';
  DataDir := ExpandConstant('{localappdata}\{#AppShortName}');
  if FileExists(DataDir + '\inventory.dat') then
  begin
    Stamp := GetDateTimeString('yyyymmdd_hhnnss', '-', ':');
    BackupDir := DataDir + '\backups\pre_upgrade_' + Stamp;
    if ForceDirectories(BackupDir) then
    begin
      if FindFirst(DataDir + '\*.dat', FindRec) then
      begin
        try
          repeat
            SrcFile := DataDir + '\' + FindRec.Name;
            DstFile := BackupDir + '\' + FindRec.Name;
            FileCopy(SrcFile, DstFile, False);
          until not FindNext(FindRec);
        finally
          FindClose(FindRec);
        end;
      end;
    end;
  end;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usPostUninstall then
  begin
    if not UninstallSilent then
    begin
      MsgBox(
        'Inventory Management System has been uninstalled.' + #13#10 + #13#10 +
        'Your business data and backups were KEPT SAFE at:' + #13#10 +
        ExpandConstant('{localappdata}\{#AppShortName}') + #13#10 + #13#10 +
        'If you reinstall or upgrade later, your records will load automatically.',
        mbInformation, MB_OK
      );
    end;
  end;
end;
