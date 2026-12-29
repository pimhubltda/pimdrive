$ErrorActionPreference = 'Continue'
$raiz = "$env:USERPROFILE\nuvem"; $mesa = [Environment]::GetFolderPath('Desktop'); New-Item -ItemType Directory -Force "$raiz\a", $mesa | Out-Null
$sid = [Security.Principal.WindowsIdentity]::GetCurrent().User.Value; $k = "HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\SyncRootManager\OneDrive!$sid!y"; New-Item -Force "$k\UserSyncRoots" | Out-Null
New-ItemProperty "$k\UserSyncRoots" $sid -Value $raiz | Out-Null
'a' | Set-Content "$mesa\antes_movido.txt"; Move-Item "$mesa\antes_movido.txt" "$raiz\a\"; 'b' | Set-Content "$mesa\antes_copiado.txt"; Copy-Item "$mesa\antes_copiado.txt" "$raiz\a\"
fsutil usn queryjournal C:
$env:LAB = 'param($n) $m = [Environment]::GetFolderPath("Desktop"); "x" | Set-Content "$m\agora_m.txt"; "y" | Set-Content "$m\agora_c.txt"; Move-Item "$m\agora_m.txt" "$n\a\"; Copy-Item "$m\agora_c.txt" "$n\a\"'
powershell -ExecutionPolicy Bypass -File lab\teste_do_pimdrive_5.ps1
