#ifndef StageDir
  #error Specify /DStageDir with the path to build/plugins.
#endif
#define ModuleName "obs-rotaeno-gimbal"
#define Payload AddBackslash(StageDir) + ModuleName
#define Version GetVersionNumbersString(Payload + "\" + ModuleName + ".dll")
#define ReleaseVersion Copy(Version, 1, Len(Version) - 2)

[Setup]
AppId={{8F4C9E12-5B7A-4D3E-9A61-2E8B4C70D915}
AppName=RotaGimbal
AppVersion={#ReleaseVersion}
VersionInfoVersion={#Version}
DefaultDirName={commonappdata}\obs-studio\plugins\{#ModuleName}
DisableDirPage=yes
DisableProgramGroupPage=yes
UsePreviousAppDir=no
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
PrivilegesRequiredOverridesAllowed=commandline
MinVersion=10.0
OutputBaseFilename=RotaGimbal-{#ReleaseVersion}-Win64-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
CloseApplications=no
RestartApplications=no
LicenseFile=..\LICENSE

[Files]
Source: "{#Payload}\data\locale\en-US.ini"; DestDir: "{app}\data\locale"; Flags: ignoreversion
Source: "{#Payload}\data\locale\zh-CN.ini"; DestDir: "{app}\data\locale"; Flags: ignoreversion
Source: "{#Payload}\data\rota.effect"; DestDir: "{app}\data"; Flags: ignoreversion
Source: "{#Payload}\{#ModuleName}.dll"; DestDir: "{app}"; Flags: ignoreversion

[CustomMessages]
CloseOBS=Close OBS Studio, then try again.
CheckOBSFailed=Setup could not check whether OBS Studio is running.
NewerPlugin=A newer version of RotaGimbal is already installed.

[Code]
function CheckOBSClosed(): String;
var
  Locator, WMI, Processes: Variant;
begin
  Result := '';
  try
    Locator := CreateOleObject('WbemScripting.SWbemLocator');
    WMI := Locator.ConnectServer('.', 'root\CIMV2');
    Processes := WMI.ExecQuery('SELECT ProcessId FROM Win32_Process WHERE Name = ''obs64.exe''');
    if Processes.Count > 0 then
      Result := CustomMessage('CloseOBS');
  except
    Result := CustomMessage('CheckOBSFailed');
  end;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  InstalledVersion, PackageVersion: Int64;
begin
  Result := CheckOBSClosed();
  if Result <> '' then
    exit;
  if GetPackedVersion(ExpandConstant('{app}\{#ModuleName}.dll'), InstalledVersion) and
     StrToVersion('{#Version}', PackageVersion) and
     (ComparePackedVersion(InstalledVersion, PackageVersion) > 0) then
    Result := CustomMessage('NewerPlugin');
end;

function InitializeUninstall(): Boolean;
var
  Message: String;
begin
  Message := CheckOBSClosed();
  Result := Message = '';
  if not Result then
    SuppressibleMsgBox(Message, mbError, MB_OK, IDOK);
end;
