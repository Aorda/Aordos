# Tells the GIGA which Wi-Fi to use, without typing it on the small screen. Run it yourself: it asks for the name and the password.
#   powershell -ExecutionPolicy Bypass -File tools\wifi.ps1
# The password is not shown, not written to a file and not sent anywhere but over the USB cable to the GIGA, which then remembers it.
# With -Wait it waits until the file build\wifi-ready.txt exists: for a version of Aordos that is still being built.
param([switch]$Wait)
$ErrorActionPreference = 'Stop'; $root = Split-Path $PSScriptRoot; $ready = "$root\build\wifi-ready.txt"
'The GIGA can only use 2.4 GHz networks.'
do { $name = (Read-Host 'Name of the network').Trim(); $bytes = [Text.Encoding]::UTF8.GetByteCount($name); if ($bytes -lt 1 -or $bytes -gt 32) { 'A name has 1 to 32 characters.' } } until ($bytes -ge 1 -and $bytes -le 32)
do {
  $secret = Read-Host 'Password (it stays hidden; empty if the network has none)' -AsSecureString
  $fits = $secret.Length -eq 0 -or ($secret.Length -ge 8 -and $secret.Length -le 63); if (-not $fits) { 'A Wi-Fi password has 8 to 63 characters. Please try again.' }
} until ($fits)

function Find-Port {
  $live = [IO.Ports.SerialPort]::GetPortNames()
  foreach ($k in Get-ChildItem 'HKLM:\SYSTEM\CurrentControlSet\Enum\USB' -ErrorAction SilentlyContinue | Where-Object { $_.PSChildName -like 'VID_2341&PID_0266*' }) {
    foreach ($d in Get-ChildItem $k.PSPath) { $p = (Get-ItemProperty "$($d.PSPath)\Device Parameters" -ErrorAction SilentlyContinue).PortName; if ($p -and $live -contains $p) { return $p } }
  }
}
if ($Wait -and -not (Test-Path $ready)) { 'Thank you. Leave this window open. It waits until Aordos can use Wi-Fi, and then sends both by itself.'; while (-not (Test-Path $ready)) { Start-Sleep 5 } }

for ($try = 1; $try -le 400; $try++) {   # another program may be using the GIGA for a while
  $port = $null
  try {
    $where = Find-Port; if (-not $where) { throw 'not connected' }
    $port = New-Object IO.Ports.SerialPort $where, 115200; $port.DtrEnable = $true; $port.ReadTimeout = 3000; $port.WriteTimeout = 3000; $port.NewLine = "`n"; $port.Open()
    Start-Sleep -Milliseconds 100; $port.DiscardInBuffer(); $port.WriteLine('ping'); if ($port.ReadLine() -notlike 'AORDOS*') { throw 'an unexpected answer' }
    $pointer = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($secret)
    try { $port.WriteLine("net join $([Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($name))) $([Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes([Runtime.InteropServices.Marshal]::PtrToStringBSTR($pointer))))") }
    finally { [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($pointer) }
    $answer = $port.ReadLine(); if ($answer -ne 'OK') { throw "the GIGA says: $answer" }
    'The GIGA has it and is connecting. You can close this window.'; $secret.Dispose(); exit 0
  } catch { if ($try % 20 -eq 1) { "Trying again until it works ($($_.Exception.Message))" }; Start-Sleep 3 } finally { if ($port) { $port.Dispose() } }
}
'It did not work. You can enter the network in Settings on Aordos instead.'; exit 1
