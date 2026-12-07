<#
.SYNOPSIS
Makes a ready-to-gift Christmas Park SD card from an Onion setup folder.

.DESCRIPTION
Same job as make-card.sh (the Mac version); change both together. The card must
be empty and FAT32. This never formats or deletes anything on it and never
changes the setup folder. What isn't copied: card-leave-out.txt. See
docs/miyoo-setup.md. Works in Windows PowerShell 5.1.

.PARAMETER Source
The Onion setup folder.

.PARAMETER Card
The SD card (E:\) or an empty folder.

.PARAMETER Rom
christmas_park.gba

.PARAMETER KeepGbc
Also copy Roms\GBC\pingpong.gbc (the old Ping Pong).

.PARAMETER Check
Copy nothing: compare a card made before with the folder. Use it after taking
the card out and in again, before its first start.

.EXAMPLE
.\tools\miyoo\make-card.ps1 '.\Onion OS Setup' E:\ -Rom .\gba\christmas_park.gba
#>
param(
  [Parameter(Mandatory = $true, Position = 0)][string]$Source,
  [Parameter(Mandatory = $true, Position = 1)][string]$Card,
  [Parameter(Mandatory = $true)][string]$Rom,
  [switch]$KeepGbc,
  [switch]$Check
)

$ErrorActionPreference = 'Stop'
$Latin1 = [System.Text.Encoding]::GetEncoding(28591)
function Say($t) { Write-Host $t }
function Die($t) { Write-Host "ERROR: $t" -ForegroundColor Red; exit 1 }
function Read-Raw($p) { $Latin1.GetString([System.IO.File]::ReadAllBytes($p)) }
function Write-Raw($p, $s) { [System.IO.File]::WriteAllBytes($p, $Latin1.GetBytes($s)) }
function Get-Sha($p) { (Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash }
$ExtraNames = '(^|/)(\._[^/]*|\.DS_Store)$|^(\.Spotlight-V100|\.Trashes|\.fseventsd|\.TemporaryItems|\.DocumentRevisions-V100|\.apdisk|System Volume Information|\$RECYCLE\.BIN)(/|$)'

# --- the three names ---
if (-not (Test-Path -LiteralPath $Source -PathType Container)) { Die "'$Source' is not a folder." }
if (-not (Test-Path -LiteralPath $Card -PathType Container)) { Die "'$Card' is not a folder. Is the SD card in?" }
$Src = [System.IO.Path]::GetFullPath((Resolve-Path -LiteralPath $Source).ProviderPath).TrimEnd('\') + '\'
$Dst = [System.IO.Path]::GetFullPath((Resolve-Path -LiteralPath $Card).ProviderPath).TrimEnd('\') + '\'
function S([string]$rel) { $Src + $rel.Replace('/', '\') }
function D([string]$rel) { $Dst + $rel.Replace('/', '\') }
foreach ($f in '.tmp_update/runtime.sh', '.tmp_update/config', 'RetroArch/.retroarch/retroarch.cfg', 'Emu/GBA/launch.sh', 'miyoo/app') {
  if (-not (Test-Path -LiteralPath (S $f))) { Die "'$Src' is not an installed Onion setup: $f is missing." }
}
if (Test-Path -LiteralPath (S 'miyoo/app/.tmp_update/install.sh')) { Die "Onion's installer hasn't run in '$Src' yet. Use a folder copied from a card that has been started once." }
if (-not (Test-Path -LiteralPath $Rom -PathType Leaf)) { Die "ROM file '$Rom' not found." }
$Rom = (Resolve-Path -LiteralPath $Rom).ProviderPath
if ([System.IO.Path]::GetFileName($Rom) -match 'dev') { Die "'$Rom' looks like the dev ROM. Use christmas_park.gba." }
$romBytes = [System.IO.File]::ReadAllBytes($Rom)
if ($romBytes.Length -lt 192 -or $romBytes[178] -ne 0x96) { Die "'$Rom' is not a GBA ROM." }

$ic = [System.StringComparison]::OrdinalIgnoreCase
if ($Dst -ieq $Src) { Die "the card and the setup folder are the same folder." }
if ($Dst.StartsWith($Src, $ic)) { Die "the destination is inside the setup folder." }
if ($Src.StartsWith($Dst, $ic)) { Die "the setup folder is inside the destination." }
foreach ($p in $env:USERPROFILE, $env:SystemRoot, $env:ProgramFiles, ($env:SystemDrive + '\')) {
  if ($p -and ($p.TrimEnd('\') + '\').StartsWith($Dst, $ic)) { Die "'$Dst' is not an SD card." }
}
$root = [System.IO.Path]::GetPathRoot($Dst)
if ($root -notmatch '^[A-Za-z]:\\$') { Die "use a drive letter, like E:\" }
$drive = New-Object System.IO.DriveInfo $root
# An SD card (the top of a disk) must be FAT32: the Miyoo reads nothing else.
if ($root -ieq $Dst -and $drive.DriveFormat -ne 'FAT32') { Die "this card is '$($drive.DriveFormat)', not FAT32. Format it as FAT32 first (docs/miyoo-setup.md)." }

if (-not $Check) {
  $there = @(Get-ChildItem -LiteralPath $Dst -Force | Where-Object { $_.Name -notmatch $ExtraNames })
  if ($there.Count -gt 0) {
    Say ("On it now: " + (($there | Select-Object -First 10 | ForEach-Object { $_.Name }) -join ', '))
    Die "'$Dst' is not empty. Nothing was changed. Use an empty card, or erase this one yourself first."
  }
}

# --- what to copy ---
$ListFile = Join-Path $PSScriptRoot 'card-leave-out.txt'
if (-not (Test-Path -LiteralPath $ListFile)) { Die "card-leave-out.txt is missing (it belongs next to this script)." }
$out = @(Get-Content -LiteralPath $ListFile | Where-Object { $_ -notmatch '^(#|\s*$)' })
if ($out.Count -eq 0) { Die "card-leave-out.txt is empty." }
if (-not $KeepGbc) { $out += '^Roms/GBC/(.*/)?pingpong[^/]*$' }
function Get-Rel($base, $items) { @($items | ForEach-Object { $_.FullName.Substring($base.Length).Replace('\', '/') }) }
$all = @(Get-ChildItem -LiteralPath $Src -Recurse -Force)
if (@($all | Where-Object { $_.Attributes -band [System.IO.FileAttributes]::ReparsePoint }).Count -gt 0) { Die "the setup folder has links, which FAT32 can't hold." }
$allFiles = Get-Rel $Src ($all | Where-Object { -not $_.PSIsContainer })
$allDirs = Get-Rel $Src ($all | Where-Object { $_.PSIsContainer })
$outRe = $out -join '|'
$files = @($allFiles | Where-Object { $_ -notmatch $outRe })
# Consoles without a game would only be empty menus: leave them out (Onion's Package Manager brings them back).
$empty = @()
foreach ($e in Get-ChildItem -LiteralPath (S 'Emu') -Directory -Force) {
  $n = $e.Name
  if ($n -eq 'GBA' -or -not (Test-Path -LiteralPath (S "Roms/$n") -PathType Container)) { continue }
  $re = [regex]::Escape($n)
  if (@($files | Where-Object { $_ -match "^Roms/$re/" -and $_ -notmatch "^Roms/$re/Imgs/" }).Count -gt 0) { continue }
  $empty += $n; $out += "^Emu/$re(/|`$)"
}
$outRe = $out -join '|'
$files = @($allFiles | Where-Object { $_ -notmatch $outRe })
$dirs = @($allDirs | Where-Object { $_ -notmatch $outRe })
if ($files.Count -le 500) { Die "the setup folder looks incomplete (500 files or fewer)." }
foreach ($f in $files) { if ((Get-Item -LiteralPath (S $f) -Force).Length -ge 4294967295) { Die "$f is 4 GB or more: too big for FAT32." } }

# Files this script or setup-card.ps1 writes itself, so they differ from the setup folder.
$Cfg = 'RetroArch/.retroarch/retroarch.cfg'
$ours = '.tmp_update/config/battery/exitAt', '.tmp_update/config/battery/warnAt', '.tmp_update/startup/christmas_park_guard.sh', $Cfg,
  'Roms/GBA/GBA_cache6.db', 'Roms/GBA/christmas_park.gba', 'Saves/CurrentProfile/saves/currentTime.txt', 'cachefile', 'system.json'
$onlyGame = @($files | Where-Object { $_ -match '^Roms/GBA/[^/]*\.(gba|zip|7z|bin)$' }).Count -eq 0
$GameList = Join-Path $PSScriptRoot 'GBA_cache6.db'

# retroarch.cfg as it must be on the card
function Get-WantCfg {
  $t = Read-Raw (S $Cfg)
  $t = [regex]::Replace($t, '(?m)^[ \t]*autosave_interval[ \t]*=[^\r\n]*', 'autosave_interval = "5"')
  foreach ($k in 'input_load_state_btn', 'input_save_state_btn', 'input_toggle_fast_forward_btn') {
    $t = [regex]::Replace($t, "(?m)^[ \t]*$k[ \t]*=[^\r\n]*", "$k = `"nul`"")
  }
  return $t
}
# The setup's own volume, brightness, theme and language, with Wi-Fi off. Without this file a new Miyoo starts
# with its factory settings. (Onion keeps these per device, in config/system.)
function Get-WantSystem {
  $f = S 'system.json'
  if (-not (Test-Path -LiteralPath $f)) {
    $f = $null
    $d = S '.tmp_update/config/system'
    if (Test-Path -LiteralPath $d) { $f = Get-ChildItem -LiteralPath $d -File -Filter '*.json' | Sort-Object LastWriteTime -Descending | Select-Object -First 1 | ForEach-Object { $_.FullName } }
  }
  if (-not $f) { return '' }
  return [regex]::Replace((Read-Raw $f), '("wifi":\s*)[0-9]+', '${1}0')
}
$hasSwap = Test-Path -LiteralPath (S 'cachefile')
# Onion's swap file without what was in the memory of the Miyoo the folder came from: the first 4 KB, then zeros
function Get-WantSwap {
  $b = New-Object byte[] (Get-Item -LiteralPath (S 'cachefile') -Force).Length
  $fs = [System.IO.File]::OpenRead((S 'cachefile'))
  try { [void]$fs.Read($b, 0, 4096) } finally { $fs.Close() }
  return ,$b
}
function Get-ShaBytes([byte[]]$b) {
  $h = [System.Security.Cryptography.SHA256]::Create()
  return [System.BitConverter]::ToString($h.ComputeHash($b)).Replace('-', '')
}

# --- check a finished card ---
function Test-Card {
  Say "Checking every file ..."
  $bads = New-Object System.Collections.ArrayList
  foreach ($d in $dirs) { if (-not (Test-Path -LiteralPath (D $d) -PathType Container)) { [void]$bads.Add("folder $d is missing") } }
  $same = @($files | Where-Object { $ours -notcontains $_ })
  foreach ($f in $same) {
    if (-not (Test-Path -LiteralPath (D $f) -PathType Leaf) -or (Get-Sha (S $f)) -ne (Get-Sha (D $f))) { [void]$bads.Add($f) }
  }
  function Test-Text($rel, $want) { if (-not (Test-Path -LiteralPath (D $rel) -PathType Leaf) -or (Read-Raw (D $rel)) -cne $want) { [void]$bads.Add($rel) } }
  function Test-Same($rel, $file) { if (-not (Test-Path -LiteralPath (D $rel) -PathType Leaf) -or (Get-Sha (D $rel)) -ne (Get-Sha $file)) { [void]$bads.Add($rel) } }
  Test-Text $Cfg (Get-WantCfg)
  Test-Same 'Roms/GBA/christmas_park.gba' $Rom
  Test-Text '.tmp_update/startup/christmas_park_guard.sh' (Read-Raw (Join-Path $PSScriptRoot 'christmas_park_guard.sh')).Replace("`r", '')
  Test-Text '.tmp_update/config/battery/warnAt' '20'
  Test-Text '.tmp_update/config/battery/exitAt' '5'
  if ($hasSwap -and (-not (Test-Path -LiteralPath (D 'cachefile')) -or (Get-Sha (D 'cachefile')) -ne (Get-ShaBytes (Get-WantSwap)))) { [void]$bads.Add('cachefile') }
  $sys = Get-WantSystem
  if ($sys -ne '') { Test-Text 'system.json' $sys }
  if ($onlyGame) { Test-Same 'Roms/GBA/GBA_cache6.db' $GameList }
  # nothing else on it
  $known = New-Object 'System.Collections.Generic.HashSet[string]' ([System.StringComparer]::OrdinalIgnoreCase)
  foreach ($x in $files + $dirs + $ours) { [void]$known.Add($x) }
  foreach ($x in Get-Rel $Dst (Get-ChildItem -LiteralPath $Dst -Recurse -Force -ErrorAction SilentlyContinue)) {
    if ($x -match '/\._[^/]*$' -and $x -notmatch '^\.(Spotlight|Trashes|fsevents|Temporary)') { [void]$bads.Add("$x (a hidden file from a Mac)") }
    elseif ($x -notmatch $ExtraNames -and -not $known.Contains($x)) { [void]$bads.Add("$x shouldn't be there") }
  }
  if ($bads.Count -gt 0) {
    foreach ($x in $bads | Select-Object -First 10) { Say "  WRONG: $x" }
    Die "$($bads.Count) things are wrong. Don't gift this card. Erase it and make it again (another card or reader, if it happens twice). (A card that has been started in a Miyoo always differs.)"
  }
  Say "All $($same.Count) copied files are the same, and so is the rest."
}
if ($Check) { Test-Card; exit 0 }

# --- room ---
[long]$need = 100MB + 32KB * $dirs.Count
foreach ($f in $files) { $need += [long][math]::Ceiling((Get-Item -LiteralPath (S $f) -Force).Length / 32KB) * 32KB }
if ($drive.AvailableFreeSpace -lt $need) { Die "not enough room: $([math]::Round($need / 1MB)) MB needed, $([math]::Round($drive.AvailableFreeSpace / 1MB)) MB free. Nothing was changed." }

# --- copy ---
Say "From: $Src"
Say "To:   $Dst"
Say "Copying $($files.Count) files, about $([math]::Round($need / 1MB)) MB. A card takes a few minutes ..."
try {
  foreach ($d in $dirs) { [void][System.IO.Directory]::CreateDirectory((D $d)) }
  foreach ($f in $files) { if ($f -ne 'cachefile') { [System.IO.File]::Copy((S $f), (D $f)); [System.IO.File]::SetAttributes((D $f), 'Normal') } }
  if ($hasSwap) { [System.IO.File]::WriteAllBytes((D 'cachefile'), (Get-WantSwap)) }
  $sys = Get-WantSystem
  if ($sys -ne '') { Write-Raw (D 'system.json') $sys }
  # (the Miyoo has no clock of its own)
  Write-Raw (D 'Saves/CurrentProfile/saves/currentTime.txt') ("" + [DateTimeOffset]::UtcNow.ToUnixTimeSeconds() + "`n")
  if ($onlyGame) { [System.IO.File]::Copy($GameList, (D 'Roms/GBA/GBA_cache6.db'), $true) }
  Write-Raw (D $Cfg) (Get-WantCfg)
} catch { Die "copying failed: $($_.Exception.Message) Erase the card yourself and try again." }
Say ""
& (Join-Path $PSScriptRoot 'setup-card.ps1') $Dst -Rom $Rom
if ($LASTEXITCODE -ne 0) { Die "setup-card.ps1 failed." }
Test-Card
Say ""
$left = if ($empty.Count -gt 0) { ", and the consoles without a game: $($empty -join ' ')" } else { '' }
Say "Left out: old games, saves, lists and logs$left."
Say "Changed: RetroArch autosave every 5 s; MENU+L2, MENU+R2 (load, save state) and MENU+R (fast forward) off; Wi-Fi off; battery icon below 20%, save and exit at 5%; save guard installed."
Say "Done. Eject the card, put it back in and run the same command with -Check at the end. Then it's ready."
