# What happens when the memory is full? Plays a level or a game again and again, and each time another request of the engine
# for memory gets nothing: first the first one, then the second one, and so on. First only that one, then also all after it.
# Nothing may crash and no memory may get lost.
#   memory-test.ps1 [games\sword-fight.rbxl] [-Pictures 30] [-Step 1] [-Weapons]     every STEPth request is enough for large levels
# With -Weapons all weapons are fired at the dummies of weapons.luau; that needs about 250 pictures for each
param([string]$Level, [int]$Pictures = 30, [int]$Step = 1, [int]$AtOnce = 8, [switch]$Weapons, [string]$Exe)
$ErrorActionPreference = 'Stop'; . "$PSScriptRoot\pool.ps1"; $r = (Resolve-Path "$PSScriptRoot\..\..\..\..").Path; if (-not $Level) { $Level = "$r\firmware\aordos\games\sword-fight.rbxl" }; if (-not $Exe) { $Exe = "$r\build\pc\pcl.exe" }
$env:WEAPONS = if ($Weapons) { '1' } else { $null }; $extra = if ($Weapons) { "$PSScriptRoot\weapons.luau" } else { '-' }
$Level = (Resolve-Path $Level).Path; $places = @{}; $total = 0; $failed = 0
foreach ($mode in 'once', 'on') {
  $from = @(0..($AtOnce - 1) | ForEach-Object { $_ * $Step }); $runs = 0; $crashes = 0; $lost = 0
  while ($from.Count) {
    $jobs = @($from | ForEach-Object { @{ Exe = $Exe; Args = "`"$Level`" `"$extra`" memory $_ $($Step * $AtOnce) $Pictures $mode"; First = $_ } }); Invoke-Pool $jobs $AtOnce 300; $from = @()
    foreach ($j in $jobs) {
      foreach ($m in [regex]::Matches($j.Text, 'LOST .*')) { $lost++; $places["$($m.Value -replace '\d+ bytes at request \d+', '')"] += @($m.Value) }
      if ($j.Text -match 'END \d+ requests, (\d+) runs') { $runs += [int]$Matches[1]; continue }
      $last = [int]([regex]::Matches($j.Text, '(?m)(?:^|\s)(\d+) (?=\s*(\r?\n|$|LOST))') | Select-Object -Last 1).Groups[1].Value   # it went wrong here. Go on with the next one
      $crashes++; $where = if ($j.Code -eq -1) { 'HANGS' } else { ([regex]::Matches($j.Text, '(?m)^  (\S.*)$') | Select-Object -First 5 | ForEach-Object { $_.Groups[1].Value.Trim() }) -join ' < ' }; $places["CRASH $where"] += @("request $last, $mode"); $from += $last + $Step * $AtOnce
    }
  }
  "$mode`: $runs games to the end, $crashes crashes, $lost times memory was lost"; $failed += $crashes + $lost
}
foreach ($p in $places.Keys) { "{0} x {1}   ({2})" -f $places[$p].Count, $p, $places[$p][0] }
$env:WEAPONS = $null; if ($failed) { exit 1 }
