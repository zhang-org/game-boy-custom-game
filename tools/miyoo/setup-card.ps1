<#
.SYNOPSIS
Prepares an Onion OS SD card for Christmas Park: turns on RetroArch's SRAM
autosave (autosave_interval = "10") so a dead battery doesn't lose progress,
installs the save guard (christmas_park_guard.sh) and sets Onion's low-battery
options.

.DESCRIPTION
Same job as setup-card.sh (the Mac version). See docs/miyoo-setup.md and
docs/decisions/0113-*.md. Run it AFTER installing Onion and booting it once:
a fresh install, Onion's "Reinstall" or "Reset RetroArch configuration"
writes the stock retroarch.cfg (autosave_interval = "0").
Safe to run twice. Never touches save files (.srm/.sav). Works in Windows
PowerShell 5.1.

.PARAMETER Card
The card's drive or folder, e.g. E:\

.PARAMETER Rom
Optional: also copy this ROM to Roms\GBA\christmas_park.gba.

.PARAMETER ClearState
Delete the game's automatic save state (use after a ROM update).

.PARAMETER RemoveGuard
Take the save guard off the card again (its backups stay).

.EXAMPLE
.\tools\miyoo\setup-card.ps1 E:\ -Rom .\gba\christmas_park.gba
#>
param(
  [Parameter(Mandatory = $true, Position = 0)][string]$Card,
  [string]$Rom = "",
  [switch]$ClearState,
  [switch]$RemoveGuard
)

$ErrorActionPreference = 'Stop'
$Key = 'autosave_interval'
$Want = '10'
$RomName = 'christmas_park'
$GuardName = 'christmas_park_guard.sh'
$GuardSrc = Join-Path $PSScriptRoot $GuardName
$Latin1 = [System.Text.Encoding]::GetEncoding(28591)   # byte-for-byte, keeps every character as is

function Say($t)  { Write-Host $t }
function Warn($t) { Write-Host "WARNING: $t" -ForegroundColor Yellow }
function Die($t)  { Write-Host "ERROR: $t" -ForegroundColor Red; exit 1 }

function Read-Raw($p)  { $Latin1.GetString([System.IO.File]::ReadAllBytes($p)) }
function Write-Raw($p, $s) { [System.IO.File]::WriteAllBytes($p, $Latin1.GetBytes($s)) }
# values of a key in a file text (CR ignored), in order
function Get-Vals($text, $k) {
  $out = @()
  foreach ($m in [regex]::Matches($text, '(?m)^[ \t]*' + $k + '[ \t]*=[ \t]*"?([^"\r\n]*)"?[^\r\n]*')) { $out += $m.Groups[1].Value }
  return ,$out
}

