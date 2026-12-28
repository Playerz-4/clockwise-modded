# CI only (real Windows): are the pets in front of a fullscreen window that is always-on-top, like many games make?
#   powershell -File tests/fullscreen_windows.ps1 -Exe path\Clockwise.exe -Name label
param([string]$Exe, [string]$Name)
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type @"
using System; using System.Text; using System.Runtime.InteropServices; using System.Collections.Generic;
public class W {
  delegate bool P(IntPtr h, IntPtr l);
  [DllImport("user32")] static extern bool EnumWindows(P p, IntPtr l);
  [DllImport("user32", CharSet=CharSet.Unicode)] static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
  [DllImport("user32")] static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32")] public static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int w, int t, uint f);
  // front to back: how many pets are before / after the game
  public static int[] Count(IntPtr game) { int f = 0, b = 0; bool seen = false;
    EnumWindows((h, l) => { if (h == game) seen = true; var s = new StringBuilder(64); GetClassNameW(h, s, 64);
      if (s.ToString() == "ClockwiseFamilyPet" && IsWindowVisible(h)) { if (seen) b++; else f++; } return true; }, IntPtr.Zero);
    return new[] { f, b }; }
}
"@
$app = Start-Process $Exe -PassThru
Start-Sleep 8
$b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
$g = New-Object System.Windows.Forms.Form
$g.FormBorderStyle = 'None'; $g.StartPosition = 'Manual'; $g.Bounds = $b; $g.BackColor = 'Magenta'; $g.TopMost = $true; $g.Text = 'fake game'
$g.Show(); $g.Activate(); [void][W]::SetForegroundWindow($g.Handle)
$hidden = 0; $total = 0; $worst = 0; $run = 0
# the game asks for the top again every 3 seconds, as games do when they get the focus back
$t = [Diagnostics.Stopwatch]::StartNew(); $next = 0
while ($t.ElapsedMilliseconds -lt 15000) {
  if ($t.ElapsedMilliseconds -ge $next) { [void][W]::SetWindowPos($g.Handle, [IntPtr](-1), 0, 0, 0, 0, 0x3); $next += 3000 }
  [System.Windows.Forms.Application]::DoEvents()
  $c = [W]::Count($g.Handle); $total++
  if ($c[1] -gt 0 -or $c[0] -eq 0) { if (!$run) { $run = $t.ElapsedMilliseconds + 1 }; $hidden++; $worst = [Math]::Max($worst, $t.ElapsedMilliseconds + 1 - $run) } else { $run = 0 }
  Start-Sleep -Milliseconds 20
}
$bmp = New-Object System.Drawing.Bitmap $b.Width, $b.Height
[System.Drawing.Graphics]::FromImage($bmp).CopyFromScreen(0, 0, 0, 0, $bmp.Size); $bmp.Save("$PWD\fullscreen-$Name.png")
$px = 0; for ($y = 0; $y -lt $b.Height; $y += 4) { for ($x = 0; $x -lt $b.Width; $x += 4) { $q = $bmp.GetPixel($x, $y); if (!($q.R -eq 255 -and $q.G -eq 0 -and $q.B -eq 255)) { $px++ } } }
$fg = [W]::GetForegroundWindow() -eq $g.Handle
Write-Host ("{0}: screen {1}x{2}, game in front: {3}, app alive: {4}, pets hidden {5:P0} of the time, longest {6} ms, pet pixels on screen at the end {7}" -f $Name, $b.Width, $b.Height, $fg, (!$app.HasExited), ($hidden / $total), $worst, $px)
$g.Close(); Stop-Process -Id $app.Id -Force -ErrorAction SilentlyContinue; Get-Process ClockwiseStudio -ErrorAction SilentlyContinue | Stop-Process -Force
if ($app.HasExited -eq $null -or $worst -gt 700 -or $px -lt 20) { exit 1 }
