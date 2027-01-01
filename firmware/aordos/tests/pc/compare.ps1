# Plays many levels with two versions of the engine and compares the pictures and everything that was printed. Chance is the
# same in both, so after a change that should not be seen, nothing may differ.
#   compare.ps1 old\pcl.exe build\pc\pcl.exe [-Levels FOLDER] [-Only name,name] [-Seconds 6] [-Weapons]
# One line per level. "=" is an equal picture, otherwise there is the number of pixels that differ (of 96,000).
# Roblox Base Wars may print other names in every run: it goes through a table with objects as keys, and their order depends
# on where they lie in memory. All others are always equal, as long as the engine makes the same steps. With -Weapons, every
# weapon is fired at the dummies of weapons.luau, 5 seconds each. The pictures stay in build\pc\compare as NAME-A00.bmp and NAME-B00.bmp, the messages as .txt
param([Parameter(Mandatory)][string]$A, [Parameter(Mandatory)][string]$B, [string]$Levels, [string[]]$Only, [int]$Seconds = 6, [switch]$Weapons, [int]$AtOnce = 8)
$ErrorActionPreference = 'Stop'; . "$PSScriptRoot\pool.ps1"; $r = (Resolve-Path "$PSScriptRoot\..\..\..\..").Path; if (-not $Levels) { $Levels = "$r\firmware\aordos\games" }; $out = "$r\build\pc\compare"; New-Item -ItemType Directory -Force $out | Out-Null
$A = (Resolve-Path $A).Path; $B = (Resolve-Path $B).Path
if (-not ('AordosPixels' -as [type])) { Add-Type 'public static class AordosPixels { public static int Differ(byte[] a, byte[] b) { int n = 0; if (a.Length != b.Length) return -1; for (int i = 54; i + 2 < a.Length; i += 3) if (a[i] != b[i] || a[i + 1] != b[i + 1] || a[i + 2] != b[i + 2]) n++; return n; } }' }
if (-not $env:LIMIT) { $env:LIMIT = 16000 }; if (-not $env:LUAU) { $env:LUAU = 6000 }   # a version that needs more memory still has to open all levels
$env:WEAPONS = if ($Weapons) { '1' } else { $null }; $extra = if ($Weapons) { "$PSScriptRoot\weapons.luau" } else { '-' }
$files = @(Get-ChildItem "$Levels\*.rbxl" | Where-Object { -not $Only -or $Only -contains $_.BaseName }); $jobs = @()
foreach ($f in $files) { foreach ($v in 'A', 'B') { $p = "$out\$($f.BaseName)-$v"; Remove-Item "$p*.bmp" -ErrorAction SilentlyContinue; $jobs += @{ Name = $f.BaseName; Exe = $(if ($v -eq 'A') { $A } else { $B }); Args = "`"$($f.FullName)`" `"$extra`" $Seconds 1 `"$p`""; Out = "$p.txt" } } }
Invoke-Pool $jobs $AtOnce
$env:WEAPONS = $null; $equal = 0
for ($i = 0; $i -lt $jobs.Count; $i += 2) {
  $x = $jobs[$i]; $y = $jobs[$i + 1]; $pictures = @(); $same = $true
  for ($k = 0; $k -lt $Seconds; $k++) {
    $p = '{0}\{1}-A{2:00}.bmp' -f $out, $x.Name, $k; $q = '{0}\{1}-B{2:00}.bmp' -f $out, $x.Name, $k; $has = (Test-Path $p), (Test-Path $q)
    $d = if ($has[0] -and $has[1]) { [AordosPixels]::Differ([IO.File]::ReadAllBytes($p), [IO.File]::ReadAllBytes($q)) } elseif ($has[0] -or $has[1]) { -1 } else { 0 }
    if ($d) { $same = $false }; $pictures += if (-not $d) { '=' } elseif ($d -lt 0) { 'missing' } else { $d }
  }
  $said = { param($t) @($t -split "`r?`n" | Where-Object { $_ -match '^(\[game|WEAPON|stopped|CRASH)' }) }; $s = & $said $x.Text; $t = & $said $y.Text   # not times and memory
  $d = 0; if (($s -join "`n") -ne ($t -join "`n")) { $d = @(Compare-Object $s $t).Count; if (-not $d) { $d = 'the order' } }
  $memory = { param($t) if ($t -match 'engine now (\d+) KB, most (\d+), (\d+) pieces.*Luau now (\d+) KB, most (\d+)') { "$($Matches[2]) + $($Matches[5]) KB" } else { 'did not finish' } }
  $bad = ''; foreach ($j in $x, $y) { if ($j.Code) { $bad += " | $(if ($j.Code -eq 3) { 'CRASH' } elseif ($j.Code -eq -1) { 'HANGS' } else { "answer $($j.Code)" }) in $(if ($j -eq $x) { 'A' } else { 'B' })" } }
  if ($same -and -not $d -and -not $bad) { $equal++ }
  '{0,-46} {1} | messages {2} | A {3} | B {4}{5}' -f $x.Name, ($pictures -join ' '), $(if ($d) { "differ: $d" } else { '=' }), (& $memory $x.Text), (& $memory $y.Text), $bad
}
"$equal of $($files.Count) levels are equal"
