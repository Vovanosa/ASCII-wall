param(
    [Parameter(Mandatory)]
    [ValidateSet('Before', 'After')]
    [string]$Phase,
    [string]$Snapshot = (Join-Path (Split-Path -Parent $PSScriptRoot) 'build\store-upgrade-baseline.json')
)

$ErrorActionPreference = 'Stop'

function Get-RegisteredExecutable([string]$Value) {
    if (-not $Value) { return '' }
    if ($Value -match '^\s*"([^"]+)"') { $Value = $Matches[1] }
    return [Environment]::ExpandEnvironmentVariables($Value.Trim())
}

$package = Get-AppxPackage -Name 'VovaMykhailiuk.AsciiWall' |
    Where-Object SignatureKind -eq 'Store' | Sort-Object Version -Descending | Select-Object -First 1
if (-not $package) {
    throw 'Install AsciiWall from the Microsoft Store for this Windows user before running the upgrade check.'
}

if ($Phase -eq 'After') {
    $baseline = Get-Content -LiteralPath $Snapshot -Raw | ConvertFrom-Json
    if ($baseline.PackageFamily -ne $package.PackageFamilyName) {
        throw 'The installed package family differs from the baseline.'
    }
    if ([version]$package.Version -le [version]$baseline.Version) {
        throw "The recorded version is $($baseline.Version). Install a newer Store package before running the After check."
    }
}

# Packaged writes can overlay the regular per-user AppData files.
$userData = Join-Path $env:APPDATA 'AsciiWall'
$packageData = Join-Path $env:LOCALAPPDATA ("Packages\{0}\LocalCache\Roaming\AsciiWall" -f $package.PackageFamilyName)
$ini = $null
$presets = @{}
foreach ($directory in @($userData, $packageData)) {
    $settings = Join-Path $directory 'settings.ini'
    if (Test-Path -LiteralPath $settings -PathType Leaf) { $ini = $settings }
    $presetDirectory = Join-Path $directory 'Presets'
    if (Test-Path -LiteralPath $presetDirectory -PathType Container) {
        foreach ($file in Get-ChildItem -LiteralPath $presetDirectory -Filter '*.awpreset' -File) {
            $presets[$file.Name] = (Get-FileHash -LiteralPath $file.FullName).Hash
        }
    }
}

# Missing values mean the integration is off. Let the phase-specific checks report it.
$startupCommand = (Get-ItemProperty -LiteralPath 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run' `
    -Name AsciiWall -ErrorAction SilentlyContinue).AsciiWall
$saverSelection = (Get-ItemProperty -LiteralPath 'HKCU:\Control Panel\Desktop' `
    -Name 'SCRNSAVE.EXE' -ErrorAction SilentlyContinue).'SCRNSAVE.EXE'
$startup = (Get-RegisteredExecutable $startupCommand) -ieq (Join-Path $package.InstallLocation 'asciiwall.exe')
$manifest = Get-AppxPackageManifest -Package $package.PackageFullName
if ($manifest.SelectSingleNode("//*[local-name()='StartupTask' and @TaskId='AsciiWallStartup']")) {
    $probe = Start-Process -FilePath (Join-Path $package.InstallLocation 'asciiwall.exe') `
        -ArgumentList '--startup-status' -PassThru -Wait -WindowStyle Hidden
    if ($probe.ExitCode -notin 0,1) { throw 'Could not query the packaged startup task.' }
    $startup = $probe.ExitCode -eq 0
}
$saver = (Get-RegisteredExecutable $saverSelection) -ieq (Join-Path $package.InstallLocation 'asciiwall.scr')

if ($Phase -eq 'Before') {
    $missing = @(
        if (-not $startup) { 'Enable Run at Windows startup for the Store build.' }
        if (-not $saver) { 'Select the Store build as the Windows screensaver.' }
        if (-not $ini) { 'Save the Store build Settings to create settings.ini.' }
        if ($presets.Count -eq 0) { 'Save a named preset through Settings.' }
    )
    if ($missing.Count) { throw ($missing -join [Environment]::NewLine) }
    $snapshotPath = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Snapshot)
    [void][IO.Directory]::CreateDirectory((Split-Path -Parent $snapshotPath))
    [pscustomobject]@{
        PackageFamily = $package.PackageFamilyName
        Version = $package.Version.ToString()
        SettingsHash = (Get-FileHash -LiteralPath $ini).Hash
        Presets = @($presets.Keys | Sort-Object | ForEach-Object {
            [pscustomobject]@{ Name = $_; Hash = $presets[$_] }
        })
    } | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $snapshotPath -Encoding UTF8
    Write-Output "Captured Store version $($package.Version) in $snapshotPath"
    return
}

$failures = @(
    if (-not $startup) { 'Windows startup is not enabled for the upgraded Store app.' }
    if (-not $saver) { 'Windows screensaver selection does not point to the upgraded Store screensaver.' }
    if (-not $ini -or (Get-FileHash -LiteralPath $ini).Hash -ne $baseline.SettingsHash) {
        'The original settings.ini is missing or changed.'
    }
    foreach ($preset in $baseline.Presets) {
        if ($presets[$preset.Name] -ne $preset.Hash) {
            "Saved preset is missing or changed: $($preset.Name)"
        }
    }
)
if ($failures.Count) { throw ($failures -join [Environment]::NewLine) }
Write-Output "Verified settings, presets, startup, and screensaver selection from $($baseline.Version) to $($package.Version)."
