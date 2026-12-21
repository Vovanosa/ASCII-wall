$ErrorActionPreference = 'Stop'
$runner = (Resolve-Path scripts/check.ps1).Path
. $runner
$lua = $env:CHECK_LUA.Split(' ')
$windows = $env:CHECK_WINDOWS.Split(' ')
$all = ($lua + $windows) -join ' '

function Assert-Selection($Paths, $Expected) {
    $result = Get-CheckPlan $Paths $lua $windows
    $actual = $result.Suites -join ' '
    if ($actual -ne $Expected -or !$result.Reasons.Count) {
        throw "Selection for [$Paths] expected [$Expected], actual [$actual]"
    }
}

Assert-Selection @() ''
Assert-Selection 'README.md' ''
Assert-Selection 'src/settings/settings_ui.c' 'settings monitors'
Assert-Selection 'src/asciiwall.ico' 'settings monitors'
Assert-Selection 'src/settings/store_update.h' 'settings monitors store-update'
Assert-Selection 'src/host/windows_paths.h' 'settings registration monitors'
Assert-Selection 'src/host/main.c' 'monitors'
Assert-Selection 'dist/scenes/campfire.lua' 'scene settings monitors'
Assert-Selection 'src/discover/ants.lua' 'discover-nature settings monitors'
Assert-Selection @('tests/world.lua','tests/store_update.c') 'world store-update'
Assert-Selection @('README.md','src/discover/aquarium.lua','src/discover/hanoi.lua','tests/settings.c') 'hanoi discover-nature settings monitors'
Assert-Selection 'src/host/renderer.h' $all
Assert-Selection 'lua/lstate.h' $all
Assert-Selection 'src/discover/new.lua' $all
Assert-Selection 'Makefile' $all

# Simulate both Git queries without touching the user's index or working tree.
function Test-Discovery {
    function git {
        $script:LASTEXITCODE = 0
        if ($args[0] -eq 'diff' -and 'HEAD' -in $args -and '--no-renames' -in $args) {
            'tests/hanoi.lua'
        } elseif ($args[0] -eq 'ls-files' -and '--others' -in $args -and '--exclude-standard' -in $args) {
            'tests/monitors.c'
        } else { throw "Unexpected git arguments: $args" }
    }
    Assert-Selection @(Get-ChangedPaths) 'hanoi monitors'
}
Test-Discovery

