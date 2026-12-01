param(
    [Parameter(Mandatory = $true)]
    [string]$MakeAppx,
    [string]$DistDirectory,
    [string]$IdentityName = 'AsciiWall.LocalPreview',
    [string]$Publisher = 'CN=AsciiWall local preview',
    [switch]$LocalUnsigned,
    [ValidateNotNullOrEmpty()]
    [string]$PublisherDisplayName
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$version = (Get-Content -LiteralPath (Join-Path $root 'VERSION') -Raw).Trim()
if ($version -notmatch '^\d+\.\d+\.\d+$') { throw "Invalid VERSION file: $version" }
if (-not $DistDirectory) { $DistDirectory = Join-Path $root 'dist' }
$dist = (Resolve-Path -LiteralPath $DistDirectory).ProviderPath
$packer = (Resolve-Path -LiteralPath $MakeAppx).ProviderPath
$output = Join-Path $root 'build\msix'
$stage = Join-Path $output ('stage-' + [guid]::NewGuid().ToString('N'))
$suffix = ''
if ($LocalUnsigned) {
    if ($PSBoundParameters.ContainsKey('IdentityName') -or $PSBoundParameters.ContainsKey('Publisher') -or
        $PSBoundParameters.ContainsKey('PublisherDisplayName')) {
        throw 'The local unsigned test package uses its own identity.'
    }
    $IdentityName = 'AsciiWall.LocalTest'
    $Publisher = 'CN=AsciiWall local test, OID.2.25.311729368913984317654407730594956997722=1'
    $suffix = '-local-test'
}
$archive = Join-Path $output "AsciiWall-$version-windows-x64$suffix.msix"
$assets = New-Item -Path (Join-Path $stage 'Assets') -ItemType Directory -Force

try {
    New-Item -Path (Join-Path $stage 'scenes') -ItemType Directory | Out-Null
    foreach ($file in @('asciiwall.exe', 'asciiwall.scr', 'settings.ini', 'README.txt',
                         'THIRD_PARTY_NOTICES.txt', 'scenes\campfire.lua')) {
        Copy-Item -LiteralPath (Join-Path $dist $file) -Destination (Join-Path $stage $file)
    }
    foreach ($file in @('LICENSE', 'ABOUT.md')) {
        Copy-Item -LiteralPath (Join-Path $root $file) -Destination $stage
    }

    [xml]$manifest = Get-Content -LiteralPath (Join-Path $root 'installer\AppxManifest.xml') -Raw
    $manifest.Package.Identity.SetAttribute('Name', $IdentityName)
    $manifest.Package.Identity.SetAttribute('Publisher', $Publisher)
    $manifest.Package.Identity.SetAttribute('Version', "$version.0")
    if ($PublisherDisplayName) {
        $manifest.Package.Properties.PublisherDisplayName = $PublisherDisplayName
    }
    $manifest.Save((Join-Path $stage 'AppxManifest.xml'))

    Add-Type -AssemblyName System.Drawing
    $iconPath = Join-Path $root 'src\asciiwall.ico'
    $logos = @(
        @{ Name = 'StoreLogo.png'; Size = 50 }
        @{ Name = 'Square44x44Logo.png'; Size = 44 }
        @{ Name = 'Square150x150Logo.png'; Size = 150 }
    )
    foreach ($logo in $logos) {
        $size = $logo.Size
        $icon = [System.Drawing.Icon]::new($iconPath, [System.Drawing.Size]::new($size, $size))
        $bitmap = [System.Drawing.Bitmap]::new($size, $size)
        $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
        try {
            $graphics.DrawIcon($icon, [System.Drawing.Rectangle]::new(0, 0, $size, $size))
            $bitmap.Save((Join-Path $assets.FullName $logo.Name), [System.Drawing.Imaging.ImageFormat]::Png)
        } finally {
            $graphics.Dispose()
            $bitmap.Dispose()
            $icon.Dispose()
        }
    }

    & $packer pack /d $stage /p $archive /o
    if ($LASTEXITCODE -ne 0) { throw "MakeAppx failed with exit code $LASTEXITCODE." }
    Write-Output "Created unsigned MSIX at $archive"
} finally {
    $resolvedStage = (Resolve-Path -LiteralPath $stage).ProviderPath
    $resolvedOutput = (Resolve-Path -LiteralPath $output).ProviderPath
    if ((Split-Path -Parent $resolvedStage) -ceq $resolvedOutput -and
        (Split-Path -Leaf $resolvedStage) -match '^stage-[0-9a-f]{32}$') {
        Remove-Item -LiteralPath $resolvedStage -Recurse -Force
    }
}
