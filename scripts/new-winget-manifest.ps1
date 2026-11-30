param([string]$Version)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if (-not $Version) { $Version = (Get-Content -LiteralPath (Join-Path $root 'VERSION') -Raw).Trim() }
if ($Version -notmatch '^\d+\.\d+\.\d+$') { throw "Invalid release version: $Version" }

$repository = 'Vovanosa/ASCII-wall'
$name = "AsciiWall-Setup-$Version.exe"
$url = "https://github.com/$repository/releases/download/v$Version/$name"
$headers = @{
    'Accept' = 'application/vnd.github+json'
    'User-Agent' = 'AsciiWall-WinGet-manifest'
}
try {
    $release = Invoke-RestMethod -Uri "https://api.github.com/repos/$repository/releases/tags/v$Version" -Headers $headers -TimeoutSec 30
} catch {
    if ($_.Exception.Response.StatusCode -eq [Net.HttpStatusCode]::NotFound) {
        throw "v$Version is not published on GitHub. Generate the manifests after the official Setup is available."
    }
    throw
}
if ($release.tag_name -cne "v$Version" -or $release.draft -or $release.prerelease) {
    throw "v$Version is not a published stable release."
}
$installer = @($release.assets | Where-Object { $_.name -ceq $name -and $_.browser_download_url -ceq $url })
if ($installer.Count -ne 1 -or $installer[0].digest -notmatch '^sha256:([0-9a-fA-F]{64})$') {
    throw "The release does not provide a SHA-256 digest for $name."
}
$digest = $Matches[1].ToUpperInvariant()

$identifier = 'VolodymyrMykhailiuk.AsciiWall'
$manifestVersion = '1.6.0'
$directory = Join-Path $root "build\winget\manifests\v\VolodymyrMykhailiuk\AsciiWall\$Version"
New-Item -Path $directory -ItemType Directory -Force | Out-Null

@"
PackageIdentifier: $identifier
PackageVersion: $Version
DefaultLocale: en-US
ManifestType: version
ManifestVersion: $manifestVersion
"@ | Set-Content -LiteralPath (Join-Path $directory "$identifier.yaml") -Encoding ascii

@"
PackageIdentifier: $identifier
PackageVersion: $Version
InstallerType: inno
Scope: user
Installers:
- Architecture: x64
  InstallerUrl: $url
  InstallerSha256: $digest
ManifestType: installer
ManifestVersion: $manifestVersion
"@ | Set-Content -LiteralPath (Join-Path $directory "$identifier.installer.yaml") -Encoding ascii

@"
PackageIdentifier: $identifier
PackageVersion: $Version
PackageLocale: en-US
Publisher: Volodymyr Mykhailiuk
PublisherUrl: https://github.com/Vovanosa
PublisherSupportUrl: https://github.com/$repository/issues
PackageName: AsciiWall
PackageUrl: https://github.com/$repository
License: MIT
LicenseUrl: https://github.com/$repository/blob/v$Version/LICENSE
ShortDescription: Interactive ASCII campfire wallpaper and screensaver for Windows.
Tags:
- ascii-art
- live-wallpaper
- screensaver
ManifestType: defaultLocale
ManifestVersion: $manifestVersion
"@ | Set-Content -LiteralPath (Join-Path $directory "$identifier.locale.en-US.yaml") -Encoding ascii

Write-Output "Created WinGet manifests at $directory"
