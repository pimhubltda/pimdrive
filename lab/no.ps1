$ErrorActionPreference = 'Continue'
$r = "$env:USERPROFILE\ordem"; $f = "$env:USERPROFILE\fora"; New-Item -ItemType Directory -Force $r, $f | Out-Null; foreach ($l in 'a','b','c','d','e','f','g','h') { "x" | Set-Content "$r\$l.txt" }
Get-Process explorer -ErrorAction SilentlyContinue | Format-Table Id, SessionId | Out-String
if (-not (Get-Process explorer -ErrorAction SilentlyContinue)) { Start-Process explorer; Start-Sleep 8 }
Start-Process explorer -ArgumentList $f; Start-Sleep 5; Start-Process explorer -ArgumentList $r; Start-Sleep 6
& "$PSScriptRoot\ordem.exe" $r $f