# A private working directory keeps deliberate failures away from real test files and logs.
$fixture = Join-Path (Resolve-Path build).Path ("runner-" + [guid]::NewGuid().ToString('N'))
$null = New-Item -ItemType Directory -Path "$fixture/build","$fixture/tests"
try {
    Copy-Item build/lua-check.exe "$fixture/build/"
    Push-Location $fixture
    try {
        $env:CHECK_SUITE = 'hanoi'
        Set-Content Makefile 'build/lua-check.exe:' -Encoding Ascii
        Set-Content tests/hanoi.lua @(
            'print(string.rep("x", 9000)); for i=1,250 do print(i) end'
            'assert(2 == 3, "ring count expected 3, actual 2")'
        ) -Encoding Ascii
        $report = powershell.exe -NoProfile -ExecutionPolicy Bypass -File $runner
        if (!$LASTEXITCODE -or "$report" -notmatch 'hanoi.lua:2: ring count expected 3, actual 2' -or
            "$report" -notmatch 'make check CHECK_SUITE=hanoi' -or "$report" -notmatch '0 passed, 1 failed') {
            throw "Expected a failing assertion with rerun instructions, actual: $report"
        }
        $lines = Get-Content build/check/hanoi.log
        if ($lines.Count -gt 112 -or $lines[0] -cne ('x' * 4096) -or ($lines | Where-Object Length -gt 4096)) {
            throw 'Expected a truncated long line and a bounded suite log'
        }
        Set-Content tests/hanoi.lua 'assert(3 == 4)' -Encoding Ascii
        $report = powershell.exe -NoProfile -ExecutionPolicy Bypass -File $runner
        if (!$LASTEXITCODE -or "$report" -notmatch 'assert\(3 == 4\)') {
            throw "Expected the source condition for a plain assertion, actual: $report"
        }
        Set-Content tests/hanoi.lua 'assert(true)' -Encoding Ascii
        Set-Content build/check/hanoi.capture.png 'disposable'
        $report = powershell.exe -NoProfile -ExecutionPolicy Bypass -File $runner
        if ($LASTEXITCODE -or (Test-Path build/check/hanoi.*) -or (Test-Path build/check/build.log)) {
            throw "Successful rerun left scratch files or failed: $report"
        }
        Set-Content Makefile 'build/lua-check.exe: missing-input' -Encoding Ascii
        $report = powershell.exe -NoProfile -ExecutionPolicy Bypass -File $runner
        if (!$LASTEXITCODE -or "$report" -notmatch 'missing-input' -or "$report" -notmatch '1 blocked') {
            throw "Expected a blocked suite on build failure, actual: $report"
        }

        $env:CHECK_SUITE = ''
        Set-Content git-failure.ps1 @(
            'function git { $global:LASTEXITCODE = [int]($args[0] -eq $env:FAIL_GIT) }'
            '& $args[0] -Mode check-plan'
        ) -Encoding Ascii
        foreach ($query in 'diff','ls-files') {
            $env:FAIL_GIT = $query
            $report = powershell.exe -NoProfile -ExecutionPolicy Bypass -File git-failure.ps1 $runner
            if ($LASTEXITCODE -or !("$report".Contains("$all (full fallback:"))) {
                throw "Failed Git $query must select every suite: $report"
            }
        }

        # Drive the actual outer Makefile. A native failure must leave the
        # next suite runnable and the nested build must retain the chosen mode.
        $null = New-Item -ItemType Directory scripts
        Copy-Item $runner scripts/
        Copy-Item (Join-Path (Split-Path $runner) 'clean-temp.ps1') scripts/
        Copy-Item (Join-Path (Split-Path (Split-Path $runner)) 'Makefile') outer.mk
        Set-Content probe.c 'int main(void) { return STATUS; }' -Encoding Ascii
        Set-Content Makefile @(
            '.RECIPEPREFIX := >'
            'build/lua-check.exe:'
            'build/settings-check.exe build/monitors-check.exe:'
            '> @test "$(ENVIRONMENT)" = PROD'
            '> @gcc -DSTATUS=$(if $(findstring settings,$@),7,0) probe.c -o $@'
        ) -Encoding Ascii
        Set-Content build/check/monitors.log 'stale'
        $parameters = @('--no-print-directory','-f','outer.mk',"SHELL=$env:CHECK_SHELL",
                        'ENVIRONMENT=PROD','LUA_SUITES=hanoi','WINDOWS_SUITES=settings monitors','check-full')
        # Windows PowerShell treats make's expected nonzero stderr as an error record.
        try {
            $ErrorActionPreference = 'Continue'
            $report = make @parameters 2>&1
        } finally { $ErrorActionPreference = 'Stop' }
        if (!$LASTEXITCODE -or "$report" -notmatch 'FAIL settings expected exit 0, actual 7' -or
            "$report" -notmatch '2 passed, 1 failed' -or !(Test-Path build/check/settings.log) -or
            (Test-Path build/check/monitors.log)) {
            throw "Expected a mixed native run in PROD: $report"
        }
    } finally { Pop-Location }
} finally {
    if ((Split-Path $fixture) -eq (Resolve-Path build).Path -and (Split-Path $fixture -Leaf) -match '^runner-[a-f0-9]{32}$') {
        Remove-Item -LiteralPath $fixture -Recurse -Force
    }
}
Write-Host 'Runner checks passed: selection, Git discovery, assertion and build failures, log limit.'
