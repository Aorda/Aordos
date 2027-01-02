# Builds Aordos and talks to the GIGA over USB.
#   aordos.ps1 build                 builds, prints and checks the sizes
#   aordos.ps1 upload                sends the last build to the GIGA, then does a sync
#   aordos.ps1 run                   build and upload
#   aordos.ps1 sync                  makes the folder "system" on the GIGA's built-in chip equal to the project: apps, games, levels and pictures. Sends only what changed
#   aordos.ps1 put my-level.rbxl     keeps your own app, game or level in the folder "mine" on the chip. NAME.luau and NAME.rbxl beside each other go together
#   aordos.ps1 push my-app.luau      runs an app on the GIGA at once, until the next restart
#   aordos.ps1 shot picture.png      saves what is on the screen
#   aordos.ps1 online                gives Aordos the internet of this PC through the cable, until Ctrl+C. Also inside do: "online; open claude; wait 5000"
#   aordos.ps1 notify "Build done"  shows a message on Aordos
#   aordos.ps1 test [apps|games|cycles|levels|files]   runs the apps in firmware/aordos/tests, which misbehave on purpose, opens and closes apps many times, plays every level (half a minute each; with a second word only that one), and restarts the GIGA suddenly while it writes files
#   aordos.ps1 do "open pong; wait 500; shot a.png; stat; log"
#     profile 3 shows where the time goes, for 3 seconds
#     files (how full the chip is), files list, files remove mine/NAME.luau, files setup (formats our part of an empty chip), files setup again (erases all files)
#     for tests: files missing (restarts as if there were no chip, until the next restart), files damage NAME, files damage last NAME (its last block), files speed, files many (150 saves in 50 files), files others (checksums of the parts of the chip that are not ours: they must never change)
#     also: home, tap X Y, down FINGER X Y, up FINGER, key NAME down|up, time, cycle APP TIMES, state, game (speed of the running game), bench3d PARTS, restart, ping, light on|off (off: everything keeps running in the dark until somebody touches the screen), rest, finger X Y (like a real one: it also wakes the screen)
param([Parameter(Mandatory)][string]$Command, [string]$Argument, [string]$Only)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot; $sketch = "$root\firmware\aordos"; $build = "$root\build\aordos"; $fqbn = 'arduino:mbed_giga:giga'
$LIMIT_ALL = 1450KB; $LIMIT_LUAU = 650KB   # from docs/open-source-and-budget.md
$BUILT_IN = 'home', 'system'   # these two apps are part of the program, so that Aordos always starts. Everything else goes on the chip
$cli = (Get-Command arduino-cli -ErrorAction SilentlyContinue).Source; if (-not $cli) { $cli = "$env:ProgramFiles\Arduino CLI\arduino-cli.exe" }

function Find-Giga {
  $live = [IO.Ports.SerialPort]::GetPortNames()
  foreach ($id in '0266', '0366') {
    foreach ($k in Get-ChildItem "HKLM:\SYSTEM\CurrentControlSet\Enum\USB" -ErrorAction SilentlyContinue | Where-Object { $_.PSChildName -like "VID_2341&PID_$id*" }) {
      foreach ($d in Get-ChildItem $k.PSPath) { $p = (Get-ItemProperty "$($d.PSPath)\Device Parameters" -ErrorAction SilentlyContinue).PortName; if ($p -and $live -contains $p) { return $p } }
    }
  }
  throw 'The GIGA is not connected.'
}

