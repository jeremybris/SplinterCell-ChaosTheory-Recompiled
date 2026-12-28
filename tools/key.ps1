# Posts key presses to a slot's game window: key.ps1 <slot> 0x79,0x28 (F10 and the arrow keys go to the settings panel)
param([int]$Slot, [string]$Keys)
$out = Join-Path (Split-Path $PSScriptRoot -Parent) "out\sweep\$Slot"
$g = Get-Process SplinterCellCT* | Where-Object { $_.Path -like "$out\*" -and $_.MainWindowHandle -ne 0 } | Select-Object -First 1
Add-Type 'using System; using System.Runtime.InteropServices; public class K { [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l); }'
foreach ($k in $Keys -split ',') {
    $v = [IntPtr][Convert]::ToInt32($k, 16); $m = if ($k -eq '0x79') { 0x104 } else { 0x100 }
    [void][K]::PostMessage($g.MainWindowHandle, $m, $v, [IntPtr]0); Start-Sleep -Milliseconds 80
    [void][K]::PostMessage($g.MainWindowHandle, $m + 1, $v, [IntPtr]0); Start-Sleep -Milliseconds 150
}
