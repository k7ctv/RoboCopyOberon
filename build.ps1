# Build RoboCopyOberon from src\*.cp with BlackBox (see src\make.lst).
param([string]$BlackBox='C:\Tools\BlackBox\BlackBox.exe',[int]$TimeoutSec=25,[string]$List="make.lst")
'Code','Sym','Mod','Rsrc','Docu' | ForEach-Object { New-Item -ItemType Directory "$PSScriptRoot\Robo\$_" -Force | Out-Null }	# BlackBox asks if they are missing
# a fresh clone starts with the compiled build helper from tools\seed
foreach($f in 'Code\Make.ocf','Sym\Make.osf'){ if(-not (Test-Path "$PSScriptRoot\Robo\$f")){ Copy-Item "$PSScriptRoot\tools\seed\$(Split-Path $f -Leaf)" "$PSScriptRoot\Robo\$f" } }
$log = "$PSScriptRoot\build.log"
Remove-Item $log -ErrorAction SilentlyContinue
$p = Start-Process $BlackBox -ArgumentList "/USE `"$PSScriptRoot`" /PAR $List /LOAD RoboMake" -PassThru
if(-not $p.WaitForExit($TimeoutSec*1000)){ Stop-Process -Id $p.Id; 'BUILD FAILED: BlackBox did not finish (trap or dialog?)'; exit 1 }
if(-not (Test-Path $log)){ 'BUILD FAILED: no build.log'; exit 1 }
$errs=@{}; $ef="$PSScriptRoot\tools\errors.txt"
if(Test-Path $ef){ Get-Content $ef | ForEach-Object { if($_ -match '^\s*(\d+)\s+(.+)$'){ $errs[$matches[1]]=$matches[2] } } }
$text = Get-Content $log
$text | ForEach-Object { if($_ -match '^ERROR .*# *(\d+)'){ "$_  $($errs[$matches[1]])" } else { $_ } }
if($text -match '^BUILD OK'){ exit 0 } else { exit 1 }
