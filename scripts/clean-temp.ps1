param([switch]$Apply)
$ErrorActionPreference = 'Stop'

function Test-GeneratedFile([string]$Path) {
    # Never follow a junction, symlink or directory in place of a file.
    $current = '.'
    foreach ($part in $Path.Split('/')) {
        $current = Join-Path $current $part
        if (!(Test-Path -LiteralPath $current)) { return $false }
        $item = Get-Item -Force -LiteralPath $current
        if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) { return $false }
    }
    return !$item.PSIsContainer
}

function Clear-CheckCapture($Name, $Failed) {
    if ($Name -notmatch '^[a-z0-9-]+$') { throw 'Invalid capture name' }
    $path = "build/check/$Name.capture.png"
    if ((Test-GeneratedFile $path) -and (!$Failed -or (Get-Item -LiteralPath $path).Length -gt 2MB)) {
        Remove-Item -LiteralPath $path -ErrorAction Stop
    }
}

if ($MyInvocation.InvocationName -eq '.') { return }
$version = (Get-Content -LiteralPath VERSION -TotalCount 1).Trim()
if ($version -notmatch '^\d+\.\d+\.\d+$') { throw 'Invalid VERSION' }
$files = @(
    "app-$version.res.o", 'discover-previews.res.o', 'lua-check.exe',
    'settings-check.exe', 'registration-check.exe', 'monitors-check.exe',
    'store-update-check.exe', 'screensaver-check.exe', 'shortcut-check.exe',
    'scene-perf.exe', 'wallpaper-benchmark.exe',
    'settings-check.exe.mode', 'registration-check.exe.mode', 'monitors-check.exe.mode',
    'store-update-check.exe.mode', 'scene-perf.exe.mode'
)
$bytes = 0L
$count = 0
foreach ($file in $files) {
    $path = "build/$file"
    if (!(Test-GeneratedFile $path)) { continue }
    $size = (Get-Item -LiteralPath $path).Length
    if ($Apply) { Remove-Item -LiteralPath $path }
    else { Write-Host "$path ($size bytes)" }
    $bytes += $size
    $count++
}
if ($Apply) { Write-Host "Removed $count files, recovered $bytes bytes." }
else { Write-Host "Dry run: $count files, $bytes bytes. Run make clean-temp APPLY=1 to remove." }
