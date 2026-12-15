param([ValidateSet('check','check-plan','check-full')][string]$Mode = 'check')
. "$PSScriptRoot/clean-temp.ps1"

# Make supplies the same ordered lists used by test and test-windows.
function Get-ChangedPaths {
    # Separate deletions and additions so a rename covers both sides.
    $tracked = git diff --no-ext-diff --no-renames --name-only HEAD -- 2>$null
    if ($LASTEXITCODE) { throw 'cannot compare with HEAD' }
    $new = git ls-files --others --exclude-standard -- 2>$null
    if ($LASTEXITCODE) { throw 'cannot list untracked files' }
    @($tracked) + @($new) | Where-Object { $_ }
}

function Get-CheckPlan($Paths, $Lua, $Windows) {
    $all = $Lua + $Windows
    $selected = @{}
    $reasons = [ordered]@{}
    $integration = 'settings','monitors'
    foreach ($path in $Paths) {
        $reason = $path
        $suites = switch -Regex ($path) {
            '^(?:[^/]+\.md|docs/.*\.md|dist/README\.txt)$' {
                $reason = 'docs: review links and examples'; break
            }
            '^tests/([^/]+)\.lua$' {
                if ($Lua -contains $Matches[1]) { $Matches[1]; break }
                $all; break
            }
            '^tests/(settings|registration|monitors|store_update)\.c$' {
                $Matches[1].Replace('_','-'); break
            }
            '^dist/scenes/campfire\.lua$' { 'scene'; $integration; break }
            '^src/discover/([^/]+)\.lua$' {
                $name = $Matches[1]
                if ($name -in 'ants','aquarium') { $name = 'discover-nature' }
                if ($Lua -contains $name) { $name; $integration } else { $all }
                break
            }
            '^src/host/windows_(registration|paths)\.[ch]$' { 'registration'; $integration; break }
            '^src/settings/store_update\.[ch]$' { 'store-update'; $integration; break }
            '^src/host/(main|wallpaper_audio)\.c$' { 'monitors'; break }
            '^src/(settings/[^/]+|host/(monitors|legacy_visualizer|live_weather|wallpaper_audio)|discover/(discover|puff|weather_data|weather_map|resources|bouquet_render))\.[ch]$' {
                $reason = 'native integration'; $integration; break
            }
            '^(src/.*\.(ico|bmp|res|bin|svg|rc|manifest)|scripts/build-icon\.ps1)$' {
                $reason = 'resources: also verify artwork and sizes'; $integration; break
            }
            '^(lua/|src/host/(renderer|scene_runtime)\.[ch]$)' {
                $reason = 'shared runtime: compare performance separately'; $all; break
            }
            default {
                if (!$fallback) { $fallback = "full fallback: $path" }
                $reason = $fallback
                $all
            }
        }
        foreach ($suite in $suites) { $selected[$suite] = $true }
        $reasons[$reason] = $true
    }
    if (!$reasons.Count) { $reasons['clean tree'] = $true }
    [pscustomobject]@{
        Suites = @($all | Where-Object { $selected[$_] })
        Reasons = @(if ($fallback) { $fallback }; $reasons.Keys | Where-Object { $_ -ne $fallback })
    }
}

