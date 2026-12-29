$ErrorActionPreference = 'Continue'
"Windows: " + (Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion' | ForEach-Object { "$($_.ProductName) $($_.DisplayVersion) $($_.CurrentBuild).$($_.UBR)" })
$g = '{5A5E1B7C-0000-4A2D-9F0A-3C6D1E2F4B5A}'; $raiz = "$env:USERPROFILE\labno\raiz"; New-Item -ItemType Directory -Force $raiz | Out-Null
$c = "HKCU:\Software\Classes\CLSID\$g"
New-Item -Force $c | Out-Null; Set-Item $c 'Lab'; New-ItemProperty $c 'System.IsPinnedToNameSpaceTree' -Value 1 -PropertyType DWord | Out-Null; New-ItemProperty $c SortOrderIndex -Value 0x42 -PropertyType DWord | Out-Null
New-Item -Force "$c\InProcServer32" | Out-Null; New-ItemProperty "$c\InProcServer32" '(default)' -Value '%systemroot%\system32\shell32.dll' -PropertyType ExpandString | Out-Null
New-Item -Force "$c\Instance" | Out-Null; New-ItemProperty "$c\Instance" CLSID -Value '{0E5AAE11-A475-4c5b-AB00-C66DE400274E}' | Out-Null
New-Item -Force "$c\Instance\InitPropertyBag" | Out-Null; New-ItemProperty "$c\Instance\InitPropertyBag" Attributes -Value 0x11 -PropertyType DWord | Out-Null; New-ItemProperty "$c\Instance\InitPropertyBag" TargetFolderPath -Value $raiz -PropertyType ExpandString | Out-Null
New-Item -Force "$c\ShellFolder" | Out-Null; New-ItemProperty "$c\ShellFolder" FolderValueFlags -Value 0x28 -PropertyType DWord | Out-Null; New-ItemProperty "$c\ShellFolder" Attributes -Value ([int]0xF080004D) -PropertyType DWord | Out-Null
New-Item -Force "HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\Desktop\NameSpace\$g" | Out-Null
New-Item -ItemType Directory -Force "$raiz\Processos\Ana" | Out-Null
& "$PSScriptRoot\soltar.exe" g "$PSScriptRoot\soltar.exe" g
"== instalacao nova: a regra antes da lateral"
& "$PSScriptRoot\soltar.exe" x "::$g" "$env:USERPROFILE\labno\fonte\u.txt"
"== o script de diagnostico"
$k = "HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\SyncRootManager\Lab!x!y"; New-Item -Force "$k\UserSyncRoots" | Out-Null; New-ItemProperty $k NamespaceCLSID -Value $g | Out-Null; New-ItemProperty $k Flags -Value 34 -PropertyType DWord | Out-Null; New-ItemProperty "$k\UserSyncRoots" 'S-1' -Value $raiz | Out-Null
powershell -ExecutionPolicy Bypass -File "$PSScriptRoot\teste_do_pimdrive.ps1" $raiz
