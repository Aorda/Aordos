# Plays all games in tests/games on the PC and looks for what each of them should print (--@expect). GUARD is on, so that
# memory that is used after it was given back is noticed.     games.ps1 [name,name]
param([string[]]$Only, [string]$Exe)
$ErrorActionPreference = 'Stop'; . "$PSScriptRoot\pool.ps1"; $r = (Resolve-Path "$PSScriptRoot\..\..\..\..").Path; if (-not $Exe) { $Exe = "$r\build\pc\pcl.exe" }; $env:GUARD = '1'
$jobs = @(Get-ChildItem "$r\firmware\aordos\tests\games\*.luau" | Where-Object { -not $Only -or $Only -contains $_.BaseName } | ForEach-Object { @{ Name = $_.BaseName; Exe = $Exe; Args = "`"$($_.FullName)`" - 60"; Expect = [regex]::Match([IO.File]::ReadAllText($_.FullName), '--@expect (.+)').Groups[1].Value.Trim() } })
Invoke-Pool $jobs; $env:GUARD = $null; $bad = 0
foreach ($j in $jobs) { $ok = $j.Text.Contains($j.Expect) -and $j.Text.Contains('memory left 0 bytes') -and $j.Code -ne 3 -and $j.Code -ne -1; "$(if ($ok) { 'ok    ' } else { 'FAILED' }) $($j.Name)"; if (-not $ok) { $bad++; "  expected: $($j.Expect)"; $j.Text } }
if ($bad) { exit 1 }
