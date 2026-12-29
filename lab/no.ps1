$ErrorActionPreference = 'Continue'
& "$PSScriptRoot\soltar.exe" s
"== de novo, todos os avisos"
Remove-Item -Recurse -Force "$env:USERPROFILE\labso"
& "$PSScriptRoot\soltar.exe" s tudo
"== o diario, sem ser administrador"
$f = "$env:USERPROFILE\labso\drive\um.txt"; $o = "C:\Users\Public\usn.txt"
runas /trustlevel:0x20000 "cmd /c `"`"$PSScriptRoot\soltar.exe`" usn `"$f`" > $o 2>&1 & whoami /groups | findstr Mandatory >> $o`""
Start-Sleep 6; Get-Content $o
