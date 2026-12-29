# Mostra o que o Explorador faria ao soltar um arquivo em cada pasta do PIMDrive: COPIAR ou MOVER.
# Nao solta, nao move, nao copia e nao apaga nada seu: so pergunta ao Windows. Cria uma pasta de teste na pasta temporaria.
$ErrorActionPreference = 'Continue'
$saida = Join-Path $PSScriptRoot 'teste_do_pimdrive.txt'
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
[ComImport, Guid("43826d1e-e718-42ee-bc55-a1e261c37bfe"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
public interface IItemD { [PreserveSig] int BindToHandler(IntPtr b, ref Guid h, ref Guid r, out IntPtr p); [PreserveSig] int GetParent(out IntPtr p); [PreserveSig] int GetDisplayName(uint t, out IntPtr n); [PreserveSig] int GetAttributes(uint m, out uint a); }
[ComImport, Guid("000214E6-0000-0000-C000-000000000046"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
public interface IPastaD { void A(); void B(); void C(); void D(); void E(); [PreserveSig] int CreateViewObject(IntPtr w, ref Guid r, out IntPtr p); }
[ComImport, Guid("00000122-0000-0000-C000-000000000046"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
public interface IAlvoD { [PreserveSig] int DragEnter(IntPtr d, uint k, long p, ref uint e); [PreserveSig] int DragOver(uint k, long p, ref uint e); [PreserveSig] int DragLeave(); [PreserveSig] int Drop(IntPtr d, uint k, long p, ref uint e); }
public static class Olhar {
    [DllImport("shell32.dll", CharSet = CharSet.Unicode)] static extern int SHCreateItemFromParsingName(string n, IntPtr b, ref Guid r, out IntPtr p);
    [DllImport("user32.dll")] static extern IntPtr GetDesktopWindow();
    static Guid ITEM = new Guid("43826d1e-e718-42ee-bc55-a1e261c37bfe"), DADOS = new Guid("0000010e-0000-0000-C000-000000000046"), ALVO = new Guid("00000122-0000-0000-C000-000000000046"), PASTA = new Guid("000214E6-0000-0000-C000-000000000046");
    static Guid HDADOS = new Guid("b8c0bd9f-ed24-455c-83e6-d5390c4fe8c4"), HPASTA = new Guid("3981e224-f559-11d3-8e3a-00c04f6837d5"), HUI = new Guid("3981e225-f559-11d3-8e3a-00c04f6837d5");
    static IItemD Item(string p, out int h) { IntPtr i; h = SHCreateItemFromParsingName(p, IntPtr.Zero, ref ITEM, out i); return h < 0 ? null : (IItemD)Marshal.GetObjectForIUnknown(i); }
    public static string Efeito(string pasta, string arquivo, bool janela) {
        int h; IntPtr d, a; IItemD o = Item(arquivo, out h); if (o == null) return "sem o arquivo " + h.ToString("X8");
        h = o.BindToHandler(IntPtr.Zero, ref HDADOS, ref DADOS, out d); if (h < 0) return "sem os dados " + h.ToString("X8");
        IItemD t = Item(pasta, out h); if (t == null) return "sem a pasta " + h.ToString("X8");
        if (janela) { IntPtr f; h = t.BindToHandler(IntPtr.Zero, ref HPASTA, ref PASTA, out f); if (h < 0) return "nao abre " + h.ToString("X8"); h = ((IPastaD)Marshal.GetObjectForIUnknown(f)).CreateViewObject(GetDesktopWindow(), ref ALVO, out a); }
        else h = t.BindToHandler(IntPtr.Zero, ref HUI, ref ALVO, out a);
        if (h < 0) return "sem o alvo " + h.ToString("X8");
        IAlvoD x = (IAlvoD)Marshal.GetObjectForIUnknown(a); uint e = 7; h = x.DragEnter(d, 1, 0, ref e); uint e2 = 7; x.DragOver(1, 0, ref e2); x.DragLeave();
        return (h < 0 ? h.ToString("X8") + " " : "") + N(e) + (e2 == e ? "" : "/" + N(e2));
    }
    static string N(uint e) { return e == 1 ? "COPIAR" : e == 2 ? "MOVER" : e == 4 ? "ATALHO" : e == 0 ? "NADA" : e.ToString(); }
    public static string Nome(string p, uint t) { int h; IItemD i = Item(p, out h); if (i == null) return h.ToString("X8"); IntPtr n; h = i.GetDisplayName(t, out n); if (h < 0) return h.ToString("X8"); string s = Marshal.PtrToStringUni(n); Marshal.FreeCoTaskMem(n); return s; }
}
'@
$teste = Join-Path $env:TEMP 'teste_do_pimdrive'
foreach ($d in $teste, "$teste\sem", "$teste\com", "$teste\icone") { New-Item -ItemType Directory -Force $d | Out-Null }
Set-Content "$teste\arquivo.txt" 'teste'
function Regra($p, $t) { if (-not (Test-Path -LiteralPath "$p\desktop.ini")) { [IO.File]::WriteAllText("$p\desktop.ini", $t); [IO.File]::SetAttributes("$p\desktop.ini", 'Hidden,System'); [IO.File]::SetAttributes($p, ([IO.File]::GetAttributes($p) -bor [IO.FileAttributes]::System)) } }
Regra "$teste\com" "[.ShellClassInfo]`r`nDefaultDropEffect=1`r`n"
Regra "$teste\icone" "[.ShellClassInfo]`r`nIconResource=%SystemRoot%\system32\shell32.dll,1`r`nDefaultDropEffect=1`r`n"
$raiz = if ($args[0]) { $args[0] } else { Join-Path $env:USERPROFILE 'PIMDrive' }
$n = 0
function Ver($rotulo, $p, $conteudo) {
    $at = ''; if ($p -notlike '::*' -and (Test-Path -LiteralPath $p)) { $at = [IO.File]::GetAttributes($p); $i = "$p\desktop.ini"; $at = "$at | regra: " + $(if (Test-Path -LiteralPath $i) { if ([IO.File]::ReadAllText($i) -match 'DefaultDropEffect=1') { 'sim' } else { 'arquivo sem a regra' } } else { 'nao' }) }
    "{0}: em cima {1} | dentro {2} | {3}" -f $rotulo, [Olhar]::Efeito($p, "$teste\arquivo.txt", $false), [Olhar]::Efeito($p, "$teste\arquivo.txt", $true), $at
    if ($conteudo -and (Test-Path -LiteralPath "$p\desktop.ini")) { [IO.File]::ReadAllText("$p\desktop.ini").Trim() -split "`r?`n" | ForEach-Object { "      $_" } }
}
$r = & {
    $w = Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion'; "Windows $($w.DisplayVersion) $($w.CurrentBuild).$($w.UBR) | PowerShell $($PSVersionTable.PSVersion) $([Threading.Thread]::CurrentThread.ApartmentState)"
    '== pastas comuns de teste'
    Ver 'sem a regra' "$teste\sem"; Ver 'com a regra' "$teste\com"; Ver 'com a regra e o icone' "$teste\icone"
    '== o PIMDrive, pelo caminho'
    Ver 'a pasta principal' $raiz $true
    $filhas = @(Get-ChildItem -LiteralPath $raiz -Directory -Force -ErrorAction SilentlyContinue | Select-Object -First 8)
    foreach ($f in $filhas) { $n++; Ver "pasta $n" $f.FullName }
    $proc = Join-Path $raiz 'Processos'; $k = 0; foreach ($f in @(Get-ChildItem -LiteralPath $proc -Directory -Force -ErrorAction SilentlyContinue | Select-Object -First 4)) { $k++; Ver "processo $k" $f.FullName }
    '== o PIMDrive, pela lateral do Explorador'
    $nos = @(); foreach ($c in Get-ChildItem 'HKCU:\Software\Classes\CLSID' -ErrorAction SilentlyContinue) { $b = Get-ItemProperty "$($c.PSPath)\Instance\InitPropertyBag" -ErrorAction SilentlyContinue; if ($b -and "$($b.TargetFolderPath)".TrimEnd('\') -eq $raiz) { $nos += $c.PSChildName } }
    foreach ($s in Get-ChildItem 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\SyncRootManager' -ErrorAction SilentlyContinue) {
        $u = Get-Item "$($s.PSPath)\UserSyncRoots" -ErrorAction SilentlyContinue; if (-not $u) { continue }; $meu = $false; foreach ($v in $u.GetValueNames()) { if ("$($u.GetValue($v))".TrimEnd('\') -eq $raiz) { $meu = $true } }; if (-not $meu) { continue }
        '  registro da nuvem:'; foreach ($v in $s.GetValueNames()) { if ($v -notmatch 'Name|Uri|Context') { "      $v = $($s.GetValue($v))" } }; $c = $s.GetValue('NamespaceCLSID'); if ($c) { $nos += "$c" } }
    foreach ($c in $nos | Select-Object -Unique) {
        "  $c"; foreach ($h in "HKCU:\Software\Classes\CLSID\$c", "HKLM:\SOFTWARE\Classes\CLSID\$c") { if (Test-Path $h) { foreach ($x in @(Get-Item $h) + @(Get-ChildItem $h -Recurse)) { foreach ($v in $x.GetValueNames()) { if ($v -notmatch 'TargetFolderPath') { "      $($x.Name.Split('\')[-1])\$v = $($x.GetValue($v))" } } } } }
        Ver 'a pasta principal' "::$c"; if ($filhas.Count) { Ver 'pasta 1' "::$c\$($filhas[0].Name)" }; Ver 'Processos' "::$c\Processos"
    }
    if (-not $nos.Count) { '  nao achei a pasta na lateral' }
    '== em volta'
    foreach ($q in 'HKCU:\Software\Classes\Directory\shellex\DragDropHandlers', 'HKLM:\SOFTWARE\Classes\Directory\shellex\DragDropHandlers', 'HKLM:\SOFTWARE\Classes\Folder\shellex\DragDropHandlers') { "  $q : " + ((Get-ChildItem $q -ErrorAction SilentlyContinue | ForEach-Object PSChildName) -join ', ') }
    foreach ($q in 'HKCU:\Software\Classes\AllFilesystemObjects', 'HKLM:\SOFTWARE\Classes\AllFilesystemObjects', 'HKCU:\Software\Classes\Directory', 'HKLM:\SOFTWARE\Classes\Directory', 'HKCU:\Software\Classes\*', 'HKLM:\SOFTWARE\Classes\*') { $z = Get-Item -LiteralPath $q -ErrorAction SilentlyContinue; if ($z -and $null -ne $z.GetValue('DefaultDropEffect')) { "  $q DefaultDropEffect = $($z.GetValue('DefaultDropEffect'))" } }
}
$r | Out-File -Encoding utf8 $saida
$r
"`nPronto. O resultado ficou em $saida"
