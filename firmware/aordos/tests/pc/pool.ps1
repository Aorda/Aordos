# For the other scripts here: runs many programs, several at the same time. Each job has Exe, Args and Out, the file for what
# it prints; afterwards also Code and Text. Whoever takes longer than $seconds is stopped and gets the code -1
function Invoke-Pool($jobs, [int]$atOnce = 8, [int]$seconds = 60) {
  $open = New-Object Collections.ArrayList; $next = 0
  while ($next -lt $jobs.Count -or $open.Count) {
    while ($next -lt $jobs.Count -and $open.Count -lt $atOnce) {
      $j = $jobs[$next++]; $p = New-Object Diagnostics.Process; $i = $p.StartInfo; $i.FileName = $j.Exe; $i.Arguments = $j.Args; $i.UseShellExecute = $false; $i.RedirectStandardOutput = $true; $i.CreateNoWindow = $true
      [void]$p.Start(); $j.Process = $p; $j.Reading = $p.StandardOutput.ReadToEndAsync(); $j.Began = Get-Date; [void]$open.Add($j)
    }
    foreach ($j in @($open)) {
      $late = ((Get-Date) - $j.Began).TotalSeconds -gt $seconds
      if ($late -and -not $j.Process.HasExited) { $j.Process.Kill() }
      if ($j.Process.WaitForExit(2)) { $j.Code = if ($late) { -1 } else { $j.Process.ExitCode }; $j.Text = $j.Reading.Result; if ($j.Out) { [IO.File]::WriteAllText($j.Out, $j.Text) }; $open.Remove($j) }
    }
  }
}
