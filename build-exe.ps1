# Build, test and make the stand-alone dist\RoboCopyOberon.exe.
param([string]$BlackBoxDir='C:\Tools\BlackBox',[switch]$SkipBuild)
$ErrorActionPreference='Stop'
if(-not $SkipBuild){ & "$PSScriptRoot\build.ps1" -BlackBox "$BlackBoxDir\BlackBox.exe"; if($LASTEXITCODE){ exit 1 } }

function Find-File($rel){ foreach($d in $PSScriptRoot,$BlackBoxDir){ if(Test-Path "$d\$rel"){ return "$d\$rel" } } }
function Get-CodePath($mod){	# module name -> Sub/Code/Name.ocf
	if($mod -cmatch '^([A-Z]+[^A-Z]+)([A-Z].*)$'){ $r="$($matches[1])/Code/$($matches[2]).ocf"; if(Find-File $r){ return $r } }
	$r="System/Code/$mod.ocf"; if(Find-File $r){ return $r }
	throw "code file of module $mod not found"
}
function Get-Imports($file){	# import list in the header of a code file
	$b=[IO.File]::ReadAllBytes($file); $script:p=28
	$n=0; $s=0; while($b[$p] -ge 128){ $n+=($b[$p]-128) -shl $s; $s+=7; $script:p++ }; $n+=((($b[$p]+64)%128)-64) -shl $s; $script:p++
	$names=for($i=0;$i -le $n;$i++){ $e=$p; while($b[$e]){ $e++ }; [Text.Encoding]::UTF8.GetString($b,$p,$e-$p); $script:p=$e+1 }
	$names | Select-Object -Skip 1 | Where-Object { $_ -eq '$$' -or $_[0] -ne '$' } | ForEach-Object { if($_ -eq '$$'){ 'Kernel' } else { $_ } }
}
# modules that are only loaded by name, plus the program itself; everything they import is added
$todo=[Collections.Generic.Queue[string]]@('Init','Config','RoboApp','StdMenuTool','StdDebug','StdLog','StdCmds','StdInterpreter','StdTables','StdScrollers',
	'HostRegistry','HostMechanisms','HostPrinters','HostClipboard','HostCFrames','HostDialog','HostCmds','HostMenus','HostPictures','HostBitmaps','HostTextConv',
	'TextControllers','TextCmds','TextSetters','FormViews','FormControllers','FormCmds','OleData','OleStorage','OleServer','OleClient','StdLinks','StdFolds','StdStamps','StdHeaders','HostPackedFiles')
$seen=[ordered]@{}
while($todo.Count){ $m=$todo.Dequeue(); if($seen.Contains($m)){ continue }; $seen[$m]=Get-CodePath $m; Get-Imports (Find-File $seen[$m]) | ForEach-Object { $todo.Enqueue($_) } }

New-Item -ItemType Directory "$PSScriptRoot\build","$PSScriptRoot\dist" -Force | Out-Null
$exe="$PSScriptRoot\RoboCopyOberon.exe"; Remove-Item $exe -ErrorAction SilentlyContinue
"RoboCopyOberon.exe := Kernel`$+ Files HostFiles HostPackedFiles StdLoader
1 Applogo.ico 2 Doclogo.ico 3 SFLogo.ico 4 CFLogo.ico 5 DtyLogo.ico
1 Move.cur 2 Copy.cur 3 Link.cur 4 Pick.cur 5 Stop.cur 6 Hand.cur 7 Table.cur" | Set-Content "$PSScriptRoot\build\link.txt"
$linked='Kernel','Files','HostFiles','HostPackedFiles','StdLoader'
$files=@($seen.GetEnumerator() | Where-Object { $_.Key -notin $linked } | ForEach-Object Value)
$files+='Robo/Rsrc/Main.odc','Robo/Rsrc/Edit.odc','Robo/Rsrc/AppMenus.odc => System/Rsrc/Menus.odc','tools/CommandLine.txt => System/Rsrc/CommandLine.txt'
$files+='System','Std','Host','Text','Form' | ForEach-Object { "$_/Rsrc/Strings.odc" }
"RoboCopyOberon.exe :=`n$($files -join "`n")" | Set-Content "$PSScriptRoot\build\pack.txt"

& "$PSScriptRoot\build.ps1" -BlackBox "$BlackBoxDir\BlackBox.exe" -List exe.lst
if($LASTEXITCODE -or -not (Select-String -Quiet '^Done\.' "$PSScriptRoot\build.log")){ 'EXE FAILED'; exit 1 }
Move-Item $exe "$PSScriptRoot\dist\RoboCopyOberon.exe" -Force
"EXE OK: dist\RoboCopyOberon.exe, $($seen.Count) modules, $([math]::Round((Get-Item "$PSScriptRoot\dist\RoboCopyOberon.exe").Length/1MB,2)) MB"
