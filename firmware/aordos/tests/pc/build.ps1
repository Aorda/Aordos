# Runs the engine on the PC, for tests only: a place file or a script, without the GIGA. Needs Visual Studio's C++ compiler.
#   build.ps1 -LuauSource FOLDER        the first time: Luau's own source code, as libraries/Luau/build-luau.sh gets it
#   build.ps1                           after changes to the engine
#   build\pc\pcl.exe level.rbxl|game.luau [extra.luau|-] SECONDS [a picture every n seconds] [prefix]
#   build\pc\pcl.exe level.rbxl fuzz 1500 1  feeds 1500 damaged versions of the file to the reader. The last number picks others
param([string]$LuauSource)
$ErrorActionPreference = 'Stop'; $here = $PSScriptRoot; $r = (Resolve-Path "$here\..\..\..\..").Path; $s = "$r\build\pc"; $l = $LuauSource; New-Item -ItemType Directory -Force $s, "$s\obj", "$s\luau" | Out-Null; $vars = Get-ChildItem "$env:ProgramFiles\Microsoft Visual Studio\*\*\VC\Auxiliary\Build\vcvars64.bat" | Select-Object -Last 1
function Run([string]$lines) { [IO.File]::WriteAllText("$s\b.bat", "@echo off`r`ncall `"$($vars.FullName)`" >nul 2>&1`r`n$lines`r`n", [Text.Encoding]::Default); & cmd.exe /c "`"$s\b.bat`"" | Where-Object { $_ -match 'error|unresolved|LNK' } | Select-Object -First 24 }
if ($LuauSource) {
  $inc = "/I`"$l\Common\include`" /I`"$l\VM\include`" /I`"$l\Ast\include`" /I`"$l\Compiler\include`" /I`"$l\Bytecode\include`" /I`"$l\Inliner\include`" /I`"$l\VM\src`""
  $src = @(Get-ChildItem "$l\VM\src\*.cpp", "$l\Ast\src\*.cpp", "$l\Compiler\src\*.cpp", "$l\Common\src\*.cpp", "$l\Bytecode\src\*.cpp", "$l\Inliner\src\*.cpp" -ErrorAction SilentlyContinue | ForEach-Object { "`"$($_.FullName)`"" })
  [IO.File]::WriteAllText("$s\luau.rsp", "/nologo /c /O2 /MP /EHsc /std:c++17 /w /DNDEBUG $inc $($src -join ' ')", [Text.Encoding]::Default)
  Run "cd /d `"$s\luau`"`r`ncl @`"$s\luau.rsp`"`r`nlib /nologo /OUT:luau.lib *.obj"
}
$e = "$r\firmware\aordos\src"; $src = @(Get-ChildItem "$e\engine" -Recurse -Filter *.cpp | Where-Object Name -ne 'bench.cpp' | ForEach-Object { "`"$($_.FullName)`"" }) + "`"$e\core\vm.cpp`"" + "`"$e\core\types.cpp`"" + "`"$here\host.cpp`""
[IO.File]::WriteAllText("$s\engine.rsp", "/nologo /O2 /Zi /FS /MP /EHsc /std:c++17 /w /FI`"$here\msvc.h`" /I`"$e`" /I`"$r\libraries\Luau\src`" /I`"$r\libraries\LuauCompiler\src`" $($src -join ' ') `"$s\luau\luau.lib`" /Fo`"$s\obj\\`" /Fe`"$s\pcl.exe`" /link /MAP:`"$s\pcl.map`" /DEBUG:NONE", [Text.Encoding]::Default)
Remove-Item "$s\pcl.exe" -ErrorAction SilentlyContinue; Run "cd /d `"$s\obj`"`r`ncl @`"$s\engine.rsp`""; if (Test-Path "$s\pcl.exe") { 'built' } else { 'NOT BUILT' }
