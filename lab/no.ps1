$ErrorActionPreference = 'Continue'
$r = "$env:USERPROFILE\ordem"; $f = "$env:USERPROFILE\fora"; New-Item -ItemType Directory -Force $r, $f | Out-Null; foreach ($l in 'a','b','c','d','e','f','g','h') { "x" | Set-Content "$r\$l.txt" }
Get-Process explorer -ErrorAction SilentlyContinue | Format-Table Id, SessionId | Out-String
if (-not (Get-Process explorer -ErrorAction SilentlyContinue)) { Start-Process explorer; Start-Sleep 8 }
Start-Process explorer -ArgumentList $f; Start-Sleep 5; Start-Process explorer -ArgumentList $r; Start-Sleep 6
& "$PSScriptRoot\ordem.exe" $r $f
Add-Type -AssemblyName System.Drawing
foreach ($f in Get-ChildItem lab\foto*.png) { $i = [Drawing.Image]::FromFile($f.FullName); $m = New-Object IO.MemoryStream; $c = [Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | Where-Object MimeType -eq 'image/jpeg'; $p = New-Object Drawing.Imaging.EncoderParameters 1; $p.Param[0] = New-Object Drawing.Imaging.EncoderParameter ([Drawing.Imaging.Encoder]::Quality), ([long]45); $i.Save($m, $c, $p); $b = [Convert]::ToBase64String($m.ToArray()); "FOTO $($f.Name)"; for ($k = 0; $k -lt $b.Length; $k += 200) { 'B64:' + $b.Substring($k, [Math]::Min(200, $b.Length - $k)) }; 'FIMFOTO' }
