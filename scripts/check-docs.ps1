$ErrorActionPreference = 'Stop'
$root = (Get-Location).Path + '\'
$public = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
git -c core.quotePath=false ls-files --cached --others --exclude-standard | ForEach-Object { $null = $public.Add($_) }
if ($LASTEXITCODE) { throw 'Cannot list public files' }
$docs = @($public | Where-Object { $_ -match '\.md$|^dist/README.txt$' -and (Test-Path -LiteralPath $_) })
$local = @()
if (Test-Path -LiteralPath docs/local -PathType Container) {
    $local = @(Get-ChildItem docs/local -File -Filter '*.local.md' |
        Where-Object Name -ne 'CHECKPOINT.local.md' | ForEach-Object { "docs/local/$($_.Name)" })
}
if (Test-Path AGENTS.md) { $local += 'AGENTS.md' }
$targets = @{}
foreach ($line in Get-Content Makefile) {
    if ($line -match '^([\w./ -]+):(?!=)') {
        foreach ($target in $Matches[1].Split(' ')) { $targets[$target] = $true }
    }
}
$anchors = @{}
$issues = 0
function Report-DocIssue($Message) {
    Write-Host "$kind $file($number) $Message"
    $script:issues++
}

function Test-DocLink([string]$Link, [switch]$FromRoot) {
    if ($Link -match '^(https?:|mailto:|//)') { return }
    $parts = [uri]::UnescapeDataString($Link).Split('#',2)
    $target = $file
    if ($parts[0]) {
        $base = if ($FromRoot) { $root } else { Split-Path -Parent ($root + $file) }
        $full = [IO.Path]::GetFullPath([IO.Path]::Combine($base,$parts[0].Split('?')[0]))
        if (!$full.StartsWith($root,[StringComparison]::OrdinalIgnoreCase)) {
            Report-DocIssue 'link outside project'
            return
        }
        $target = $full.Substring($root.Length).Replace('\','/')
    }
    if (!(Test-Path -LiteralPath $target)) { Report-DocIssue "missing $target"; return }
    if ($kind -eq 'public' -and !$public.Contains($target) -and
        !($public | Where-Object { $_.StartsWith($target.TrimEnd('/') + '/') } | Select-Object -First 1)) {
        Report-DocIssue "private or wrong case $target"
        return
    }
    if ($parts[1] -and $anchors.Contains($target) -and !$anchors[$target].Contains($parts[1])) {
        Report-DocIssue "missing anchor $Link"
    }
}

# Stream each file once for headings and once for references. Skip historical logs.
foreach ($file in $docs + $local) {
    $ids = @{}
    $fence = $false
    foreach ($line in [IO.File]::ReadLines($root + $file)) {
        if ($line -match '^\s*~~~|^\s*```') { $fence = !$fence }
        if (!$fence -and $line -match '^#{1,6}\s+(.+)$') {
            $slug = ($Matches[1].Trim().ToLowerInvariant() -replace '[^\p{L}\p{N}_ -]','').Replace(' ','-')
            $id = $slug
            for ($n=1; $ids.Contains($id); $n++) { $id = "$slug-$n" }
            $ids[$id] = $true
        }
    }
    $anchors[$file] = $ids
}
foreach ($file in $docs + $local) {
    $kind = if ($file -in $local) { 'local' } else { 'public' }
    $number = 0
    foreach ($line in [IO.File]::ReadLines($root + $file)) {
        $number++
        foreach ($m in [regex]::Matches($line,'(?:\]\(\s*<?|(?:src|href)=["'']|^\s*\[[^\]]+\]:\s*<?)([^\s)>"'']+)')) {
            Test-DocLink $m.Groups[1].Value
        }
        foreach ($m in [regex]::Matches($line,'(?:^|\x60)(?:\.[\\/])?((?:scripts|src|tests|docs|dist)[\\/][\w./\\-]+\.(?:ps1|c|h|lua|png|gif|bmp|svg|ini|ico))(?=\x60|\s|$)')) {
            Test-DocLink $m.Groups[1].Value -FromRoot
        }
        foreach ($m in [regex]::Matches($line,'(?:^|\x60)make\s+([^\x60]+)')) {
            foreach ($word in $m.Groups[1].Value.Split(' ')) {
                if ($word -match '^[\w./-]+$' -and !$word.StartsWith('-') -and !$targets.Contains($word)) {
                    Report-DocIssue "unknown make target $word"
                }
            }
        }
        if ($line -match '\bmake clean\b(?!-temp).*(?:keeps|preserves|leaves intact).*(?:dist|executable|app)') {
            Report-DocIssue 'make clean removes the runnable app'
        }
    }
}
Write-Host "Docs: $($docs.Count) public, $($local.Count) local, $issues findings."
if ($issues) { exit 1 }
