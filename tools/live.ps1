# A play session driven step by step, in a window of its own copy (out\sweep\<slot>).
# usage: live.ps1 start <slot> [exe] [settings]   | live.ps1 do <slot> "200 START,1000 WAIT,200 A" [picture name] | live.ps1 stop <slot>
#   RENDERER=d3d11|d3d12|vulkan in the environment picks the renderer at start
#   do plays the steps, waits for them, and saves the game's picture as analysis\<name>.png when a name is given
param([string]$Cmd, [int]$Slot, [string]$A = '', [string]$B = '')
$root = Split-Path $PSScriptRoot -Parent; $out = Join-Path $root "out\sweep\$Slot"; $file = Join-Path $out 'live.txt'
$names = 'SplinterCellCT', 'SplinterCellCT_Campaign', 'SplinterCellCT_Versus'
function Get-Game { Get-Process $names -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$out\*" } }
if ($Cmd -eq 'start') {
    New-Item -ItemType Directory -Force $out | Out-Null; [IO.File]::WriteAllText($file, ''); $env:CT_INPUT_LIVE = $file
    $exe = if ($A) { $A } else { 'SplinterCellCT' }
    & (Join-Path $PSScriptRoot 'capture.ps1') -At 1 -Name live$Slot -Verbose2 -Keep -Slot $Slot -Exe $exe -Set $B -Renderer "$env:RENDERER" -Window | Out-Null
    return
}
if ($Cmd -eq 'stop') { Get-Game | ForEach-Object { Stop-Process -Id $_.Id -Force }; return }
Add-Type -AssemblyName System.Drawing
Add-Type 'using System; using System.Runtime.InteropServices; public class N { [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l); [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr d, uint f); [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, int[] r); [DllImport("user32.dll")] public static extern bool SetProcessDPIAware(); }'
$total = 0
if ($A) {
    $lines = $A -split ','; foreach ($l in $lines) { if ($l.Trim()[0] -ne '@') { $total += [double]($l.Trim() -split ' ')[0] + 50 } }   # @ steps run beside the others
    [IO.File]::AppendAllText($file, (($lines | ForEach-Object { $_.Trim() }) -join "`n") + "`n"); Start-Sleep -Milliseconds ($total + 100)
}
$g = Get-Game | Where-Object { $_.MainWindowHandle -ne 0 } | Select-Object -First 1
if (-not $g) { 'the game is not running'; return }
if (-not $B) { return }
if (-not $env:F3) {   # the window itself; F3=1 takes the runtime's frame capture, with its draw list
    [void][N]::SetProcessDPIAware(); $r = New-Object int[] 4; [void][N]::GetClientRect($g.MainWindowHandle, $r)
    $p = New-Object System.Drawing.Bitmap $r[2], $r[3]; $q = [System.Drawing.Graphics]::FromImage($p); $dc = $q.GetHdc()
    [void][N]::PrintWindow($g.MainWindowHandle, $dc, 3); $q.ReleaseHdc($dc); $p.Save((Join-Path $root "analysis\$B.png")); $q.Dispose(); $p.Dispose()
    "$($g.ProcessName): $B"; return
}
$cap = Join-Path $out 'capture'; Remove-Item $cap -Recurse -Force -ErrorAction SilentlyContinue
[void][N]::PostMessage($g.MainWindowHandle, 0x100, [IntPtr]0x72, [IntPtr]0); [void][N]::PostMessage($g.MainWindowHandle, 0x101, [IntPtr]0x72, [IntPtr]0)
foreach ($try in 1..30) { Start-Sleep -Milliseconds 200; $f = Get-ChildItem $cap -Recurse -Filter final.bmp -ErrorAction SilentlyContinue | Select-Object -First 1; if ($f) { break } }
if (-not $f) { "$($g.ProcessName): no frame"; return }
Start-Sleep -Milliseconds 300
$i = [System.Drawing.Image]::FromFile($f.FullName); $p = New-Object System.Drawing.Bitmap $i.Width, $i.Height, ([System.Drawing.Imaging.PixelFormat]::Format24bppRgb)
$q = [System.Drawing.Graphics]::FromImage($p); $q.DrawImage($i, 0, 0, $i.Width, $i.Height); $p.Save((Join-Path $root "analysis\$B.png")); $q.Dispose(); $i.Dispose(); $p.Dispose()
"$($g.ProcessName): $B"
