$ErrorActionPreference = 'Stop'
$root = (Get-Location).Path
$fixture = Join-Path $root ('build/maintenance-' + [guid]::NewGuid().ToString('N'))
$null = New-Item -ItemType Directory -Path $fixture
function Assert-Result($Condition, $Message) {
    if (!$Condition) { throw $Message }
}
Push-Location $fixture
try {
    $null = New-Item -ItemType Directory -Path build,dist,local-media,build/check,build/store,docs/local/history
    Set-Content VERSION '1.2.3'
    $keep = 'dist/asciiwall.exe','dist/asciiwall.scr','dist/settings.ini','docs/local/notes.local.md',
        '.env','local-media/sample.png','build/store/final.png','build/unknown.log',
        'build/check/settings.log','build/other.exe','source.c'
    foreach ($path in $keep) { Set-Content -LiteralPath $path 'keep' }
    Set-Content build/app-1.2.3.res.o 'remove'
    Set-Content build/lua-check.exe 'remove'
    Set-Content build/settings-check.exe.mode 'DEV'
    $clean = "$root/scripts/clean-temp.ps1"
    & $clean
    Assert-Result ((Test-Path build/lua-check.exe) -and (Test-Path build/app-1.2.3.res.o)) 'Dry run modified files'
    & $clean -Apply
    Assert-Result (!(Test-Path build/settings-check.exe.mode)) 'Environment stamp remains'
    Assert-Result (!(Test-Path build/lua-check.exe) -and !(Test-Path build/app-1.2.3.res.o)) 'Generated files remain'
    foreach ($path in $keep) { Assert-Result ((Get-Content -LiteralPath $path) -eq 'keep') "Changed $path" }
    $null = New-Item -ItemType Directory -Path redirect
    Set-Content build/lua-check.exe 'keep'
    $link = New-Item -ItemType Junction -Path redirect/build -Target "$fixture/build"
    try {
        Copy-Item VERSION redirect
        Push-Location redirect
        try { & $clean -Apply } finally { Pop-Location }
        Assert-Result (Test-Path build/lua-check.exe) 'Followed junction'
    } finally { [IO.Directory]::Delete($link.FullName) }

    . $clean
    $capture = 'build/check/settings.capture.png'
    Set-Content $capture 'failure'
    Clear-CheckCapture settings 1
    Assert-Result (Test-Path $capture) 'Lost failure capture'
    Clear-CheckCapture settings 0
    Assert-Result (!(Test-Path $capture)) 'Kept successful capture'
    [IO.File]::WriteAllBytes("$fixture/$capture",[byte[]]::new(2MB+1))
    Clear-CheckCapture settings 1
    Assert-Result (!(Test-Path $capture)) 'Unbounded capture'

    # Supply Git inventories without changing the repository or index.
    @'
function git {
    $global:LASTEXITCODE = 0
    if ('core.quotePath=false' -in $args) { 'README.md'; 'Makefile' }
    elseif ($args[0] -eq 'ls-files') { 'src/test.c'; 'draft.tmp'; 'big.png' }
    elseif ($args[0] -eq 'cat-file' -and $args[1] -eq '-s') { 50 }
    elseif ($args[0] -eq 'cat-file') { 'tok' + 'en = "hiddenIndexValue"' }
    elseif ('--cached' -in $args) { 'sample.c' }
}
& $args[0]
exit $LASTEXITCODE
'@ | Set-Content mock.ps1
    $null = New-Item -ItemType Directory -Path src
    Set-Content src/test.c ('pass' + 'word = "hiddenValue"; printf("C:\' + 'Users\privateName\demo");')
    Set-Content draft.tmp 'draft'
    [IO.File]::WriteAllBytes("$fixture/big.png",[byte[]]::new(512KB))
    $report = powershell.exe -NoProfile -ExecutionPolicy Bypass -File mock.ps1 "$root/scripts/audit.ps1"
    Assert-Result ($LASTEXITCODE -eq 1 -and "$report" -notmatch 'hidden|privateName') 'Audit status or redaction failed'
    foreach ($pattern in 'credential','personal path','debug output','draft or generated','binary growth','sample.c .*index.*credential') {
        Assert-Result ("$report" -match $pattern) "Missing audit diagnostic $pattern"
    }
    Set-Content Makefile 'test:'
    Set-Content README.md @('# Demo','[ok](#demo)','[bad](#gone)','![image](missing.png)','[local](docs/local/notes.local.md)','make obsolete')
    Set-Content docs/local/notes.local.md @('[ok](../../README.md#demo)','[bad](../../README.md#absent)','`dist/settings.ini`')
    Set-Content docs/local/history/log.local.md '[old](missing.txt)'
    $report = powershell.exe -NoProfile -ExecutionPolicy Bypass -File mock.ps1 "$root/scripts/check-docs.ps1"
    Assert-Result ($LASTEXITCODE -eq 1 -and "$report" -match '5 findings') "Docs regression: $report"
    foreach ($issue in 'missing anchor #gone','missing missing.png','private or wrong case docs/local/notes.local.md',
                       'unknown make target obsolete','missing anchor ../../README.md#absent') {
        Assert-Result ("$report".Contains($issue)) "Missing diagnostic $issue in $report"
    }
} finally {
    Pop-Location
    if ((Split-Path $fixture -Leaf) -match '^maintenance-[a-f0-9]{32}$' -and
        (Split-Path (Resolve-Path $fixture).Path) -eq "$root\build" -and !(Test-Path "$fixture/redirect/build")) {
        Remove-Item -LiteralPath $fixture -Recurse -Force
    }
}
Write-Host 'Maintenance checks passed: cleanup, junction, evidence, audit, docs.'
