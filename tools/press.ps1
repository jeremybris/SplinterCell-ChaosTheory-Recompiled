# Key presses to one test copy's window, for the settings panel: press.ps1 <slot> "121,40,40,39"   (Windows key codes; 121 F10)
param([int]$Slot, [string]$Keys)
$out = Join-Path (Split-Path $PSScriptRoot -Parent) "out\sweep\$Slot"
Add-Type 'using System; using System.Runtime.InteropServices; public class K { [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l); }'
$g = Get-Process SplinterCellCT* -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$out\*" -and $_.MainWindowHandle -ne 0 } | Select-Object -First 1
if (-not $g) { 'the game is not running'; return }
foreach ($k in $Keys -split ',') {
    [void][K]::PostMessage($g.MainWindowHandle, 0x100, [IntPtr][int]$k, [IntPtr]1); Start-Sleep -Milliseconds 60
    [void][K]::PostMessage($g.MainWindowHandle, 0x101, [IntPtr][int]$k, [IntPtr]0xC0000001); Start-Sleep -Milliseconds 60
}
