# Runs the engine on the PC, for tests only: a place file or a script, without the GIGA. Needs Visual Studio's C++ compiler.
# It is a 32-bit program, so objects take as much memory as on the GIGA.
#   build.ps1 -LuauSource FOLDER        the first time: Luau's own source code, as libraries/Luau/build-luau.sh gets it
#   build.ps1                           after changes to the engine. To compare two versions, copy build\pc\pcl.exe and pcl.pdb somewhere first
#   build\pc\pcl.exe level.rbxl|game.luau [extra.luau|-] SECONDS [a picture every n seconds] [prefix]
#     -1 instead of n seconds prints the memory every 2 seconds
#   build\pc\pcl.exe level.rbxl fuzz 1500 1  feeds 1500 damaged versions of the file to the reader, and good ones while the memory is full or the chip stops answering. The last number picks others
#   build\pc\pcl.exe level.rbxl pieces       goes through a file without building a world, as an example for place/source.h
#   build\pc\pcl.exe level.rbxl|game.luau extra.luau|- memory FIRST STEP [PICTURES] [on]  plays again and again, and each time another request of the engine for memory gets nothing. "on": all later ones too
# The answer is 0 when all went well, 3 after a crash. In front of the program, these can be set as environment variables:
#   LIMIT=12000, LUAU=4000   how many KB the engine and Luau may take. Without them it is as on the GIGA
#   GUARD=1     freed memory, and what lies behind each piece, must not be touched. Finds mistakes that stay hidden otherwise. Not for the largest levels
#   CHIP=1      reads the level piece by piece through core/files, as from the GIGA's chip, and not from the memory
#   WEAPONS=1   takes every weapon and fires it
#   PACE=14, NOISE=3   drawing seems to take 14 microseconds for each part, 3 percent more or less. Without it there is time for everything, see detail-test.ps1
# compare.ps1 compares two versions on many levels, memory-test.ps1 goes through all requests for memory.
param([string]$LuauSource)
$ErrorActionPreference = 'Stop'; $here = $PSScriptRoot; $r = (Resolve-Path "$here\..\..\..\..").Path; $s = "$r\build\pc"; $l = $LuauSource; New-Item -ItemType Directory -Force $s, "$s\obj", "$s\luau" | Out-Null; $vars = Get-ChildItem "$env:ProgramFiles\Microsoft Visual Studio\*\*\VC\Auxiliary\Build\vcvarsamd64_x86.bat" | Select-Object -Last 1
function Run([string]$lines) { [IO.File]::WriteAllText("$s\b.bat", "@echo off`r`ncall `"$($vars.FullName)`" >nul 2>&1`r`n$lines`r`n", [Text.Encoding]::Default); & cmd.exe /c "`"$s\b.bat`"" | Where-Object { $_ -match 'error|unresolved|LNK' } | Select-Object -First 24 }
if ($LuauSource) {
  $inc = "/I`"$l\Common\include`" /I`"$l\VM\include`" /I`"$l\Ast\include`" /I`"$l\Compiler\include`" /I`"$l\Bytecode\include`" /I`"$l\Inliner\include`" /I`"$l\VM\src`""
  $own = "$s\luau\lmem.cpp"; [IO.File]::WriteAllText($own, ([IO.File]::ReadAllText("$l\VM\src\lmem.cpp") -replace 'kSmallPageSize = 16 \*', 'kSmallPageSize = 2 *' -replace 'kLargePageSize = 32 \*', 'kLargePageSize = 4 *'))   # the same small pages as on the GIGA
  $src = @("`"$own`"") + @(Get-ChildItem "$l\VM\src\*.cpp", "$l\Ast\src\*.cpp", "$l\Compiler\src\*.cpp", "$l\Common\src\*.cpp", "$l\Bytecode\src\*.cpp", "$l\Inliner\src\*.cpp" -ErrorAction SilentlyContinue | Where-Object Name -notin 'lmem.cpp', 'JitInliner.cpp' | ForEach-Object { "`"$($_.FullName)`"" })
  [IO.File]::WriteAllText("$s\luau.rsp", "/nologo /c /O2 /MP /EHsc /std:c++17 /w /DNDEBUG $inc $($src -join ' ')", [Text.Encoding]::Default)
  Remove-Item "$s\luau\*.obj", "$s\luau\luau.lib" -ErrorAction SilentlyContinue; Run "cd /d `"$s\luau`"`r`ncl @`"$s\luau.rsp`"`r`nlib /nologo /OUT:luau.lib *.obj"
}
$e = "$r\firmware\aordos\src"; $src = @(Get-ChildItem "$e\engine" -Recurse -Filter *.cpp | Where-Object Name -notin 'bench.cpp', 'memory.cpp' | ForEach-Object { "`"$($_.FullName)`"" }) + "`"$e\core\vm.cpp`"" + "`"$e\core\types.cpp`"" + "`"$here\host.cpp`""   # host.cpp brings memory.cpp along
[IO.File]::WriteAllText("$s\engine.rsp", "/nologo /O2 /Z7 /MP /EHsc /std:c++17 /w /FI`"$here\msvc.h`" /I`"$e`" /I`"$r\libraries\Luau\src`" /I`"$r\libraries\LuauCompiler\src`" $($src -join ' ') `"$s\luau\luau.lib`" dbghelp.lib /Fo`"$s\obj\\`" /Fe`"$s\pcl.exe`" /link /STACK:16000000 /LARGEADDRESSAWARE /DEBUG:FULL /OPT:REF /OPT:ICF /INCREMENTAL:NO", [Text.Encoding]::Default)
Remove-Item "$s\pcl.exe" -ErrorAction SilentlyContinue; if (Test-Path "$s\pcl.exe") { throw 'pcl.exe is still running, so it cannot be replaced' }; Run "cd /d `"$s\obj`"`r`ncl @`"$s\engine.rsp`""; if (Test-Path "$s\pcl.exe") { 'built' } else { 'NOT BUILT' }
