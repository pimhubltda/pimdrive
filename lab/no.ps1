$ErrorActionPreference = 'Continue'
"== administrador"
& "$PSScriptRoot\soltar.exe" j "$env:USERPROFILE\labj"
"== usuario comum"
$s = -join ((48..57) + (65..90) + (97..122) | Get-Random -Count 24 | ForEach-Object { [char]$_ }); $c = ConvertTo-SecureString ($s + 'aA1!') -AsPlainText -Force
New-LocalUser comum -Password $c | Out-Null; Add-LocalGroupMember Users comum -ErrorAction SilentlyContinue
$d = 'C:\labcomum'; New-Item -ItemType Directory $d | Out-Null; icacls $d /grant 'comum:(OI)(CI)F' | Out-Null; Copy-Item "$PSScriptRoot\soltar.exe" $d
Start-Process -FilePath "$d\soltar.exe" -ArgumentList 'j', "$d\p" -Credential (New-Object Management.Automation.PSCredential 'comum', $c) -WorkingDirectory $d -Wait -RedirectStandardOutput "$env:TEMP\s.txt"
Get-Content "$env:TEMP\s.txt"
