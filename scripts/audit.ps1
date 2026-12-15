$ErrorActionPreference = 'Stop'
$script:issues = 0
function Report-Finding($Reason) {
    # Never echo source lines or suspicious names.
    Write-Host "Review $label ($origin): $Reason"
    $script:issues++
}

function Test-AuditText([string]$Text) {
    if ($Text -match '(?im)-----BEGIN (?:[\w ]+ )?PRIVATE KEY-----|\b(?:gh[pousr]_|github_pat_|sk-|AKIA)[a-z0-9_-]{12,}|\bBearer\s+[a-z0-9._-]{12,}|://[^/\s:]+:[^/\s@]+@|(?:password|passwd|secret|token|api[_-]?key|connectionstring)["'']?\s*[:=]\s*["'']?[^\s"''$<]{4,}') {
        Report-Finding 'possible credential'
    }
    if ($Text -match '(?i)[a-z]:[\\/]+Users[\\/]+(?!Public\b|Default\b|<)|/(?:home|Users)/[a-z0-9_-]+/') {
        Report-Finding 'personal path'
    }
    if ($path -match '\.(c|h|lua|js)$' -and $path -notmatch '^tests/' -and $Text -match '(?im)\b(?:OutputDebugString[AW]?|DebugBreak|printf|print|console\.log)\s*\(|\bfprintf\s*\(\s*stderr') {
        Report-Finding 'debug output'
    }
}

function Invoke-Audit($Path, $Origin) {
    $label = $path
    if ($path -match '[^a-z0-9_./ -]|(?:secret|password|token|api[-_]?key|ghp_|github_pat_|sk-|AKIA|Users/|home/)') {
        $label = '[redacted filename]'
        Report-Finding 'unusual or sensitive filename'
    }
    if ($path.StartsWith('"')) { return }
    if ($path -match '(^|/)(\.env(?!\.example$)|id_rsa|credentials|local-media/|AGENTS\.md|PLAN-ARCHIVE\.md|build/)|\.local\.md$|draft|\.(pem|key|pfx|p12|log|tmp|bak|obj|o|pdb|exe|scr|zip|msix)$|~$') {
        Report-Finding 'private, draft or generated file'
    }
    if ($origin -eq 'index') {
        $size = git cat-file -s ":$path"
        if ($LASTEXITCODE) { throw 'Cannot inspect index' }
        $size = [long]$size
    } else {
        $item = Get-Item -LiteralPath $path -Force
        if ($item.PSIsContainer -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            Report-Finding 'non-regular file'
            return
        }
        $size = $item.Length
    }
    if ($path -match '\.(png|gif|bmp|ico|jpg|jpeg|bin|res|webp|wav|mp4)$') {
        $old = 0
        if ($origin -ne 'untracked' -and (git ls-tree HEAD -- ":(literal)$path")) {
            $old = [long](git cat-file -s "HEAD:$path")
        }
        if ($size - $old -ge 512KB -or ($old -and $size -gt 1.5*$old -and $size - $old -gt 64KB)) {
            Report-Finding "binary growth $old -> $size bytes"
        }
        return
    }
    if ($size -gt 2MB) { Report-Finding 'large file, content unchecked'; return }
    if ($path -notmatch '\.(md|txt|c|h|lua|ps1|svg|rc|manifest|ini|iss|json|ya?ml|xml|example)$|^(Makefile|LICENSE|VERSION|\.gitignore)$') {
        Report-Finding 'unknown file type'
    }
    if ($origin -eq 'index') { $body = (git cat-file blob ":$path") -join [Environment]::NewLine }
    else { $body = Get-Content -Raw -LiteralPath $path -Encoding UTF8 }
    if ($body -match '\x00') { Report-Finding 'unexpected binary data'; return }
    Test-AuditText $body
}

if ($MyInvocation.InvocationName -eq '.') { return }
$count = 0
foreach ($origin in 'index','working','untracked') {
    $paths = switch ($origin) {
        index { git diff --cached --no-renames --name-only --diff-filter=ACMT HEAD -- }
        working { git -c core.safecrlf=false diff --no-renames --name-only --diff-filter=ACMTU -- }
        untracked { git ls-files --others --exclude-standard -- }
    }
    if ($LASTEXITCODE) { throw 'Git discovery failed' }
    foreach ($path in $paths) {
        $count++
        try { Invoke-Audit $path $origin } catch { throw "Cannot inspect file number $count" }
    }
}
Write-Host "Audit: $count file versions, $issues findings."
if ($issues) { exit 1 }
