# Gives the GIGA the API key for the Claude app. Run it yourself: it asks for the key and does not show it.
#   powershell -ExecutionPolicy Bypass -File tools\claude-key.ps1
# You get a key at platform.claude.com, under API keys. Best make one only for Aordos, in a workspace of its own with a spending limit:
# the GIGA keeps it unencrypted, so somebody who has your GIGA and knows how could read it. If you lose it, delete the key there.
# The key is not written to a file on the PC and not sent anywhere but over the USB cable. On the GIGA only the Claude app can use it, and no app can read it.
$ErrorActionPreference = 'Stop'
do {
  $secret = Read-Host 'API key (it stays hidden)' -AsSecureString; $pointer = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($secret)
  try { $fits = [Runtime.InteropServices.Marshal]::PtrToStringBSTR($pointer) -cmatch '^sk-ant-[A-Za-z0-9_-]{20,250}$' } finally { [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($pointer) }
  if (-not $fits) { 'That is not a key for the API. It begins with sk-ant-. Please copy it again as a whole.' }
} until ($fits)

function Find-Port {
  $live = [IO.Ports.SerialPort]::GetPortNames()
  foreach ($k in Get-ChildItem 'HKLM:\SYSTEM\CurrentControlSet\Enum\USB' -ErrorAction SilentlyContinue | Where-Object { $_.PSChildName -like 'VID_2341&PID_0266*' }) {
    foreach ($d in Get-ChildItem $k.PSPath) { $p = (Get-ItemProperty "$($d.PSPath)\Device Parameters" -ErrorAction SilentlyContinue).PortName; if ($p -and $live -contains $p) { return $p } }
  }
}
for ($try = 1; $try -le 100; $try++) {   # another program may be using the GIGA for a while
  $port = $null
  try {
    $where = Find-Port; if (-not $where) { throw 'the GIGA is not connected' }
    $port = New-Object IO.Ports.SerialPort $where, 115200; $port.DtrEnable = $true; $port.ReadTimeout = 3000; $port.WriteTimeout = 3000; $port.NewLine = "`n"; $port.Open()
    Start-Sleep -Milliseconds 100; $port.DiscardInBuffer(); $port.WriteLine('ping'); if ($port.ReadLine() -notlike 'AORDOS*') { throw 'an unexpected answer' }
    $pointer = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($secret)
    try { $port.WriteLine("claude key $([Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes([Runtime.InteropServices.Marshal]::PtrToStringBSTR($pointer))))") } finally { [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($pointer) }
    $answer = $port.ReadLine(); if ($answer -ne 'OK') { throw "the GIGA says: $answer" }
    'Done. Open Claude on Aordos.'; $secret.Dispose(); exit 0
  } catch { if ($try % 20 -eq 1) { "Trying again until it works ($($_.Exception.Message))" }; Start-Sleep 3 } finally { if ($port) { $port.Dispose() } }
}
'It did not work. Is another window using the GIGA?'; exit 1
