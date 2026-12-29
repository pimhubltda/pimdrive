$ErrorActionPreference = 'Continue'
$raiz = "$env:USERPROFILE\nuvem"; New-Item -ItemType Directory -Force "$raiz\a", ([Environment]::GetFolderPath('Desktop')) | Out-Null
$sid = [Security.Principal.WindowsIdentity]::GetCurrent().User.Value; $k = "HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\SyncRootManager\OneDrive!$sid!y"; New-Item -Force "$k\UserSyncRoots" | Out-Null
New-ItemProperty $k Flags -Value 1058 -PropertyType DWord | Out-Null; New-ItemProperty $k ProtectionMode -Value 'Personal' | Out-Null; New-ItemProperty "$k\UserSyncRoots" $sid -Value $raiz | Out-Null
$g = '{5A5E1B7C-0000-4A2D-9F0A-3C6D1E2F4B5A}'; $c = "HKCU:\Software\Classes\CLSID\$g"; New-Item -Force $c | Out-Null; Set-Item $c 'Lab'
New-Item -Force "$c\InProcServer32" | Out-Null; New-ItemProperty "$c\InProcServer32" '(default)' -Value '%systemroot%\system32\shell32.dll' -PropertyType ExpandString | Out-Null
New-Item -Force "$c\Instance\InitPropertyBag" | Out-Null; New-ItemProperty "$c\Instance" CLSID -Value '{0E5AAE11-A475-4c5b-AB00-C66DE400274E}' | Out-Null; New-ItemProperty "$c\Instance\InitPropertyBag" Attributes -Value 0x11 -PropertyType DWord | Out-Null; New-ItemProperty "$c\Instance\InitPropertyBag" TargetFolderPath -Value $raiz -PropertyType ExpandString | Out-Null
New-Item -Force "$c\ShellFolder" | Out-Null; New-ItemProperty "$c\ShellFolder" FolderValueFlags -Value 0x28 -PropertyType DWord | Out-Null; New-ItemProperty "$c\ShellFolder" Attributes -Value ([int]0xF080004D) -PropertyType DWord | Out-Null
New-Item -Force "HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\Desktop\NameSpace\$g" | Out-Null
powershell -ExecutionPolicy Bypass -File "$PSScriptRoot\teste_do_pimdrive_4.ps1"
