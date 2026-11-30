param(
    [string]$BuildDirectory,
    [string]$DistDirectory,
    [string]$Version,
    [string]$ShortcutChecker
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if (-not $BuildDirectory) { $BuildDirectory = Join-Path $root 'build' }
if (-not $DistDirectory) { $DistDirectory = Join-Path $root 'dist' }
if (-not $Version) { $Version = (Get-Content -LiteralPath (Join-Path $root 'VERSION') -Raw).Trim() }
if ($Version -notmatch '^\d+\.\d+\.\d+$') { throw "Invalid release version: $Version" }

function Confirm-Checksum([string]$Path) {
    $sidecar = (Get-Content -LiteralPath "$Path.sha256" -Raw).TrimEnd()
    if ($sidecar -notmatch '^([0-9a-fA-F]{64})  (.+)$') { throw "Invalid checksum file for $Path" }
    $expectedHash = $Matches[1]
    if ($Matches[2] -cne (Split-Path -Leaf $Path)) { throw "Checksum refers to a different file: $Path" }
    if ((Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash -ine $expectedHash) {
        throw "Checksum mismatch for $Path"
    }
}

$zipPath = Join-Path $BuildDirectory "AsciiWall-$Version-windows-x64.zip"
$setupPath = Join-Path $BuildDirectory "installer\AsciiWall-Setup-$Version.exe"
Confirm-Checksum $zipPath
Confirm-Checksum $setupPath

$installer = Get-Item -LiteralPath $setupPath
$expectedVersion = [version]"$Version.0"
$metadata = $installer.VersionInfo
$fileVersion = [version]::new($metadata.FileMajorPart, $metadata.FileMinorPart, $metadata.FileBuildPart, $metadata.FilePrivatePart)
if ($fileVersion -ne $expectedVersion -or ([string]$metadata.ProductName).Trim() -cne 'AsciiWall') {
    throw "Unexpected installer metadata for $setupPath"
}

Add-Type -AssemblyName System.IO.Compression.FileSystem
$payload = [ordered]@{
    'asciiwall.exe'           = Join-Path $DistDirectory 'asciiwall.exe'
    'asciiwall.scr'           = Join-Path $DistDirectory 'asciiwall.scr'
    'settings.ini'            = Join-Path $DistDirectory 'settings.ini'
    'README.txt'              = Join-Path $DistDirectory 'README.txt'
    'THIRD_PARTY_NOTICES.txt' = Join-Path $DistDirectory 'THIRD_PARTY_NOTICES.txt'
    'scenes/campfire.lua'     = Join-Path $DistDirectory 'scenes\campfire.lua'
    'ABOUT.md'                = Join-Path $root 'ABOUT.md'
    'LICENSE'                 = Join-Path $root 'LICENSE'
    'AsciiWall Settings.lnk'  = $null
}

$archive = [IO.Compression.ZipFile]::OpenRead((Resolve-Path -LiteralPath $zipPath).ProviderPath)
try {
    $entryNames = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach ($entry in $archive.Entries) {
        if (-not $entryNames.Add($entry.FullName)) { throw "Duplicate ZIP entry: $($entry.FullName)" }
    }
    if (-not $entryNames.SetEquals([string[]]@($payload.Keys))) { throw 'Unexpected ZIP file list.' }
    foreach ($name in $payload.Keys) {
        $entry = $archive.GetEntry($name)
        if (-not $payload[$name]) {
            if ($entry.Length -eq 0) { throw "Empty ZIP entry: $name" }
            continue
        }
        $stream = $entry.Open()
        try {
            $entryHash = (Get-FileHash -InputStream $stream -Algorithm SHA256).Hash
        } finally { $stream.Dispose() }
        if ($entryHash -ine (Get-FileHash -LiteralPath $payload[$name] -Algorithm SHA256).Hash) {
            throw "Packaged file differs from its source: $name"
        }
    }
    if ($ShortcutChecker) {
        $checker = (Resolve-Path -LiteralPath $ShortcutChecker).ProviderPath
        $relocated = New-Item -Path (Join-Path $BuildDirectory ('Portable check ' + [guid]::NewGuid().ToString('N'))) -ItemType Directory
        $shortcut = Join-Path $relocated.FullName 'AsciiWall Settings.lnk'
        $executable = Join-Path $relocated.FullName 'asciiwall.exe'
        try {
            [IO.Compression.ZipFileExtensions]::ExtractToFile($archive.GetEntry('AsciiWall Settings.lnk'), $shortcut)
            [IO.Compression.ZipFileExtensions]::ExtractToFile($archive.GetEntry('asciiwall.exe'), $executable)
            & $checker $shortcut
            if ($LASTEXITCODE -ne 0) { throw 'The relocated Settings shortcut did not pass verification.' }
        } finally {
            foreach ($path in @($shortcut, $executable)) {
                if (Test-Path -LiteralPath $path -PathType Leaf) { Remove-Item -LiteralPath $path -Force }
            }
            Remove-Item -LiteralPath $relocated.FullName
        }
    }
} finally { $archive.Dispose() }

Write-Output "Verified checksums, installer metadata, and ZIP payload for AsciiWall $Version."