# Packs a place file as a whole with zstd, which Windows' own tar can do. In front stand 'AORZ' and the full size
function Get-PackedPlace([string]$file) {
  $plain = [IO.File]::ReadAllBytes($file); if ($plain.Length -gt 1600KB) { return , $plain }   # unpacked as a whole it would take too much memory. Its pieces are packed already, if it comes from Roblox Studio
  New-Item -ItemType Directory -Force $build | Out-Null; $to = "$build\place.zst"
  & "$env:SystemRoot\System32\tar.exe" --format=raw --options 'zstd:compression-level=19' --zstd -cf $to -C (Split-Path $file) (Split-Path $file -Leaf)
  if ($LASTEXITCODE) { return , $plain }   # an older Windows: then it just stays larger
  $packed = [Text.Encoding]::ASCII.GetBytes('AORZ') + [BitConverter]::GetBytes([uint32]$plain.Length) + [IO.File]::ReadAllBytes($to)
  if ($packed.Length -lt $plain.Length) { , $packed } else { , $plain }
}
function Get-Text([string]$file) { [IO.File]::ReadAllText($file) -replace "`r", '' }
function Invoke-Build {
  $s = New-Object Text.StringBuilder
  [void]$s.Append("// Made by tools/aordos.ps1 from firmware/aordos/apps. Do not edit.`n")
  foreach ($n in $BUILT_IN) { $t = Get-Text "$sketch\apps\$n.luau"; if ($t.Contains(')LUAU"')) { throw "$n contains )LUAU`"" }; [void]$s.Append("static const char APP_$n[] = R`"LUAU($t)LUAU`";`n") }
  [void]$s.Append("static const struct { const char *id, *source; size_t size; } BUILT_IN[] = {`n"); foreach ($n in $BUILT_IN) { [void]$s.Append("  { `"$n`", APP_$n, sizeof APP_$n - 1 },`n") }
  $new = $s.Append("};`n").ToString(); $h = "$sketch\src\core\apps_data.h"; if (-not (Test-Path $h) -or [IO.File]::ReadAllText($h) -ne $new) { [IO.File]::WriteAllText($h, $new, (New-Object Text.UTF8Encoding $false)) }
  New-Item -ItemType Directory -Force $build | Out-Null
  $ErrorActionPreference = 'Continue'
  $log = & $cli compile --no-color --warnings default --fqbn $fqbn --libraries "$root\libraries" --build-path $build $sketch 2>&1 | ForEach-Object { "$_" }
  $code = $LASTEXITCODE; $ErrorActionPreference = 'Stop'
  $log | Where-Object { $_ -match 'aordos.*(error|warning):|undefined reference|error:' } | Select-Object -First 25
  if ($code) { $log | Select-Object -Last 5; throw 'The build failed.' }
  $size = 0; $ram = 0
  if (($log -join "`n") -match '(\d+) byte[^\d]+\((\d+)%\)[\s\S]*?(\d+) byte[^\d]+\((\d+)%\)') { $size = [int]$Matches[1]; $ram = [int]$Matches[3] }
  $luau = 0; foreach ($m in [regex]::Matches([IO.File]::ReadAllText("$build\aordos.ino.map"), '0x0*(80[4-9a-f][0-9a-f]{4}|81[0-9a-f]{5})\s+0x([0-9a-f]+)\s+\S*libluau(compiler)?\.a')) { $luau += [Convert]::ToInt32($m.Groups[2].Value, 16) }
  'Storage {0:N0} bytes = {1:N0} KB of 1,536 KB usable (limit {2} KB). Luau and its compiler: {3:N0} KB (limit {4} KB)' -f $size, ($size / 1KB), ($LIMIT_ALL / 1KB), ($luau / 1KB), ($LIMIT_LUAU / 1KB)
  'Fast memory in use from the start: {0:N0} bytes = {1:N0} KB of 511 KB' -f $ram, ($ram / 1KB)
  if (-not $size -or -not $luau) { throw 'Could not read the sizes.' }
  if ($size -gt $LIMIT_ALL -or $luau -gt $LIMIT_LUAU) { throw 'Aordos is over its storage limit.' }
}

function Invoke-Upload {
  try { Open-Giga; [void](Get-Answer 'net pause'); $port.Close() } catch {}   # it may not run Aordos yet
  $ErrorActionPreference = 'Continue'
  for ($try = 1; $try -le 3; $try++) {   # now and then the GIGA misses the request to switch to upload mode
    $log = & $cli upload --no-color -p (Find-Giga) --fqbn $fqbn --input-dir $build $sketch 2>&1 | ForEach-Object { "$_" }
    if (-not $LASTEXITCODE) { break }
    if ($try -lt 3) { 'The upload did not start, trying again.'; Start-Sleep 3 }
  }
  if ($LASTEXITCODE) { $log | Select-Object -Last 8; throw 'The upload failed.' }
  $ErrorActionPreference = 'Stop'; 'Uploaded.'
  Wait-Giga
  try { Send-Line 'time'; Invoke-Sync } finally { $port.Close() }
}

$script:port = $null
function Open-Giga {
  $p = New-Object IO.Ports.SerialPort (Find-Giga), 115200
  $p.DtrEnable = $true; $p.RtsEnable = $true; $p.ReadTimeout = 12000; $p.WriteTimeout = 3000; $p.ReadBufferSize = 1MB; $p.NewLine = "`n"; $p.Encoding = [Text.Encoding]::UTF8
  $p.Open(); $script:port = $p; Start-Sleep -Milliseconds 80; $p.DiscardInBuffer(); $p.ReadTimeout = 2500; try { $p.WriteLine('ping'); $r = $p.ReadLine() } catch { $p.Close(); throw }; $p.ReadTimeout = 12000   # closed, or the next try would find the port taken
  if ($r -notlike 'AORDOS*') { $p.Close(); throw "Unexpected answer: $r" }
}
# ---- Internet through the cable ----
# Aordos encrypts everything itself. The PC only opens the connection to the server and passes the bytes on, so it cannot read them.
# Lines that begin with ~ belong to that, see src/hw/net.cpp. "pretend" is a made-up server for tests, tests/pc/pretend.py
$script:relay = $null
function Start-Relay {
  if (-not ('AordosRelay' -as [type])) { Add-Type -TypeDefinition @'
using System; using System.Collections.Generic; using System.IO.Ports; using System.Net.Sockets; using System.Text; using System.Threading;
public class AordosRelay {
  readonly SerialPort port; TcpClient to; readonly StringBuilder line = new StringBuilder(); readonly Queue<string> lines = new Queue<string>(); readonly byte[] part = new byte[768];
  int waiting; public int Opened; public long In, Out; public string Last = "";   // waiting: sent to the GIGA, but not read there yet. It has room for 16 KB
  public AordosRelay(SerialPort p) { port = p; port.WriteLine("~+"); }
  void Close() { if (to != null) { try { to.Close(); } catch {} to = null; } }
  public void Stop() { Close(); try { port.WriteLine("~-"); } catch {} }
  void Take(string s) {
    if (s.StartsWith("~o ")) {
      Close(); waiting = 0; string[] w = s.Split(' '); Last = w[1];
      try {
        bool pretend = w[1] == "pretend"; var c = new TcpClient(); var r = c.BeginConnect(pretend ? "127.0.0.1" : w[1], pretend ? 8765 : int.Parse(w[2]), null, null);
        if (!r.AsyncWaitHandle.WaitOne(8000)) { c.Close(); throw new Exception("no answer"); }
        c.EndConnect(r); c.NoDelay = true; to = c; Opened++; port.WriteLine("~o");
      } catch { port.WriteLine("~e"); }
    } else if (s.StartsWith("~s ")) { if (to != null) try { byte[] b = Convert.FromBase64String(s.Substring(3)); to.GetStream().Write(b, 0, b.Length); Out += b.Length; } catch { Close(); port.WriteLine("~c"); } }
    else if (s.StartsWith("~a ")) waiting -= int.Parse(s.Substring(3));
    else if (s.StartsWith("~c")) Close();
  }
  public bool Step() {   // true: something happened
    bool any = false;
    while (port.BytesToRead > 0) { int c = port.ReadByte(); any = true; if (c != 10) { if (c != 13) line.Append((char)c); continue; } string s = line.ToString(); line.Length = 0; if (s.StartsWith("~")) { Take(s); } else lines.Enqueue(Encoding.UTF8.GetString(Encoding.GetEncoding(28591).GetBytes(s))); if (lines.Count > 0) return true; }
    if (to != null && waiting <= 16384 - part.Length) try {
      if (to.Available > 0) { int n = to.GetStream().Read(part, 0, part.Length); waiting += n; In += n; port.WriteLine("~r " + Convert.ToBase64String(part, 0, n)); any = true; }
      else if (to.Client.Poll(0, SelectMode.SelectRead) && to.Available == 0) { Close(); port.WriteLine("~c"); any = true; }
    } catch { Close(); port.WriteLine("~c"); }
    return any;
  }
  public string ReadLine() { var end = DateTime.UtcNow.AddMilliseconds(port.ReadTimeout); while (lines.Count == 0) { if (!Step()) { if (DateTime.UtcNow > end) throw new TimeoutException("The GIGA does not answer."); Thread.Sleep(1); } } return lines.Dequeue(); }
  public void Wait(int ms) { var end = DateTime.UtcNow.AddMilliseconds(ms); while (DateTime.UtcNow < end) if (!Step()) Thread.Sleep(2); }
}
'@ }
  $script:relay = New-Object AordosRelay $port
}
function Read-Line { if ($relay) { $relay.ReadLine() } else { $port.ReadLine() } }
function Read-Bytes([int]$n) { $b = New-Object byte[] $n; $k = 0; while ($k -lt $n) { $k += $port.Read($b, $k, $n - $k) }; , $b }
function Save-Shot([string]$file) {
  Add-Type -AssemblyName System.Drawing
  if (-not ('AordosShot' -as [type])) { Add-Type -TypeDefinition @'
public static class AordosShot { public static int Read(System.IO.Ports.SerialPort s, int[] px) { int k = 0; var b = new byte[4];
  while (k < px.Length) { int n = 0; while (n < 4) n += s.Read(b, n, 4 - n); int run = b[0] | b[1] << 8, c = b[2] | b[3] << 8;
    int r = c >> 11, g = c >> 5 & 63, l = c & 31, v = unchecked((int)0xFF000000) | (r * 255 / 31) << 16 | (g * 255 / 63) << 8 | l * 255 / 31; while (run-- > 0) px[k++] = v; } return k; } }
'@ }
  for ($try = 1; ; $try++) {   # now and then the USB line loses a few bytes of a picture; then ask again
    try {
      $port.ReadTimeout = 2500; $port.WriteLine('shot'); $head = Read-Line; if ($head -notmatch '^SHOT (\d+) (\d+)') { throw "Unexpected answer: $head" }
      $w = [int]$Matches[1]; $h = [int]$Matches[2]
      $px = New-Object int[] ($w * $h); [void][AordosShot]::Read($port, $px); break
    } catch { if ($try -eq 4) { throw }; for ($i = 0; $i -lt 30; $i++) { $port.DiscardInBuffer(); Start-Sleep -Milliseconds 300; if (-not $port.BytesToRead) { break } } }   # wait until the rest of the damaged one has arrived
    finally { $port.ReadTimeout = 12000 }
  }
  $bmp = New-Object Drawing.Bitmap $w, $h; $d = $bmp.LockBits((New-Object Drawing.Rectangle 0, 0, $w, $h), 'WriteOnly', 'Format32bppArgb')
  [Runtime.InteropServices.Marshal]::Copy($px, 0, $d.Scan0, $px.Length); $bmp.UnlockBits($d)
  $full = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($file); $bmp.Save($full, [Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose(); "Saved $full"
}
function Send-App([string]$file) {
  $bytes = [IO.File]::ReadAllBytes($ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($file)); $id = [IO.Path]::GetFileNameWithoutExtension($file).ToLower() -replace '[^a-z0-9_-]', ''
  if ($id.Length -gt 15) { $id = $id.Substring(0, 15) }
  $port.WriteLine("push $id $($bytes.Length)"); $r = Read-Line; if ($r -ne 'READY') { throw $r }
  for ($k = 0; $k -lt $bytes.Length; $k += 128) { $port.Write($bytes, $k, [Math]::Min(128, $bytes.Length - $k)); [void]$port.ReadByte() }
  [void](Read-Line); "$id`: $(Read-Line)"
}
# ---- Files on the chip ----
function Get-Sum([byte[]]$bytes) {   # CRC-32, the same as in src/core/files.cpp
  if (-not ('AordosSum' -as [type])) { Add-Type -TypeDefinition 'public static class AordosSum { public static string Of(byte[] b) { uint c = 0xFFFFFFFF; foreach (byte x in b) { c ^= x; for (int k = 0; k < 8; k++) c = (c & 1) != 0 ? c >> 1 ^ 0xEDB88320 : c >> 1; } return (~c).ToString("x8"); } }' }
  [AordosSum]::Of($bytes)
}
function Get-SystemFiles {   # what the folder "system" should hold
  $all = [ordered]@{}
  foreach ($f in Get-ChildItem "$sketch\apps\*.luau", "$sketch\games\*.luau") { if ($f.BaseName -notin $BUILT_IN) { $all["system/$($f.Name)"] = [Text.Encoding]::UTF8.GetBytes((Get-Text $f.FullName)) } }
  foreach ($f in Get-ChildItem "$sketch\games\*.rbxl") { $all["system/$($f.Name)"] = Get-PackedPlace $f.FullName }
  foreach ($f in Get-ChildItem "$sketch\lib\*.*") { $all["system/lib/$($f.Name)"] = [Text.Encoding]::UTF8.GetBytes((Get-Text $f.FullName)) }
  $all['system/lib/apps.md'] = [Text.Encoding]::UTF8.GetBytes((Get-Text "$root\docs\apps.md")); $all['system/lib/games.md'] = [Text.Encoding]::UTF8.GetBytes((Get-Text "$root\docs\engine-api.md"))   # Claude reads these before it writes an app or a game
  foreach ($f in Get-ChildItem "$sketch\pictures\*.jpg") { $all["system/pictures/$($f.Name)"] = [IO.File]::ReadAllBytes($f.FullName) }
  $all['system/CLASSIC-LEVELS.md'] = [IO.File]::ReadAllBytes("$sketch\games\CLASSIC-LEVELS.md")   # the licence and the makers' names belong to the levels
  foreach ($n in $all.Keys) { $leaf = Split-Path $n -Leaf; if ($leaf -notmatch $(if ($leaf -match '\.(luau|rbxl)$') { '^[a-z0-9_-]{1,15}\.\w+$' } else { '^[a-z0-9_-][a-z0-9._-]{0,38}$' })) { throw "$leaf`: the name may only have letters, digits, - and _, and up to 15 of them for an app or a game" } }
  $all
}
function Get-FileList { $port.WriteLine('files list'); while (($r = Read-Line) -ne 'END') { if ($r -notmatch '^(\S+) (\d+) ([0-9a-f]{8}) (good|damaged)$') { throw "Unexpected answer: $r" }; [pscustomobject]@{ Name = $Matches[1]; Size = [int]$Matches[2]; Sum = $Matches[3]; Good = $Matches[4] -eq 'good' } } }
function Send-File([string]$name, [byte[]]$bytes) {
  $port.WriteLine("files send $name $($bytes.Length) $(Get-Sum $bytes)"); $r = Read-Line; if ($r -ne 'READY') { throw "$name`: $r" }
  for ($k = 0; $k -lt $bytes.Length; $k += 128) { $port.Write($bytes, $k, [Math]::Min(128, $bytes.Length - $k)); [void]$port.ReadByte() }
  [void](Read-Line); $r = Read-Line; if ($r -ne 'OK') { throw "$name`: $r" }
}
function Invoke-Sync {
  $r = Get-Answer 'files'; if ($r -notmatch '^The files work|aordos\.ps1 sync$' -or $r -match 'files setup') { "No files were sent. $r"; return }
  $want = Get-SystemFiles; $have = New-Object Collections.Hashtable; $size = 0; $clock = [Diagnostics.Stopwatch]::StartNew()
  $mark = 'system/incomplete'   # lies there during a sync, so that Aordos can tell when one was not finished
  $there = @(Get-FileList); foreach ($f in $there) { if ($f.Good) { $have[$f.Name] = $f.Sum } }
  # Damaged files are removed before anything is sent: one of them can keep LittleFS from saving at all
  $gone = @($there | Where-Object { $_.Name -like 'system/*' -and $_.Name -ne $mark -and (-not $want.Contains($_.Name) -or -not $_.Good) })
  $new = @($want.Keys | Where-Object { $have[$_] -ne (Get-Sum $want[$_]) })
  $there | Where-Object { -not $_.Good -and $_.Name -like 'mine/*' } | ForEach-Object { "  $($_.Name) is damaged. It is your own file, so it stays. Remove it with: aordos.ps1 do `"files remove $($_.Name)`", then put it there again. Until then, saving other files may fail" }
  if ($gone -or $new -or $there.Name -contains $mark) {
    try {
      Send-File $mark ([byte[]](, 49))
      foreach ($f in $gone) { Remove-File $f.Name; "  removed $($f.Name)$(if (-not $f.Good) { ', it was damaged' })" }
      foreach ($n in $new) { Send-File $n $want[$n]; $size += $want[$n].Length; '  sent {0}, {1:N0} bytes' -f $n, $want[$n].Length }
      Remove-File $mark
    } finally { try { $r = Get-Answer 'files done' } catch {} }   # also after a mistake, because the list of apps has changed
  }
  $mine = @($there | Where-Object Name -like 'mine/*')
  'Files: {0} of Aordos with {1:N0} KB, {2} of your own with {3:N0} KB. Sent {4} ({5:N0} KB in {6:N0} s), removed {7}. {8}' -f $want.Count, (($want.Values | ForEach-Object Length | Measure-Object -Sum).Sum / 1KB), $mine.Count, (($mine | Measure-Object Size -Sum).Sum / 1KB), $new.Count, ($size / 1KB), $clock.Elapsed.TotalSeconds, $gone.Count, $r
}
function Remove-File([string]$name) { $r = Get-Answer "files remove $name"; if ($r -ne 'OK') { throw "$name`: $r" } }
function Send-Own([string]$file) {
  $full = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($file)
  if ($full -notmatch '\.(luau|rbxl)$' -or -not (Test-Path -LiteralPath $full)) { throw 'Give a .luau or .rbxl file.' }
  # A name is never shortened: two files could become the same one, and the second would replace the first
  $id = [IO.Path]::GetFileNameWithoutExtension($full).ToLowerInvariant(); if ($id -cnotmatch '^[a-z0-9_-]{1,15}$') { throw "Give the file another name first: up to 15 characters, and only letters, digits, - and _ (this one has $($id.Length): $id)" }
  if ($id -in $BUILT_IN) { throw "This name belongs to Aordos: $id" }
  $send = [ordered]@{}; $isGame = $false
  foreach ($end in '.luau', '.rbxl') {
    $f = [IO.Path]::ChangeExtension($full, $end); if (-not (Test-Path -LiteralPath $f)) { continue }
    if ($end -eq '.rbxl') { $isGame = $true; $send["mine/$id$end"] = Get-PackedPlace $f } else { $t = Get-Text $f; $isGame = $t -match '(?m)^--@game'; $send["mine/$id$end"] = [Text.Encoding]::UTF8.GetBytes($t) }
  }
  if ($isGame -and (Test-Path "$sketch\apps\$id.luau")) { throw "A game cannot be called $id, because it would take the place of the app with this name" }
  try { foreach ($n in $send.Keys) { Send-File $n $send[$n]; 'sent {0}, {1:N0} bytes' -f $n, $send[$n].Length } } finally { try { $r = Get-Answer 'files done' } catch { $r = 'The GIGA does not answer' } }
  $r
}
# Asks the GIGA where its processor spends the time, and looks up the names. Needs the build that is running on the GIGA
function Show-Profile([int]$seconds) {
  $tools = Split-Path (Get-ChildItem "$env:LOCALAPPDATA\Arduino15\packages\arduino\tools\arm-none-eabi-gcc\*\bin\arm-none-eabi-nm.exe" | Select-Object -Last 1).FullName; $elf = "$build\aordos.ino.elf"
  $starts = New-Object Collections.Generic.List[long]; $names = New-Object Collections.Generic.List[string]
  foreach ($l in & "$tools\arm-none-eabi-nm.exe" -C -n $elf) { if ($l -match '^(08[0-9a-f]{6}) [tTwW] (.+)') { $starts.Add([Convert]::ToInt64($Matches[1], 16)); $names.Add($Matches[2]) } }
  $port.ReadTimeout = $seconds * 1000 + 8000; $port.WriteLine("profile $seconds")
  $head = Read-Line; if ($head -notmatch '^PROFILE (\d+)') { throw "Unexpected answer: $head" }; $all = [int]$Matches[1]
  $places = @(); while (($r = Read-Line) -ne 'END') { $a, $n = $r -split ' '; $places += [pscustomobject]@{ At = [Convert]::ToInt64($a, 16); Count = [int]$n } }
  $sums = @{}
  foreach ($p in $places) { $i = $starts.BinarySearch($p.At + 16); if ($i -lt 0) { $i = (-bnot $i) - 1 }; $sums[$names[$i]] += $p.Count }
  $sums.GetEnumerator() | Sort-Object Value -Descending | Select-Object -First 22 | ForEach-Object { '{0,6:P1}  {1}' -f ($_.Value / $all), $_.Key }
  'Busiest lines:'
  $lines = @(& "$tools\arm-none-eabi-addr2line.exe" -e $elf @($places | ForEach-Object { '0x{0:x}' -f ($_.At + 16) })); $sums = @{}
  for ($i = 0; $i -lt $places.Count; $i++) { $sums[($lines[$i] -replace '^.*[\\/]src[\\/]' -replace ' \(disc.*$' -replace '^.*[\\/]mbed_giga[\\/]')] += $places[$i].Count }
  $sums.GetEnumerator() | Sort-Object Value -Descending | Select-Object -First 34 | ForEach-Object { '{0,6:P1}  {1}' -f ($_.Value / $all), $_.Key }
  $port.ReadTimeout = 12000
}
function Send-Line([string]$line) {
  $w = $line -split '\s+'
  switch ($w[0]) {
    'wait' { if ($relay) { $relay.Wait([int]$w[1]) } else { Start-Sleep -Milliseconds ([int]$w[1]) }; return }
    'online' { if (-not $relay) { Start-Relay }; return }
    'shot' { Save-Shot $line.Substring(5); return }
    'push' { Send-App $line.Substring(5); return }
    'tap' { Send-Line "down 0 $($w[1]) $($w[2])"; Start-Sleep -Milliseconds 120; Send-Line 'up 0'; return }
    'profile' { Show-Profile ([int]$w[1]); return }
    'files' { if ($w[1] -eq 'list') { Get-FileList | ForEach-Object { '{0,10:N0}  {1}{2}' -f $_.Size, $_.Name, $(if ($_.Good) { '' } else { '   DAMAGED' }) }; return } }
    'log' { $port.WriteLine('log'); while (($r = Read-Line) -ne 'END') { "  $r" }; return }
    'time' { if ($w.Count -eq 1) { $line = 'time {0} {1}' -f [int64](New-TimeSpan ([datetime]'1970-01-01') (Get-Date)).TotalSeconds, [int][TimeZoneInfo]::Local.GetUtcOffset((Get-Date)).TotalMinutes } }   # or: time SECONDS, to see another time of day
  }
  $port.WriteLine($line)
  try { if ($w[0] -in 'state', 'stat', 'game', 'ping') { $port.ReadTimeout = 2500 }; if ($w[0] -eq 'files') { $port.ReadTimeout = 60000 }; $r = Read-Line }
  catch { if ($port.ReadTimeout -ne 2500) { throw }; $port.DiscardInBuffer(); $port.WriteLine($line); $r = Read-Line }   # once in a while a question gets lost
  finally { $port.ReadTimeout = 12000 }
  if ($r -ne 'OK') { $r }
}

function Get-Answer([string]$line) { $port.WriteLine($line); Read-Line }
function Get-Log { $port.WriteLine('log'); while (($r = Read-Line) -ne 'END') { $r } }
function Wait-Giga {   # after a restart. Late answers to earlier tries are thrown away, or every later answer would belong to the question before
  try { $port.Close() } catch {}
  for ($i = 0; ; $i++) { Start-Sleep -Milliseconds 300; try { Open-Giga; Start-Sleep -Milliseconds 200; $port.DiscardInBuffer(); return } catch { if ($i -eq 50) { throw 'The GIGA did not come back.' } } }
}
function Get-Others { (Get-FileList | Where-Object Name -notlike 'mine/trial-*' | ForEach-Object { "$($_.Name) $($_.Size) $($_.Sum) $($_.Good)" }) -join "`n" }
function Test-Files([int]$restarts) {   # gives a line for each test; those that begin with FAIL are counted by the caller
  if ((Get-Answer 'files') -notlike 'The files work*') { 'FAIL  the files do not work, so they were not tested'; return }
  for ($i = 0; $i -lt 40 -and (Get-Answer 'net') -like '*connecting*'; $i++) { Start-Sleep 1 }   # while the radio starts, saving takes up to 3 seconds
  $before = Get-Others; if ($before -match 'False') { 'FAIL  a file is damaged already:'; $before; return }
  $port.ReadTimeout = 60000; $r = Get-Answer 'files many'; $port.ReadTimeout = 12000; "$(if ($r -like 'good*' -and (Get-Others) -eq $before) { 'ok  ' } else { 'FAIL' })  many files: $r"
  # Sudden restarts while files are saved and removed
  [void](Get-Answer 'files trial begin'); $random = New-Object Random; $bad = 0; $cuts = @{}
  for ($k = 1; $k -le $restarts; $k++) {
    $us = $random.Next(1000, 1600000); [void](Get-Answer "files trial $us"); Start-Sleep -Milliseconds ($us / 1000 + 300); Wait-Giga
    $r = Get-Answer 'files trial'; if ($r -match 'cut (\w+ \w)') { $cuts[$Matches[1]]++ }
    if ($r -notlike 'good*') { $bad++; "FAIL  restart $k after $us us: $r | $(Get-Answer 'files')" } elseif ((Get-Others) -ne $before) { $bad++; "FAIL  restart $k after $us us: other files have changed" }
  }
  if (-not $bad) { 'ok    {0} sudden restarts ({1}): every file is the old or the new one, all others are unharmed' -f $restarts, (($cuts.GetEnumerator() | Sort-Object Name | ForEach-Object { "$($_.Value) while $($_.Name)" }) -join ', ') }
  foreach ($n in 'a', 'b') { [void](Get-Answer "files remove mine/trial-$n.bin") }
  # A damaged file
  $text = [Text.Encoding]::UTF8.GetBytes("--@name Spoiled`nlocal app = {}`n" + ("-- nothing`n" * 600) + "return app`n")
  Send-File 'mine/spoiled.luau' $text; [void](Get-Answer 'files done'); [void](Get-Answer 'files damage mine/spoiled.luau'); [void](Get-Log)
  $seen = (Get-FileList | Where-Object Name -eq 'mine/spoiled.luau').Good -eq $false; Send-Line 'open spoiled'; Start-Sleep 1; $state = Get-Answer 'state'; $log = (Get-Log) -join ' '
  "$(if ($seen -and $state -eq 'spoiled failed' -and $log -like '*it is damaged*') { 'ok  ' } else { 'FAIL' })  a damaged file: $log"
  Send-Line 'home'; [void](Get-Answer 'files remove mine/spoiled.luau'); [void](Get-Answer 'files done')
  # A file whose way from block to block is lost: from the next start on, LittleFS can save nothing more. A sync must repair that
  [void](Get-Answer 'files damage last system/feed-okan.luau'); [void](Get-Answer 'restart'); Start-Sleep -Milliseconds 500; Wait-Giga; $state = Get-Answer 'files'; try { Send-File 'mine/spoiled.luau' $text; $r = 'saving worked' } catch { $r = "$_" }
  $done = @(Invoke-Sync)[-1]; $same = (Get-Others) -eq $before
  "$(if ($state -like 'A file on the built-in chip is damaged*' -and $r -like '*is in the way*' -and $done -like '*The files work*' -and $same) { 'ok  ' } else { 'FAIL' })  a file with a lost block: $r | after a sync: $($done -replace '^.*(?=Sent)')"
  # Without the chip. Never send "files setup again" from here: if the chip were not hidden, that would erase the user's own files
  [void](Get-Answer 'files missing'); Start-Sleep -Milliseconds 500; Wait-Giga; $r = Get-Answer 'files'
  if ($r -notlike '*does not answer*') { "FAIL  the chip should be hidden now: $r" } else {
    $state = Get-Answer 'state'; $pong = Get-Answer 'open pong'; $sys = Get-Answer 'open system'; Start-Sleep 1; $open = Get-Answer 'state'; $setup = Get-Answer 'files setup'
    "$(if ($state -eq 'home running' -and $pong -like 'ERR*' -and $sys -eq 'OK' -and $open -eq 'system running' -and $setup -like 'ERR*') { 'ok  ' } else { 'FAIL' })  without the chip: $state, $open, pong: $pong, setup: $setup"
  }
  [void](Get-Answer 'restart'); Start-Sleep -Milliseconds 500; Wait-Giga; $same = (Get-Others) -eq $before
  "$(if ($same) { 'ok  ' } else { 'FAIL' })  afterwards: $(Get-Answer 'files')"
}
# Opens every game five times, then walks, jumps and uses every tool in it
function Test-Levels {
  foreach ($g in Get-ChildItem "$sketch\games\*.luau" | Where-Object { -not $Only -or $_.BaseName -eq $Only } | ForEach-Object BaseName) {
    [void](Get-Log); Send-Line "cycle worlds $g 5"; $done = $null; for ($i = 0; $i -lt 240 -and -not $done; $i++) { Start-Sleep -Milliseconds 250; $done = Get-Log | Where-Object { $_ -match 'done|stopped|behind' } }
    $lost = if ("$done" -match 'slow memory ([+-]\d+) bytes') { [int]$Matches[1] } else { 999999 }
    Send-Line "open worlds $g"; Start-Sleep 1; $slowest = 99.0; $sum = 0; $n = 0; $most = 0; $luau = 0; $bad = ''; $clock = [Diagnostics.Stopwatch]::StartNew(); $k = 0
    Send-Line 'down 0 130 360'
    while ($clock.Elapsed.TotalSeconds -lt 26) {
      $a = $k * 1.1; Send-Line ('down 0 {0} {1}' -f [int](130 + 60 * [Math]::Sin($a)), [int](360 - 60 * [Math]::Cos($a)))   # walks in circles that get nowhere twice
      if ($k % 3 -eq 1) { Send-Line 'down 1 700 370'; Start-Sleep -Milliseconds 90; Send-Line 'up 1' }
      if ($k % 4 -eq 2) { Send-Line "key $([int]($k / 4) % 8 + 1) down"; Send-Line "key $([int]($k / 4) % 8 + 1) up" }   # the next tool
      if ($k % 2) { Send-Line 'down 2 430 200'; Start-Sleep -Milliseconds 60; Send-Line 'up 2' }
      Start-Sleep -Milliseconds 700; $k++
      $r = Get-Answer 'game'; if ($r -match 'Luau (\d+) KB, engine (\d+) KB') { $luau = [Math]::Max($luau, [int]$Matches[1]); $most = [Math]::Max($most, [int]$Matches[2]) }; if ($r -match 'stopped: (.+)') { $bad = $Matches[1]; break }
      if ((Get-Answer 'stat') -match '^fps ([\d.]+)') { $f = [double]$Matches[1]; if ($k -gt 4) { $slowest = [Math]::Min($slowest, $f); $sum += $f; $n++ } }
    }
    Send-Line 'up 0'; $state = Get-Answer 'state'; if ($state -ne 'worlds running') { $bad = $state }
    $log = Get-Log; $open = if (($log -join ' ') -match 'opened in (\d+) ms') { $Matches[1] }; Send-Line 'home'; Start-Sleep 1; if (Get-Log | Where-Object { $_ -match 'left \d+ bytes behind' }) { $bad += ' lost memory' }
    '{0}  {1,-15} opens in {2,5} ms, pictures a second: {3,4:N1}, at the slowest {4,4:N1}, engine {5,5} KB, Luau {6,4} KB, 5 times opened: {7:+0;-0;0} bytes {8}' -f $(if ($bad -or [Math]::Abs($lost) -ge 400) { 'FAIL' } else { 'ok  ' }), $g, $open, ($sum / [Math]::Max($n, 1)), $slowest, $most, $luau, $lost, $bad
  }
}
function Invoke-Test([string]$which) {
  $bad = 0
  $files = @(); if ($which -in '', 'apps') { $files += Get-ChildItem "$sketch\tests\*.luau" }; if ($which -in '', 'games') { $files += Get-ChildItem "$sketch\tests\games\*.luau" }
  foreach ($f in $files) {
    $text = [IO.File]::ReadAllText($f.FullName); $expect = [regex]::Match($text, '--@expect (.+)').Groups[1].Value.Trim(); $keeps = $text.Contains('--@keeps-running')
    [void](Get-Log); $sent = @(Send-App $f.FullName)[-1]; $all = @(); $state = ''
    if ($sent -match ': ERR') { $bad++; "FAIL  $sent"; continue }
    for ($i = 0; $i -lt 700; $i++) { Start-Sleep -Milliseconds 100; $state = Get-Answer 'state'; $all += @(Get-Log); if (($all -join "`n").Contains($expect) -and ($keeps -or $state -like '*failed')) { break } }
    $ok = ($all -join "`n").Contains($expect) -and ($keeps -eq ($state -notlike '*failed'))
    if ($state -like '*failed') { Send-Line 'tap 200 424' } else { Send-Line 'home' }   # the Home button of the error screen
    for ($i = 0; $i -lt 40; $i++) { Start-Sleep -Milliseconds 200; $back = Get-Answer 'state'; if ($back -eq 'home running') { break } }; if ($back -ne 'home running') { $ok = $false }
    '{0}  {1,-11} {2}' -f $(if ($ok) { 'ok  ' } else { $bad++; 'FAIL' }), $f.BaseName, (($all | Select-Object -First 1) -replace '^Test: ', '')
    if (-not $ok) { "      expected: $expect | state: $state | afterwards: $back" }
    $all += @(Get-Log)
    if ($all -match 'left \d+ bytes behind') { $bad++; '      lost memory' }
  }
  if ($which -in '', 'apps') {   # an app from the folder "mine" must not reach what belongs to others
    Send-File 'mine/trial-stranger.luau' ([Text.Encoding]::UTF8.GetBytes((Get-Text "$sketch\tests\mine\trial-stranger.luau"))); [void](Get-Answer 'files done'); [void](Get-Log); Send-Line 'open trial-stranger'; Start-Sleep 2; $all = (Get-Log) -join ' '
    '{0}  {1,-11} {2}' -f $(if ($all -match 'stranger: 19 doors are closed') { 'ok  ' } else { $bad++; 'FAIL' }), 'stranger', $all.Trim()
    Send-Line 'home'; Start-Sleep 1; [void](Get-Answer 'files remove mine/trial-stranger.luau'); [void](Get-Answer 'files done')
  }
  foreach ($app in $(if ($which -in '', 'cycles') { 'pong', 'system', 'feed-okan', 'worlds sky-steps', 'worlds sword-fight', 'notes', 'files', 'code', 'claude', 'desk', 'settings', 'shortcuts' })) { [void](Get-Log); Send-Line "cycle $app $(if ($app -match '^(pong|sys|feed|wor)') { 50 } else { 20 })"; $done = $null; for ($i = 0; $i -lt 280 -and -not $done; $i++) { Start-Sleep -Milliseconds 250; $done = Get-Log | Where-Object { $_ -match 'done|stopped|behind' } }
    # The home screen itself may use a few bytes more or less, but losing only 16 bytes per round would already be 800
    $ok = "$done" -match 'slow memory ([+-]\d+) bytes' -and [Math]::Abs([int]$Matches[1]) -lt 400; if (-not $ok) { $bad++ }; '{0}  {1}' -f $(if ($ok) { 'ok  ' } else { 'FAIL' }), "$done" }
  if ($which -in '', 'levels') { Test-Levels | ForEach-Object { $_; if ($_ -like 'FAIL*') { $bad++ } } }
  if ($which -in '', 'files') { Test-Files 50 | ForEach-Object { $_; if ($_ -like 'FAIL*') { $bad++ } } }
  $m = Get-Answer 'memtest'; if ($m -notmatch ' 0 mistakes, everything back') { $bad++; 'FAIL' }; $m
  Get-Answer 'stat'
  Send-Line 'restart'   # forgets the test apps
  if ($bad) { throw "$bad problems" } else { 'All good.' }
}

switch ($Command) {
  'build' { Invoke-Build }
  'upload' { Invoke-Upload }
  'run' { Invoke-Build; Invoke-Upload }
  'sync' { Open-Giga; try { Invoke-Sync } finally { $port.Close() } }
  'put' { Open-Giga; try { Send-Own $Argument } finally { $port.Close() } }
  'test' { Open-Giga; try { Invoke-Test $Argument } finally { $port.Close() } }
  'online' {
    Open-Giga; try { Start-Relay; 'Aordos uses the internet of this PC. Ctrl+C stops it.'; $seen = 0; while ($true) { $relay.Wait(1000); if ($relay.Opened -ne $seen) { $seen = $relay.Opened; '{0:HH:mm:ss}  {1}' -f (Get-Date), $relay.Last } } }
    finally { if ($relay) { $relay.Stop() }; $port.Close() }
  }
  'notify' { Open-Giga; try { Send-Line "notify $($Argument -replace '[\r\n]+', ' ')" } finally { $port.Close() } }
  default {
    $lines = if ($Command -eq 'do') { $Argument -split ';' | ForEach-Object Trim | Where-Object { $_ } } else { , "$Command $Argument".Trim() }
    Open-Giga; try { foreach ($l in $lines) { Send-Line $l } } finally { if ($relay) { $relay.Stop() }; $port.Close() }
  }
}
