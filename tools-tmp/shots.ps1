Add-Type -AssemblyName System.Drawing
Add-Type @"
using System; using System.Text; using System.Runtime.InteropServices;
public static class W {
  [StructLayout(LayoutKind.Sequential)] public struct R { public int L, T, Rt, B; }
  [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern bool IsWindowEnabled(IntPtr h);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int w, int g, uint f);
  [DllImport("dwmapi.dll")] public static extern int DwmGetWindowAttribute(IntPtr h, int a, out R r, int s);
  public static string Text(IntPtr h) { var s = new StringBuilder(200); GetWindowText(h, s, 200); return s.ToString(); }
}
"@
[void][W]::SetProcessDPIAware(); New-Item -ItemType Directory -Force shots | Out-Null
function Shot($h, $name) {
  $r = New-Object W+R; [void][W]::DwmGetWindowAttribute($h, 9, [ref]$r, 16)
  $b = New-Object Drawing.Bitmap ($r.Rt - $r.L), ($r.B - $r.T); $g = [Drawing.Graphics]::FromImage($b)
  $g.CopyFromScreen($r.L, $r.T, 0, 0, $b.Size); $b.Save("$PWD/shots/$name.png"); $g.Dispose(); $b.Dispose()
}
foreach ($exe in Get-ChildItem got -Recurse -Filter *.exe | Where-Object Name -match 'setup|install|win' | Sort-Object Name) {
  $n = ($exe.BaseName -split '[ -]')[0]; Write-Host "== $($exe.Name)"
  $p = Start-Process $exe.FullName -PassThru; $h = [IntPtr]::Zero
  for ($i = 0; $i -lt 60 -and $h -eq [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 250; $p.Refresh(); $h = $p.MainWindowHandle }
  if ($h -eq [IntPtr]::Zero) { Write-Host "no window"; continue }
  [void][W]::SetWindowPos($h, [IntPtr](-1), 200, 120, 0, 0, 1); [void][W]::SetForegroundWindow($h); Start-Sleep -Milliseconds 1200
  for ($k = 1; $k -le 8; $k++) {
    $btn = [W]::GetDlgItem($h, 1); $t = [W]::Text($btn); Shot $h "$n-$k"; Write-Host "  page $k, button '$t', title '$([W]::Text($h))'"
    if ($t -match 'Finish') { break }
    [void][W]::PostMessage($btn, 0xF5, [IntPtr]::Zero, [IntPtr]::Zero)
    if ($t -match 'Install') { Start-Sleep -Milliseconds 350; Shot $h "$n-$k-installing" }
    Start-Sleep -Milliseconds 1200
    for ($i = 0; $i -lt 100 -and -not [W]::IsWindowEnabled([W]::GetDlgItem($h, 1)); $i++) { Start-Sleep -Milliseconds 200 }
    Start-Sleep -Milliseconds 400
  }
  Stop-Process $p -Force; Start-Sleep -Milliseconds 500
}
foreach ($f in Get-ChildItem shots/*.png) { $s = [Convert]::ToBase64String([IO.File]::ReadAllBytes($f)); Write-Host "@@ $($f.Name) $($s.Length)"; for ($i = 0; $i -lt $s.Length; $i += 4000) { Write-Host ("@+" + $s.Substring($i, [Math]::Min(4000, $s.Length - $i))) } }
Write-Host "@@ end"
