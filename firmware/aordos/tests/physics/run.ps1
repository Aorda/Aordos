# Builds and runs physics_test.cpp with Visual Studio's compiler. Output goes to build/physics, which is not in git.
$here = $PSScriptRoot; $root = Resolve-Path "$here\..\..\..\.."; $out = "$root\build\physics"; $e = "$root\firmware\aordos\src\engine"
New-Item -ItemType Directory -Force $out | Out-Null
$vars = Get-ChildItem "$env:ProgramFiles\Microsoft Visual Studio\*\*\VC\Auxiliary\Build\vcvars64.bat" -ErrorAction SilentlyContinue | Select-Object -Last 1
if (-not $vars) { throw 'Visual Studio with C++ was not found.' }
$files = 'math.cpp', 'memory.cpp', 'scene\scene.cpp', 'scene\shapes.cpp', 'physics\physics.cpp', 'physics\loose.cpp', 'physics\shape.cpp', 'physics\touch.cpp' | ForEach-Object { "`"$e\$_`"" }
[IO.File]::WriteAllText("$out\build.bat", "@echo off`r`ncall `"$($vars.FullName)`" >nul 2>&1`r`ncd /d `"$out`"`r`ncl /nologo /O2 /EHsc /std:c++17 /D_USE_MATH_DEFINES /w `"$here\physics_test.cpp`" $($files -join ' ') /Fe:physics_test.exe`r`n", [Text.Encoding]::Default)
Remove-Item "$out\physics_test.exe" -ErrorAction SilentlyContinue
& cmd.exe /c "`"$out\build.bat`"" | Where-Object { $_ -match 'error' }
if (-not (Test-Path "$out\physics_test.exe")) { throw 'The build failed.' }
& "$out\physics_test.exe"
