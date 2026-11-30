param(
    [string]$BuildDirectory,
    [string]$DistDirectory,
    [string]$LocalMsix,
    [string]$PreviousSetup
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$version = (Get-Content -LiteralPath (Join-Path $root 'VERSION') -Raw).Trim()
if (-not $BuildDirectory) { $BuildDirectory = Join-Path $root 'build' }
& (Join-Path $PSScriptRoot 'verify-release.ps1') -BuildDirectory $BuildDirectory -DistDirectory $DistDirectory -Version $version

$bundle = Join-Path $root ("build\sandbox-$version-" + [guid]::NewGuid().ToString('N').Substring(0, 8))
$inputs = New-Item -Path (Join-Path $bundle 'Release files') -ItemType Directory -Force
$archives = @("AsciiWall-$version-windows-x64.zip", "installer\AsciiWall-Setup-$version.exe")
foreach ($name in $archives) {
    $source = Join-Path $BuildDirectory $name
    Copy-Item -LiteralPath @($source, "$source.sha256") -Destination $inputs.FullName
}
foreach ($release in @($LocalMsix, $PreviousSetup)) {
    if (-not $release) { continue }
    $item = Get-Item -LiteralPath $release
    if ($item.PSIsContainer -or (Test-Path -LiteralPath (Join-Path $inputs.FullName $item.Name))) {
        throw "Test input must be a uniquely named file: $release"
    }
    Copy-Item -LiteralPath $item.FullName -Destination $inputs.FullName
}

@"
AsciiWall $version clean Windows test

Use separate Sandbox sessions for the portable ZIP and Setup. Extract the ZIP
to a writable Sandbox folder with spaces in the path. Open the included Settings
shortcut, try Quiet Night, save, restart the app and check that the preset persists.

For Setup, try a fresh installation with startup left off. If an earlier Setup is
included, test the upgrade in a new session after changing a scene setting and the
startup preference. Verify settings persistence, opt-in startup, screen saver
launch and restoration, and uninstall. Use a disposable Windows 11 VM for MSIX
if package deployment is unavailable in Sandbox.

This configuration stages local files for offline testing. Use a networked,
disposable Windows installation to test SmartScreen on a browser download of
the published release.
"@ | Set-Content -LiteralPath (Join-Path $inputs.FullName 'Test checklist.txt') -Encoding ascii

$hostFolder = [Security.SecurityElement]::Escape($inputs.FullName)
$guestFolder = 'C:\AsciiWallRelease'
$configuration = Join-Path $bundle 'AsciiWall Clean Test.wsb'
@"
<Configuration>
  <Networking>Disable</Networking>
  <ClipboardRedirection>Disable</ClipboardRedirection>
  <MappedFolders>
    <MappedFolder>
      <HostFolder>$hostFolder</HostFolder>
      <SandboxFolder>$guestFolder</SandboxFolder>
      <ReadOnly>true</ReadOnly>
    </MappedFolder>
  </MappedFolders>
  <LogonCommand>
    <Command>explorer.exe $guestFolder</Command>
  </LogonCommand>
</Configuration>
"@ | Set-Content -LiteralPath $configuration -Encoding UTF8
Write-Output "Prepared the offline Windows Sandbox configuration at $configuration"
