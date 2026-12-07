# Builds the GBA game (gba\christmas_park.gba). Windows version of build.sh - keep them doing the same thing.
#   .\build.ps1                          build
#   .\build.ps1 -Run                     build, then open the ROM in mGBA
#   .\build.ps1 -Dev                     build the dev ROM (gba\christmas_park_dev.gba, in build_dev\, with -DSB_DEV)
#   .\build.ps1 -Dev -Scenario <name>    dev ROM that boots straight into a scenario (e.g. intro, handover0, tour, or a game: sled)
#   .\build.ps1 -Dev -Scenario <name> -Player <name>   ... played as that character (default Billy; adam/charly ignore it)
#   .\build.ps1 -Dev -Run                build the dev ROM, then open it in mGBA (-Scenario, -Player and -Run can be combined)
#   .\build.ps1 -UserFlags "<flags>"     extra compiler flags, for this build only (with -Dev too):
#                                        .\build.ps1 -Dev -UserFlags "-DSBT_MAP_PRESENTS=3"   (every switch: include\sb_test_flags.h)
#   .\build.ps1 -All                     build both ROMs from the same code: the gift ROM, then the dev ROM (what CI
#                                        runs; takes no other options, and refuses USERFLAGS so the gift ROM is the real one)
#   .\build.ps1 -Clean                   delete build output (normal and dev)
# $env:USERFLAGS still works (-UserFlags wins), but it stays set for every later build in that window. A normal
# build with extra flags prints a warning: that ROM is a test build, not the gift.
# Needs devkitPro (with the gba-dev packages) in C:\devkitPro and Python 3 in PATH. See README.
param([switch]$Run, [switch]$Clean, [switch]$All, [switch]$Dev, [string]$Scenario = '', [string]$Player = '', [string]$UserFlags = '')
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot

if ($PSScriptRoot -match ' ') {
    Write-Host "The folder path has a space in it ($PSScriptRoot) and the build tools can't handle that."
    Write-Host 'Give the project folder a drive letter and build from there, for example:'
    Write-Host ('  subst G: "' + (Split-Path $PSScriptRoot -Parent) + '"')
    Write-Host '  G:\gba\build.ps1'
    exit 1
}

$dkp = if ($env:DEVKITPRO_WIN) { $env:DEVKITPRO_WIN } else { 'C:\devkitPro' }
$make = Join-Path $dkp 'msys2\usr\bin\make.exe'
if (-not (Test-Path $make)) { Write-Host "devkitPro not found in $dkp (see README: GBA game setup)"; exit 1 }
if (-not (Test-Path 'butano\butano\butano.mak')) {
    # git prints progress on stderr. With 'Stop', Windows PowerShell 5.1 can treat that as a fatal error, so relax it here.
    $ErrorActionPreference = 'Continue'
    git submodule update --init
    $ErrorActionPreference = 'Stop'
    if (-not (Test-Path 'butano\butano\butano.mak')) { Write-Host 'Could not download the Butano engine (git submodule update --init failed).'; exit 1 }
}

# devkitPro's tools expect these MSYS-style paths.
if (-not $env:DEVKITPRO) { $env:DEVKITPRO = '/opt/devkitpro' }
if (-not $env:DEVKITARM) { $env:DEVKITARM = '/opt/devkitpro/devkitARM' }
$env:PATH = "$dkp\msys2\usr\bin;$dkp\devkitARM\bin;$dkp\tools\bin;$env:PATH"

$python = $null
# Windows ships fake 'python'/'python3' shortcuts that only open the Microsoft Store, so check that each one really runs.
foreach ($candidate in 'python', 'python3', 'py') {
    if (-not (Get-Command $candidate -ErrorAction SilentlyContinue)) { continue }
    $ErrorActionPreference = 'Continue'
    $version = & $candidate --version 2>&1 | Out-String
    $ok = ($LASTEXITCODE -eq 0) -and ($version -match 'Python 3')
    $ErrorActionPreference = 'Stop'
    if ($ok) { $python = $candidate; break }
}
if (-not $python) { Write-Host 'Python 3 not found. Install it from python.org (tick "Add to PATH").'; exit 1 }