if (-not (Test-Path -LiteralPath $Card -PathType Container)) { Die "'$Card' is not a folder. Is the SD card plugged in?" }
$Card = (Resolve-Path -LiteralPath $Card).ProviderPath.TrimEnd('\')
if ($Card -eq '') { $Card = '\' }
function P([string]$rel) { Join-Path $Card $rel }

# --- is it an Onion card, and has Onion been booted? ---
if (-not (Test-Path -LiteralPath (P '.tmp_update') -PathType Container)) {
  Die "'$Card' has no .tmp_update folder, so it is not an Onion OS card (or you picked the wrong folder). Install Onion first: https://onionui.github.io/docs/installation/fresh"
}
$Cfg = P 'RetroArch\.retroarch\retroarch.cfg'
if ((Test-Path -LiteralPath (P 'miyoo\app\.tmp_update\install.sh')) -and
    ((Test-Path -LiteralPath (P 'RetroArch\retroarch.pak')) -or -not (Test-Path -LiteralPath $Cfg))) {
  Die "Onion is copied to the card but its installer has not run yet. Put the card in the Miyoo, boot it, wait for the installer to finish and for the main menu to show, switch off, then run this again."
}
if (-not (Test-Path -LiteralPath (P 'RetroArch\.retroarch') -PathType Container)) {
  Die "'$(P 'RetroArch\.retroarch')' is missing. Boot the card in the Miyoo once so Onion finishes installing, then run this again."
}
if (-not (Test-Path -LiteralPath $Cfg -PathType Leaf)) {
  Die "'$Cfg' is missing. Boot the card in the Miyoo once so Onion finishes installing, then run this again."
}
if ((Get-Item -LiteralPath $Cfg).IsReadOnly) { Die "'$Cfg' is read-only (is the card locked?)." }

$VerFile = P '.tmp_update\onionVersion\version.txt'
if (Test-Path -LiteralPath $VerFile) { Say ("Onion version: " + (Get-Content -LiteralPath $VerFile -TotalCount 1)) }
Say "Card:  $Card"
Say "Config: $Cfg"
Say ""

# --- 1. retroarch.cfg ---
$text = Read-Raw $Cfg
$beforeLines = @([regex]::Matches($text, '(?m)^[ \t]*' + $Key + '[ \t]*=[^\r\n]*') | ForEach-Object { $_.Value })
if ($beforeLines.Count -gt 0) { Say ("Before: " + ($beforeLines -join ' | ')) } else { Say "Before: (no $Key line in the file)" }
$vals = Get-Vals $text $Key
$already = ($vals.Count -gt 0) -and (@($vals | Where-Object { $_ -ne $Want }).Count -eq 0)
if ($already) {
  Say ("After:  " + ($beforeLines -join ' | ') + "   (already set, nothing to change)")
} else {
  $Bak = "$Cfg.bak-before-christmas-park"
  if (Test-Path -LiteralPath $Bak) { Say "Backup already exists, keeping the first one: $Bak" }
  else { Copy-Item -LiteralPath $Cfg -Destination $Bak; Say "Backup made: $Bak" }
  $line = "$Key = `"$Want`""
  if ($beforeLines.Count -gt 0) {
    # only the key's line changes; the line ending after it stays as it was
    $new = [regex]::Replace($text, '(?m)^[ \t]*' + $Key + '[ \t]*=[^\r\n]*', $line)
  } else {
    $eol = if ($text.Contains("`r`n")) { "`r`n" } else { "`n" }
    $new = $text
    if ($new.Length -gt 0 -and -not $new.EndsWith("`n")) { $new += $eol }
    $new += $line + $eol
  }
  Write-Raw $Cfg $new
  $check = Get-Vals (Read-Raw $Cfg) $Key
  if (-not (($check.Count -gt 0) -and (@($check | Where-Object { $_ -ne $Want }).Count -eq 0))) {
    Die "the file does not say $Key = `"$Want`" after writing. Restore the backup and tell Adam."
  }
  Say "After:  $line"
}
$sas = Get-Vals (Read-Raw $Cfg) 'savestate_auto_save'
if ($sas.Count -eq 0 -or $sas[-1] -ne 'true') {
  Warn "savestate_auto_save is not `"true`". Onion's 'save and exit on low battery' only works when it is `"true`"."
}
Say ""

# --- 2. overrides that could undo it ---
Say "Looking for RetroArch overrides that set $Key ..."
$found = $false; $bad = $false
foreach ($rel in 'Saves\CurrentProfile\config', 'Saves\GuestProfile\config', 'Roms\GBA\.game_config', 'RetroArch\.retroarch\config') {
  $d = P $rel
  if (-not (Test-Path -LiteralPath $d -PathType Container)) { continue }
  foreach ($f in Get-ChildItem -LiteralPath $d -Recurse -File -Filter '*.cfg') {
    $v = Get-Vals (Read-Raw $f.FullName) $Key
    if ($v.Count -eq 0) { continue }
    $found = $true
    if ($v[-1] -eq $Want) { Say "  ok   $($f.FullName)  ($Key = `"$($v[-1])`")" }
    else { $bad = $true; Say "  DIFFERENT  $($f.FullName)  ($Key = `"$($v[-1])`")  <- this file wins over retroarch.cfg for that core or game" }
  }
}
if (-not $found) { Say "  none found (good: retroarch.cfg is the only place)." }
if ($bad) { Warn "The files marked DIFFERENT override the setting. They were NOT changed. Open each one and set $Key = `"$Want`" or delete that line (or reset the core overrides in Onion Tweaks), then run this again." }
Say ""

# --- 3. the save guard, and Onion's low-battery options ---
$Startup = P '.tmp_update\startup'
$Guard = Join-Path $Startup $GuardName
if ($RemoveGuard) {
  foreach ($p in $Guard, (Join-Path $Startup "._$GuardName")) { if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Force } }
  Say "Save guard: removed. Its backups stay in Saves\CurrentProfile\christmas_park_backup."
} else {
  if (-not (Test-Path -LiteralPath $GuardSrc -PathType Leaf)) { Die "'$GuardSrc' is missing (it belongs next to this script)." }
  New-Item -ItemType Directory -Force -Path $Startup | Out-Null
  # Always LF line ends: the Miyoo's shell can't read CRLF.
  $guardText = (Read-Raw $GuardSrc).Replace("`r", '')
  Write-Raw "$Guard.new" $guardText
  Move-Item -LiteralPath "$Guard.new" -Destination $Guard -Force
  foreach ($p in (Join-Path $Startup "._$GuardName"), (Join-Path $Startup "._$GuardName.new")) { if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Force } }
  if ((Read-Raw $Guard) -cne $guardText) { Die "$Guard was not written correctly. Run this again." }
  Say "Save guard: installed in $Guard"
  $runtime = P '.tmp_update\runtime.sh'
  if (-not ((Test-Path -LiteralPath $runtime) -and (Read-Raw $runtime).Contains('sysdir/startup'))) {
    $bad = $true
    Warn "This Onion doesn't run startup scripts (it is older than 4.3.0), so the save guard will NOT work. Update Onion, then run this again."
  }
  if (-not (Test-Path -LiteralPath (P '.tmp_update\bin\sendUDP'))) { Warn "This Onion has no sendUDP (it is older than 4.3.1): low battery will buzz instead of showing a message." }
}
$BatDir = P '.tmp_update\config\battery'
New-Item -ItemType Directory -Force -Path $BatDir | Out-Null
function Set-Bat($name, $value, $what) {
  $f = Join-Path $BatDir $name
  $old = ''
  if (Test-Path -LiteralPath $f) { $old = (Read-Raw $f).Trim() }
  if ($old -eq '') { $old = 'default' }
  Write-Raw $f $value
  Say "${what}: $old -> $value"
}
Set-Bat 'warnAt' '20' "Onion's red battery icon, below %"
Set-Bat 'exitAt' '5' "Onion's save and exit, at %"
if (Test-Path -LiteralPath (P '.tmp_update\config\.noBatteryWarning')) { Warn "Onion's battery icon is switched off (.tmp_update\config\.noBatteryWarning). Delete that file to see it." }
Say ""

# --- 4. the ROM ---
$StateDir = P 'Saves\CurrentProfile\states'
$romChanged = $false
if ($Rom -ne '') {
  if (-not (Test-Path -LiteralPath $Rom -PathType Leaf)) { Die "ROM file '$Rom' not found." }
  if ([System.IO.Path]::GetExtension($Rom).ToLower() -ne '.gba') { Warn "'$Rom' does not end in .gba; copying it anyway." }
  $dest = P "Roms\GBA\$RomName.gba"
  New-Item -ItemType Directory -Force -Path (P 'Roms\GBA') | Out-Null
  $same = $false
  if (Test-Path -LiteralPath $dest) {
    $same = (Get-FileHash -LiteralPath $Rom).Hash -eq (Get-FileHash -LiteralPath $dest).Hash
  }
  if ($same) { Say "ROM: $dest is already this exact ROM." }
  else {
    if (Test-Path -LiteralPath $dest) { $romChanged = $true }
    Copy-Item -LiteralPath $Rom -Destination $dest -Force
    Say "ROM: copied to $dest  (same file name, so the existing save is kept)"
  }
  Say ""
}
if ($ClearState -or $romChanged) {
  $sf = @()
  foreach ($c in 'gpSP', 'mGBA') { foreach ($e in 'state.auto', 'state.auto.png') {
    $p = Join-Path $StateDir "$c\$RomName.$e"; if (Test-Path -LiteralPath $p) { $sf += $p } } }
  if ($sf.Count -eq 0) { Say "No automatic save state for $RomName on the card (nothing to delete)." }
  elseif ($ClearState) { foreach ($p in $sf) { Remove-Item -LiteralPath $p -Force; Say "Deleted state: $p" } }
  else {
    Warn "The ROM was replaced. An automatic save state from the OLD ROM can crash the new one. Delete these (the save is NOT among them), or run again with -ClearState:"
    foreach ($p in $sf) { Say "  $p" }
  }
  $other = @()
  foreach ($c in 'gpSP', 'mGBA') { $dd = Join-Path $StateDir $c
    if (Test-Path -LiteralPath $dd) { $other += Get-ChildItem -LiteralPath $dd -File | Where-Object { $_.Name -match ('^' + $RomName + '\.state[0-9]') } | ForEach-Object { $_.FullName } } }
  if ($other.Count -gt 0) { Warn ("There are also numbered states (made by hand in the RetroArch menu); the same warning applies to them:`n" + ($other -join "`n")) }
  Say ""
}

Say "Done. Save files were not touched."
if ($bad) { exit 2 }
exit 0
