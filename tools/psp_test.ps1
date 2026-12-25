# Run a test on the PSP by itself: psp_test.ps1 -Test <file> -Out <folder> [-Wait 75]
# The PSP must be in OrbitOS's USB mode (1.1 or later), mounted as D:. See debug.c for the test steps.
param([Parameter(Mandatory)][string]$Test,[Parameter(Mandatory)][string]$Out,[int]$Wait=75)
$ErrorActionPreference='Stop'
if(!(Test-Path D:\PSP\GAME\OrbitOS)){throw 'PSP non collegata come D:'}
$b=[IO.File]::ReadAllBytes((Resolve-Path $Test)); New-Item -ItemType Directory -Force D:\ORBIT_DEBUG,$Out | Out-Null
$fs=New-Object IO.FileStream('D:\ORBIT_DEBUG\TEST.TXT',[IO.FileMode]::Create,[IO.FileAccess]::Write,[IO.FileShare]::None,4096,[IO.FileOptions]::WriteThrough)
$fs.Write($b,0,$b.Length); $fs.Flush($true); $fs.Close(); $t0=Get-Date
Add-Type @'
using System;using System.Text;using System.Runtime.InteropServices;public class CM{
[DllImport("cfgmgr32.dll",CharSet=CharSet.Unicode)]public static extern int CM_Locate_DevNodeW(out uint d,string id,uint f);
[DllImport("cfgmgr32.dll",CharSet=CharSet.Unicode)]public static extern int CM_Request_Device_EjectW(uint d,out int veto,StringBuilder name,int len,uint f);}
'@
# "Safely remove" the whole USB device: a plain Eject only closes the card and the PSP doesn't notice it.
$dev=@(Get-PnpDevice -PresentOnly | Where-Object {$_.InstanceId -like 'USB\VID_054C*'}); if($dev.Count -ne 1){throw 'dispositivo PSP non univoco'}
[uint32]$h=0; [void][CM]::CM_Locate_DevNodeW([ref]$h,$dev[0].InstanceId,0); $v=0; $n=New-Object Text.StringBuilder 260
$r=[CM]::CM_Request_Device_EjectW($h,[ref]$v,$n,260,0); if($r){throw "Windows non scollega la PSP: $r, veto $v $n"}
Start-Sleep 5; while(!(Test-Path D:\PSP) -and ((Get-Date)-$t0).TotalSeconds -lt $Wait){Start-Sleep 1}
if(!(Test-Path D:\PSP)){"La PSP non e' tornata in $Wait s"; exit 1}
Start-Sleep 2; Get-ChildItem D:\ORBIT_DEBUG -File | Where-Object LastWriteTime -ge $t0.AddMinutes(-2) | Copy-Item -Destination $Out -Force
Copy-Item D:\PSP\GAME\OrbitOS\LAUNCH.TXT $Out -Force; Get-Content D:\ORBIT_DEBUG\RESULT.TXT
