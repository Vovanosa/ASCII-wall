param([Parameter(Mandatory = $true)][string]$Compiler)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$compilerPath = (Resolve-Path -LiteralPath $Compiler).ProviderPath
$fixture = New-Item -Path (Join-Path $root ('build\installer-tasks-' + [guid]::NewGuid().ToString('N'))) -ItemType Directory -Force
$source = Get-Content -LiteralPath (Join-Path $root 'installer\AsciiWall.iss') -Raw -Encoding UTF8
$tasks = [regex]::Match($source, '(?ms)^\[Tasks\]\s*(.*?)^\[Files\]').Groups[1].Value.Trim()
$script = ($source -split '(?m)^\[Code\]', 2)[1]
$startupFunction = [regex]::new('(?s)function IsStartupEnabled: Boolean;.*?end;')
if (-not $tasks -or $startupFunction.Matches($script).Count -ne 1) {
    throw 'Could not find the installer task policy.'
}
$policy = $startupFunction.Replace($script, @'
function IsStartupEnabled: Boolean;
begin
  Result := ExpandConstant('{param:FixtureStartup|0}') = '1';
end;
'@)
$fixturePath = Join-Path $fixture.FullName 'TaskFixture.iss'
@"
[Setup]
AppName=AsciiWall task policy fixture
AppVersion=1.0
CreateAppDir=no
Uninstallable=no
PrivilegesRequired=lowest
OutputDir=$($fixture.FullName)
OutputBaseFilename=TaskFixture

[Tasks]
$tasks

[Code]
$policy
procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssInstall then
  begin
    if WizardIsTaskSelected('startup') then Log('ASC_TEST_STARTUP_ON')
    else Log('ASC_TEST_STARTUP_OFF');
    if WizardIsTaskSelected('desktopsettings') then Log('ASC_TEST_DESKTOP_ON')
    else Log('ASC_TEST_DESKTOP_OFF');
    Abort;
  end;
end;
"@ | Set-Content -LiteralPath $fixturePath -Encoding UTF8

& $compilerPath /Q $fixturePath
if ($LASTEXITCODE -ne 0) { throw "Fixture compilation failed. See $fixturePath." }

$setup = Join-Path $fixture.FullName 'TaskFixture.exe'
$cases = @(
    @{ Name = 'fresh'; Preference = 0; Option = ''; Expected = 'OFF/OFF' }
    @{ Name = 'keep-startup'; Preference = 1; Option = ''; Expected = 'ON/OFF' }
    @{ Name = 'enable-startup'; Preference = 0; Option = '/MERGETASKS=startup'; Expected = 'ON/OFF' }
    @{ Name = 'disable-startup'; Preference = 1; Option = '/MERGETASKS=!startup'; Expected = 'OFF/OFF' }
    @{ Name = 'merge-desktop'; Preference = 1; Option = '/MERGETASKS=desktopsettings'; Expected = 'ON/ON' }
    @{ Name = 'only-desktop'; Preference = 1; Option = '/TASKS=desktopsettings'; Expected = 'OFF/ON' }
    @{ Name = 'quoted-mixed-case'; Preference = 1; Option = '/MergeTasks="!StartUp,desktopsettings"'; Expected = 'OFF/ON' }
)
foreach ($case in $cases) {
    $log = Join-Path $fixture.FullName ($case.Name + '.log')
    $arguments = @('/VERYSILENT', '/SUPPRESSMSGBOXES', '/SP-', '/NORESTART',
        ('/LOG="' + $log + '"'), "/FixtureStartup=$($case.Preference)")
    if ($case.Option) { $arguments += $case.Option }
    $child = Start-Process -FilePath $setup -ArgumentList $arguments -WindowStyle Hidden -PassThru
    try {
        if (-not $child.WaitForExit(10000)) {
            $child.Kill()
            throw "Fixture timed out. See $log."
        }
    } finally { $child.Dispose() }

    $startup = Select-String -LiteralPath $log -Pattern 'ASC_TEST_STARTUP_(ON|OFF)' | Select-Object -First 1
    $desktop = Select-String -LiteralPath $log -Pattern 'ASC_TEST_DESKTOP_(ON|OFF)' | Select-Object -First 1
    if (-not $startup -or -not $desktop) { throw "Missing task selection result. See $log." }
    $selection = $startup.Matches[0].Groups[1].Value + '/' + $desktop.Matches[0].Groups[1].Value
    if ($selection -cne $case.Expected) { throw "Unexpected task selection $selection for $($case.Name). See $log." }
}
Write-Output "Verified $($cases.Count) installer task scenarios using the real Inno Setup checks."