if ($Clean) {
    & $make clean
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    & $make clean DEV=1
    exit $LASTEXITCODE
}
# Each build only remakes its own ROM, so building one leaves the other on older code. -All builds both, so they
# always match and a change that breaks only one build is caught. Same as build.sh all.
if ($All) {
    if ($Run -or $Dev -or $Scenario -or $Player -or $PSBoundParameters.ContainsKey('UserFlags')) {
        Write-Host '-All takes no other options (it builds the gift ROM and the default dev ROM)'; exit 1
    }
    if ($env:USERFLAGS) { Write-Host '-All builds the gift ROM, so USERFLAGS must be empty: $env:USERFLAGS = $null'; exit 1 }
    & $PSCommandPath
    if ($LASTEXITCODE -ne 0) { exit 1 }
    & $PSCommandPath -Dev
    if ($LASTEXITCODE -ne 0) { exit 1 }
    Write-Host 'Built both ROMs'
    exit 0
}
if ($Scenario -and -not $Dev) { Write-Host "-Scenario only works with -Dev: .\build.ps1 -Dev -Scenario $Scenario"; exit 1 }
if ($Player -and -not $Dev) { Write-Host "-Player only works with -Dev: .\build.ps1 -Dev -Scenario <name> -Player $Player"; exit 1 }
$flags = $env:USERFLAGS
$flagsFrom = 'the USERFLAGS environment variable ($env:USERFLAGS = $null to clear it)'
if ($PSBoundParameters.ContainsKey('UserFlags')) { $flags = $UserFlags; $flagsFrom = '-UserFlags' }
if (-not $Dev -and $flags) {
    Write-Host "WARNING: normal build with extra flags from ${flagsFrom}: $flags"
    Write-Host 'WARNING: this christmas_park.gba is a test build, not the gift ROM.'
}

$jobs = if ($env:NUMBER_OF_PROCESSORS) { $env:NUMBER_OF_PROCESSORS } else { 4 }
$makeArgs = @('-j', $jobs, "PYTHON=$python")
if ($flags) { $makeArgs += "USERFLAGS=$flags" }
$rom = 'christmas_park.gba'
if ($Dev) {
    $rom = 'christmas_park_dev.gba'
    # Build stamp shown by the dev ROM: short commit (+ if there are uncommitted changes) and the date.
    # Same as build.sh; the Makefile reads them from the environment.
    $ErrorActionPreference = 'Continue'
    $commit = (git rev-parse --short HEAD 2>$null | Out-String).Trim()
    if ($LASTEXITCODE -ne 0 -or -not $commit) { $commit = 'unknown' }
    elseif ((git status --porcelain 2>$null | Out-String).Trim()) { $commit += '+' }
    $ErrorActionPreference = 'Stop'
    $env:SB_STAMP_COMMIT = $commit
    $env:SB_STAMP_DATE = Get-Date -Format 'yyyy-MM-dd HH:mm'
    $makeArgs += 'DEV=1'
    if ($Scenario) { $makeArgs += "SCENARIO=$Scenario" }
    if ($Player) { $makeArgs += "PLAYER=$Player" }
}
& $make @makeArgs
if ($LASTEXITCODE -ne 0) { Write-Host 'BUILD FAILED'; exit 1 }
if ($Scenario) { Write-Host "Built $PSScriptRoot\$rom (boots into scenario: $Scenario)" } else { Write-Host "Built $PSScriptRoot\$rom" }

if ($Run) {
    Get-Process mGBA -ErrorAction SilentlyContinue | Stop-Process
    Start-Process 'C:\Program Files\mGBA\mGBA.exe' -ArgumentList "`"$PSScriptRoot\$rom`""
}
