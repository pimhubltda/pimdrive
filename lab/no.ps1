$ErrorActionPreference = 'Continue'
$r = "$env:USERPROFILE\PIMLab"; $f = "$env:USERPROFILE\fora"; $p = "$env:USERPROFILE\fotos"; New-Item -ItemType Directory -Force $r, $f, $p | Out-Null
if (-not (Get-Process explorer -ErrorAction SilentlyContinue)) { Start-Process explorer; Start-Sleep 8 }
& "$PSScriptRoot\icone.exe" $r $f $p tudo
Get-ChildItem $p
