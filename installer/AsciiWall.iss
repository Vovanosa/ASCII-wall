[Setup]
AppId={{20307F45-1493-41B7-93D6-FA3FD75958D3}
AppName=AsciiWall
AppVersion={#AppVersion}
AppPublisher=Volodymyr Mykhailiuk
AppPublisherURL=https://github.com/Vovanosa/ASCII-wall
AppSupportURL=https://github.com/Vovanosa/ASCII-wall/issues
AppCopyright=Copyright (c) 2026 AsciiWall contributors
DefaultDirName={localappdata}\Programs\AsciiWall
DefaultGroupName=AsciiWall
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64os
ArchitecturesInstallIn64BitMode=x64os
CloseApplications=yes
RestartApplications=no
SetupLogging=yes
UninstallLogging=yes
UninstallDisplayIcon={app}\asciiwall.exe
OutputDir=..\build\installer
OutputBaseFilename=AsciiWall-Setup-{#AppVersion}
SetupIconFile=..\src\asciiwall.ico
VersionInfoVersion={#AppVersion}.0
VersionInfoCompany=Volodymyr Mykhailiuk
VersionInfoDescription=ASCII animated desktop wallpaper
VersionInfoProductName=AsciiWall
VersionInfoProductVersion={#AppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Tasks]
Name: "startup"; Description: "Start AsciiWall on startup"; GroupDescription: "Windows startup:"; Flags: unchecked
Name: "desktopsettings"; Description: "Create an AsciiWall Settings shortcut on the desktop"; GroupDescription: "Additional shortcuts:"; Flags: unchecked

[Files]
Source: "..\dist\asciiwall.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\asciiwall.scr"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\settings.ini"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\scenes\campfire.lua"; DestDir: "{app}\scenes"; Flags: ignoreversion
Source: "..\dist\README.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\THIRD_PARTY_NOTICES.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\ABOUT.md"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\AsciiWall"; Filename: "{app}\asciiwall.exe"; WorkingDir: "{app}"
Name: "{autoprograms}\AsciiWall Settings"; Filename: "{app}\asciiwall.exe"; Parameters: "--settings"; WorkingDir: "{app}"
Name: "{autodesktop}\AsciiWall Settings"; Filename: "{app}\asciiwall.exe"; Parameters: "--settings"; WorkingDir: "{app}"; Tasks: desktopsettings

[Run]
Filename: "{app}\asciiwall.exe"; Description: "Launch AsciiWall now"; Flags: postinstall nowait skipifsilent

[Code]
const
  StartupConfigurationFailed = 10;

var
  StartupTaskDirectory: string;
  StartupConfigurationError: Boolean;

function RunAsciiWallHelper(Arguments: string): Boolean;
var
  ExitCode: Integer;
begin
  Result := False;
  if not Exec(ExpandConstant('{app}\asciiwall.exe'), Arguments, ExpandConstant('{app}'),
      SW_HIDE, ewWaitUntilTerminated, ExitCode) then
    Log(Format('Could not start AsciiWall %s: %s', [Arguments, SysErrorMessage(ExitCode)]))
  else if ExitCode <> 0 then
    Log(Format('AsciiWall %s returned exit code %d.', [Arguments, ExitCode]))
  else
    Result := True;
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  Arguments: string;
begin
  if CurStep <> ssPostInstall then Exit;
  if WizardIsTaskSelected('startup') then Arguments := '--install'
  else Arguments := '--uninstall';
  StartupConfigurationError := not RunAsciiWallHelper(Arguments);
  if StartupConfigurationError then
  begin
    Log('AsciiWall files were installed, but the Windows startup option could not be updated.');
    if not WizardSilent then
      SuppressibleMsgBox('AsciiWall files were installed, but the Windows startup option could not be updated. ' +
        'You can retry the change in AsciiWall Settings.', mbError, MB_OK, IDOK);
  end;
end;

function GetCustomSetupExitCode: Integer;
begin
  if StartupConfigurationError then Result := StartupConfigurationFailed else Result := 0;
end;

procedure CheckUninstallHelper(Arguments, FailureMessage: string);
begin
  if RunAsciiWallHelper(Arguments) then Exit;
  Log(FailureMessage);
  if UninstallSilent then Abort;
  if SuppressibleMsgBox(FailureMessage + #13#10#13#10 + 'Continue uninstalling AsciiWall?',
      mbError, MB_YESNO or MB_DEFBUTTON2, IDNO) <> IDYES then Abort;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep <> usUninstall then Exit;
  CheckUninstallHelper('--screensaver-uninstall', 'The previous Windows screensaver could not be restored.');
  CheckUninstallHelper('--quit', 'AsciiWall could not be asked to exit.');
  CheckUninstallHelper('--uninstall', 'The Windows startup entry could not be removed.');
end;

function StartupTargetsInstallDir(StartupCommand, InstallDir: string): Boolean;
var
  Executable: string;
begin
  Executable := RemoveQuotes(Trim(StartupCommand));
  Result := PathIsRooted(Executable) and
    PathSame(ExpandFileName(Executable), AddBackslash(InstallDir) + 'asciiwall.exe');
end;

function IsStartupEnabled: Boolean;
var
  StartupCommand: string;
begin
  Result := RegQueryStringValue(
    HKEY_CURRENT_USER,
    'Software\Microsoft\Windows\CurrentVersion\Run',
    'AsciiWall',
    StartupCommand
  ) and StartupTargetsInstallDir(StartupCommand, WizardDirValue);
end;

function StartupOptionSpecified: Boolean;
var
  Argument, Task, Tasks: string;
  I, Comma: Integer;
begin
  Result := False;
  for I := 1 to ParamCount do
  begin
    Argument := Lowercase(ParamStr(I));
    if Pos('/tasks=', Argument) = 1 then
    begin
      Result := True;
      Exit;
    end;
    if Pos('/mergetasks=', Argument) <> 1 then
      Continue;
    Tasks := RemoveQuotes(Copy(Argument, Length('/mergetasks=') + 1, Length(Argument)));
    while Tasks <> '' do
    begin
      Comma := Pos(',', Tasks);
      if Comma = 0 then Comma := Length(Tasks) + 1;
      Task := Trim(Copy(Tasks, 1, Comma - 1));
      Delete(Tasks, 1, Comma);
      if (Task = 'startup') or (Task = '!startup') or (Task = '*startup') then
      begin
        Result := True;
        Exit;
      end;
    end;
  end;
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  if (CurPageID = wpSelectTasks) and not PathSame(StartupTaskDirectory, WizardDirValue) and
     (WizardForm.TasksList.Items.Count > 0) then
  begin
    StartupTaskDirectory := WizardDirValue;
    if not StartupOptionSpecified then
    begin
      if IsStartupEnabled then WizardSelectTasks('startup')
      else WizardSelectTasks('!startup');
    end;
  end;
end;
