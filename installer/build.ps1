# Builds the installer: texts and letters on Windows (Python with Pillow), the program in WSL (~/orbit-inst, ~/orbit-instt for tests).
param([Parameter(Mandatory)][string]$Py,[Parameter(Mandatory)][string]$Tmp)
$w=Split-Path $PSScriptRoot; $b="$Tmp\inst-bake"; $u=New-Object Text.UTF8Encoding($false)
New-Item -ItemType Directory -Force "$b\lang","$b\build"|Out-Null
foreach($d in 'tools','assets','fonts','vendor','plugin'){if(Test-Path "$w\$d"){Copy-Item "$w\$d" $b -Recurse -Force}}
[IO.File]::WriteAllText("$b\lang\strings.txt",[IO.File]::ReadAllText("$w\lang\strings.txt").TrimEnd()+"`n"+[IO.File]::ReadAllText("$PSScriptRoot\strings.txt"),$u)
$env:PYTHONUTF8=1; New-Item -ItemType Directory -Force "$b\build2"|Out-Null
& $Py "$b\tools\lang_table.py" "$b\build"; if($LASTEXITCODE){throw 'texts'}
# the letters, and (second run) only the icon with the installer's own name
$j='build OrbitOS','build2 Installer' | ForEach-Object {$i=($_ -split ' ')[0]; Start-Process $Py -ArgumentList "tools\font_bake.py $_" -WorkingDirectory $b -NoNewWindow -PassThru -RedirectStandardOutput "$b\$i.txt" -RedirectStandardError "$b\$i.err"}
$j | Wait-Process; Get-Content "$b\build.txt","$b\build.err"; if(-not (Test-Path "$b\build\font.h")){throw 'letters'}
Copy-Item "$b\build2\ICON0.PNG" "$b\build\ICON0.PNG" -Force
$dst='\\wsl.localhost\Ubuntu'+(wsl -d Ubuntu -- printenv HOME).Replace('/','\')
foreach($d in 'orbit-inst','orbit-instt'){New-Item -ItemType Directory -Force "$dst\$d\build","$dst\$d\plugin"|Out-Null
 Copy-Item "$w\*.h","$w\gfx.c","$w\ui.c","$w\lang.c","$w\sys.c","$w\arkcfg.c","$PSScriptRoot\main.c","$PSScriptRoot\stub.c","$PSScriptRoot\Makefile" "$dst\$d" -Force; Copy-Item "$w\plugin\psave.h" "$dst\$d\plugin" -Force; Copy-Item "$w\vendor" "$dst\$d" -Recurse -Force; Copy-Item "$b\build\*" "$dst\$d\build" -Recurse -Force}
$env:WSL_UTF8=1
$c='export PSPDEV="$HOME/pspdev" PATH="$HOME/pspdev/bin:$PATH"
(cd ~/orbit-inst && touch *.c && make TESTFLAGS="" > log.txt 2>&1; echo inst $?; grep -E "warning|error|undefined" log.txt) &
(cd ~/orbit-instt && touch *.c && make TESTFLAGS="-DSELFTEST=2200" > log.txt 2>&1; echo instt $?; grep -E "warning|error|undefined" log.txt) & wait
#'
($c -replace "`r","") | wsl -d Ubuntu -- bash