# One-time: type src\Make.cp into a new BlackBox document and use its Compile menu item.
# Run with Windows PowerShell 5.1:  powershell -ExecutionPolicy Bypass -File tools\bootstrap.ps1
param([string]$BlackBox='C:\Tools\BlackBox\BlackBox.exe',[string]$Shot='')
$root = Split-Path $PSScriptRoot; $out = $Shot
. "$PSScriptRoot\wins.ps1" -Id 0
Add-Type @'
using System;using System.Text;using System.Runtime.InteropServices;
public static class U{
[DllImport("user32.dll")]public static extern IntPtr GetMenu(IntPtr h);
[DllImport("user32.dll")]public static extern int GetMenuItemCount(IntPtr m);
[DllImport("user32.dll")]public static extern IntPtr GetSubMenu(IntPtr m,int i);
[DllImport("user32.dll")]public static extern uint GetMenuItemID(IntPtr m,int i);
[DllImport("user32.dll",CharSet=CharSet.Unicode)]public static extern int GetMenuStringW(IntPtr m,uint i,StringBuilder s,int n,uint f);
[DllImport("user32.dll",CharSet=CharSet.Unicode)]public static extern IntPtr SendMessageW(IntPtr h,uint m,IntPtr w,IntPtr l);
[DllImport("user32.dll",CharSet=CharSet.Unicode)]public static extern bool PostMessageW(IntPtr h,uint m,IntPtr w,IntPtr l);
}
'@
$p = Start-Process $BlackBox -ArgumentList "/USE `"$root`"" -PassThru
Start-Sleep 4
$h = [W]::T($p.Id) | Where-Object { [W]::D($_) -match '\[Oberon App\]' } | Select-Object -First 1
function Menu($pattern){ $m=[U]::GetMenu($h)
  for($i=0;$i -lt [U]::GetMenuItemCount($m);$i++){ $s=[U]::GetSubMenu($m,$i)
    for($j=0;$j -lt [U]::GetMenuItemCount($s);$j++){ $b=New-Object Text.StringBuilder 200
      [void][U]::GetMenuStringW($s,$j,$b,200,0x400)
      if($b.ToString() -match $pattern){ "menu: $b"; [void][U]::PostMessageW($h,0x111,[IntPtr][int64][U]::GetMenuItemID($s,$j),[IntPtr]0); return } } }
  "menu not found: $pattern" }
Menu '^&?New(\t|$)'; Start-Sleep 1
$mdi = [W]::C($h) | Where-Object { [W]::D($_) -match '\[MDIClient\]' } | Select-Object -First 1
$doc = [U]::SendMessageW($mdi,0x229,[IntPtr]0,[IntPtr]0)   # WM_MDIGETACTIVE
"doc: $([W]::D($doc))"
foreach($ch in ((Get-Content "$root\src\Make.cp" -Raw) -replace "`r",'' -replace "`t",' ').ToCharArray()){
  $c = if($ch -eq "`n"){32}else{[int]$ch}; [void][U]::SendMessageW($doc,0x102,[IntPtr]$c,[IntPtr]1) }
Menu '^&?Compile(\t|$)'; Start-Sleep 2
if($out){ [W]::S($h,$out) }
Stop-Process -Id $p.Id
Get-ChildItem "$root\Robo" -Recurse -File | ForEach-Object { "$($_.FullName) $($_.Length)" }
