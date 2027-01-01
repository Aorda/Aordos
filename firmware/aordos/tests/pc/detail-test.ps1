# Large levels have more small things in view than there is time to draw, so the smallest are left out (Detail in render.cpp).
# That must not be seen to flicker. Here drawing seems to take as long as we say, and varies by -Noise percent from picture to picture.
# The same view is drawn again and again, once after a time with much room and once after a time with little: both must end
# with the same picture and then not change any more. After that the camera flies around for 20 seconds.
#   detail-test.ps1 [-Levels FOLDER] [-Only name] [-Pace 14,20,30] [-Noise 3]      Pace: microseconds for one part. On the GIGA it is about 14
# A view that is just at the limit may now and then end one step apart. All others should be ok
param([string]$Levels, [string[]]$Only, [int[]]$Pace = @(14, 20, 30), [int]$Noise = 3, [int]$AtOnce = 8)
$ErrorActionPreference = 'Stop'; . "$PSScriptRoot\pool.ps1"; $r = (Resolve-Path "$PSScriptRoot\..\..\..\..").Path; if (-not $Levels) { $Levels = "$r\firmware\aordos\games" }
$env:LIMIT = 16000; $env:LUAU = 6000; $env:NOISE = $Noise; $all = 0; $wrong = 0   # the script that flies the camera needs a list of all parts
foreach ($p in $Pace) {
  $env:PACE = $p; $jobs = @(Get-ChildItem "$Levels\*.rbxl" | Where-Object { -not $Only -or $Only -contains $_.BaseName } | ForEach-Object { @{ Name = $_.BaseName; Exe = "$r\build\pc\pcl.exe"; Args = "`"$($_.FullName)`" `"$PSScriptRoot\flight.luau`" detail 1" } }); Invoke-Pool $jobs $AtOnce 120
  foreach ($j in $jobs) { $all++; if ($j.Code) { $wrong++ }; '{0,-44} {1,3} us: {2}' -f $j.Name, $p, (($j.Text -split "`r?`n" | Where-Object { $_ -match 'left out|playing|CRASH' } | ForEach-Object Trim) -join ' | ') }
}
foreach ($n in 'LIMIT', 'LUAU', 'NOISE', 'PACE') { Set-Item "env:$n" $null }
"$($all - $wrong) of $all ok"