function Invoke-LoggedCommand($Program, $Arguments, $Log) {
    # Stream output, retaining the first diagnostics and a bounded tail.
    if (!(Get-Command $Program -CommandType Application -ErrorAction SilentlyContinue)) {
        Set-Content -LiteralPath $Log -Value "Missing executable: $Program"
        Write-Host "Missing executable: $Program"
        return 127
    }
    $ErrorActionPreference = 'Continue'
    $tail = [Collections.Generic.Queue[string]]::new()
    $first = [Collections.Generic.List[string]]::new()
    $diagnostic = $null
    & $Program @Arguments 2>&1 | ForEach-Object {
        $line = [string]$_
        if ($line.Length -gt 4096) { $line = $line.Substring(0,4096) }
        if (!$diagnostic -and $line -match 'error:|failed|assertion|\.lua:\d+:|expected') {
            $diagnostic = $line
        }
        if ($first.Count -lt 12) { $first.Add($line) }
        else {
            if ($tail.Count -eq 100) { $null = $tail.Dequeue() }
            $tail.Enqueue($line)
        }
    }
    $code = $LASTEXITCODE
    $lines = $first.ToArray() + $tail.ToArray()
    if ($diagnostic -and $diagnostic -notin $lines) { $lines[12] = $diagnostic }
    if (!$code) {
        if (Test-GeneratedFile $Log) { Remove-Item -LiteralPath $Log -ErrorAction Stop }
        return 0
    }
    Set-Content -LiteralPath $Log -Value $lines -Encoding UTF8 -ErrorAction Stop
    if ($code) {
        if (!$diagnostic) { $diagnostic = $lines | Select-Object -Last 1 }
        if ($diagnostic) {
            Write-Host $diagnostic.Substring(0,[Math]::Min(400,$diagnostic.Length))
            # Lua's default assertion message omits the condition.
            if ($diagnostic -match '(tests[/\\][\w-]+\.lua):(\d+): assertion failed!') {
                $source = $Matches[1]
                $number = [int]$Matches[2]
                if (Test-Path -LiteralPath $source) {
                    $line = Get-Content -LiteralPath $source -TotalCount $number | Select-Object -Last 1
                    if ($line) { Write-Host "Expected true, actual false/nil: $($line.Trim().Substring(0,[Math]::Min(240,$line.Trim().Length)))" }
                }
            }
        }
    }
    return $code
}

if ($MyInvocation.InvocationName -eq '.') { return }
$ErrorActionPreference = 'Stop'
$timer = [Diagnostics.Stopwatch]::StartNew()
if (!$env:CHECK_LUA -or !$env:CHECK_WINDOWS) { throw 'Run make check from the project root.' }
$lua = $env:CHECK_LUA.Split(' ')
$windows = $env:CHECK_WINDOWS.Split(' ')
$all = $lua + $windows
$suites = $all
$reasons = 'explicit full run'
$rerun = 'make check-full'
if ($Mode -ne 'check-full') {
    if ($env:CHECK_SUITE) {
        if ($env:CHECK_SUITE -notin $all) { throw "Unknown CHECK_SUITE. Choose from $all" }
        $suites = @($env:CHECK_SUITE)
        $reasons = 'explicit suite'
        $rerun = "make check CHECK_SUITE=$suites"
    } else {
        try { $paths = @(Get-ChangedPaths) } catch { $paths = $null; $reasons = "full fallback: $_" }
        if ($null -ne $paths) {
            $plan = Get-CheckPlan $paths $lua $windows
            $suites = $plan.Suites
            $reasons = $plan.Reasons
        }
    }
}
$why = @($reasons | Select-Object -First 3) -join ', '
if (@($reasons).Count -gt 3) { $why += " (+$($reasons.Count - 3) more)" }
Write-Host "Selected $($suites.Count): $suites ($why)"
if ($Mode -eq 'check-plan') { exit 0 }

$passed = $failed = 0
if ($suites.Count) {
    $null = New-Item -ItemType Directory -Force build/check
    $targets = foreach ($suite in $suites) {
        if ($suite -in $lua) { 'build/lua-check.exe' } else { "build/$suite-check.exe" }
    }
    $buildArgs = @('--no-print-directory', "SHELL=$env:CHECK_SHELL") + @($targets | Select-Object -Unique)
    $code = Invoke-LoggedCommand make $buildArgs 'build/check/build.log'
    if ($code) {
        Write-Host "Build failed: expected exit 0, actual $code. See build/check/build.log. Rerun: $rerun"
        Write-Host "0 passed, 0 failed, $($suites.Count) blocked in $($timer.ElapsedMilliseconds) ms"
        exit $code
    }
    foreach ($suite in $suites) {
        $program = "./build/$suite-check.exe"
        $arguments = @()
        if ($suite -in $lua) { $program = './build/lua-check.exe'; $arguments = @("tests/$suite.lua") }
        $log = "build/check/$suite.log"
        $code = Invoke-LoggedCommand $program $arguments $log
        Clear-CheckCapture $suite $code
        if ($code) {
            $failed++
            Write-Host "FAIL $suite expected exit 0, actual $code. See $log. Rerun: make check CHECK_SUITE=$suite"
        } else { $passed++ }
    }
}
Write-Host "$passed passed, $failed failed in $($timer.ElapsedMilliseconds) ms"
if ($failed) { exit 1 }
