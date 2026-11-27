param([string]$Script, [string]$Done, [string]$Log, [int]$TimeoutSec = 900)
$p="C:\Users\Tom\Documents\Unreal Projects\ProjectJump"
Remove-Item $Done -ErrorAction SilentlyContinue
$ed="C:\Program Files\Epic Games\UE_5.7\Engine\Binaries\Win64\UnrealEditor.exe"
Start-Process $ed "`"$p\ProjectJump.uproject`" -ExecutePythonScript=`"$Script`" -nullrhi -unattended -nosplash -nosound -log -abslog=`"$Log`""
$t=0
while (-not (Test-Path $Done) -and $t -lt $TimeoutSec) { Start-Sleep 3; $t+=3 }
"done-marker: $(Test-Path $Done) after ${t}s"
Start-Sleep 6
# stop only editors launched from this project command line
Get-CimInstance Win32_Process -Filter "Name='UnrealEditor.exe'" | ? { $_.CommandLine -like "*$Script*" } | % { Invoke-CimMethod -InputObject $_ -MethodName Terminate | Out-Null; "stopped $($_.ProcessId)" }
Get-CimInstance Win32_Process -Filter "Name='CrashReportClientEditor.exe'" | % { Stop-Process -Id $_.ProcessId -Force }

