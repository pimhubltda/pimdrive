# Solta de verdade um arquivo de teste no OneDrive (pelo caminho e pela lateral), para ver como o OneDrive deixa o original no lugar.
# So usa arquivos de teste que ele mesmo cria, na Area de Trabalho e na pasta temporaria, e os apaga no fim. Nao mexe em nenhum arquivo seu.
$ErrorActionPreference = 'Continue'
$saida = Join-Path $PSScriptRoot 'teste_do_pimdrive_4.txt'
Add-Type -AssemblyName System.Windows.Forms
Add-Type -ReferencedAssemblies System.Windows.Forms -TypeDefinition @'
using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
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
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr CreateFileW(string n, uint a, uint d, IntPtr s, uint c, uint f, IntPtr m);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    [DllImport("kernel32.dll")] static extern bool GetFileInformationByHandle(IntPtr h, byte[] i);
    static string Id(string p) { IntPtr h = CreateFileW(p, 0x80, 7, IntPtr.Zero, 3, 0x02200000, IntPtr.Zero); if (h == new IntPtr(-1)) return "-"; byte[] b = new byte[52]; GetFileInformationByHandle(h, b); CloseHandle(h); return BitConverter.ToUInt32(b, 44).ToString("X") + "." + BitConverter.ToUInt32(b, 48).ToString("X"); }
    public static string Soltar(string pasta, string destino, string arquivo) {
        int h; IntPtr d, a, f; IItemD o = Item(arquivo, out h); h = o.BindToHandler(IntPtr.Zero, ref HDADOS, ref DADOS, out d); if (h < 0) return "sem os dados " + h.ToString("X8");
        IItemD t = Item(pasta, out h); if (t == null) return "sem a pasta " + h.ToString("X8"); h = t.BindToHandler(IntPtr.Zero, ref HPASTA, ref PASTA, out f); if (h < 0) return "nao abre " + h.ToString("X8");
        h = ((IPastaD)Marshal.GetObjectForIUnknown(f)).CreateViewObject(GetDesktopWindow(), ref ALVO, out a); if (h < 0) return "sem o alvo " + h.ToString("X8");
        IAlvoD x = (IAlvoD)Marshal.GetObjectForIUnknown(a); string chegou = Path.Combine(destino, Path.GetFileName(arquivo)), antes = Id(arquivo); uint e = 7; x.DragEnter(d, 1, 0, ref e); string mostra = N(e); e = 7; x.DragOver(1, 0, ref e); e = 7;
        bool sumiu = false; System.Threading.Thread olho = new System.Threading.Thread(delegate() { DateTime z = DateTime.Now.AddSeconds(5); while (DateTime.Now < z) { if (!File.Exists(arquivo)) sumiu = true; System.Threading.Thread.Sleep(1); } }); olho.Start();
        h = x.Drop(d, 0, 0, ref e); DateTime u = DateTime.Now.AddSeconds(5); while (DateTime.Now < u) { System.Windows.Forms.Application.DoEvents(); System.Threading.Thread.Sleep(10); } olho.Join();
        string oid = Id(arquivo), cid = Id(chegou); string r = "mostra " + mostra + " | soltou " + h.ToString("X8") + " efeito " + e + " | original: " + (oid == "-" ? "SAIU" : oid == antes ? "FICOU, o mesmo arquivo" : "outro arquivo no lugar") + (sumiu ? " (sumiu por um momento)" : "") + " | la: " + (cid == "-" ? "nao chegou" : cid == antes ? "o proprio original" : "uma copia");
        return r;
    }
}
'@
$criados = New-Object System.Collections.ArrayList
function Novo($pasta) { $p = Join-Path $pasta ("teste_pimdrive_" + [guid]::NewGuid().ToString('N').Substring(0, 8) + '.txt'); Set-Content -LiteralPath $p 'teste'; [void]$criados.Add($p); $p }
function Solta($rotulo, $pasta, $destino, $de) { $a = Novo $de; [void]$criados.Add((Join-Path $destino (Split-Path $a -Leaf))); "  ${rotulo}: $([Olhar]::Soltar($pasta, $destino, $a))" }
$mesa = [Environment]::GetFolderPath('Desktop'); $temp = Join-Path $env:TEMP 'teste_do_pimdrive'; New-Item -ItemType Directory -Force "$temp\sem" | Out-Null
$r = & {
    $w = Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion'; "Windows $($w.DisplayVersion) $($w.CurrentBuild).$($w.UBR)"
    $raizes = @{}; $dono = @{}
    foreach ($s in Get-ChildItem 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\SyncRootManager' -ErrorAction SilentlyContinue) { $u = Get-Item "$($s.PSPath)\UserSyncRoots" -ErrorAction SilentlyContinue; if ($u) { foreach ($v in $u.GetValueNames()) { $p = "$($u.GetValue($v))".TrimEnd('\'); if ($p) { $raizes[$p] = $s.PSChildName.Split('!')[0]; $dono[$p] = $s } } } }
    "a Area de Trabalho esta numa nuvem: $(if ($raizes.Keys | Where-Object { $mesa -like "$_\*" }) { 'sim' } else { 'nao' })"
    '== de uma pasta comum para outra'
    Solta 'da Area de Trabalho para a temporaria' "$temp\sem" "$temp\sem" $mesa
    foreach ($p in $raizes.Keys) {
        "== $($raizes[$p])"
        try { $k = [Microsoft.Win32.Registry]::LocalMachine.OpenSubKey($dono[$p].Name.Substring(19), $true); "  o registro dela aceita mudancas: $(if ($k) { 'sim'; $k.Close() } else { 'nao' })" } catch { "  o registro dela aceita mudancas: nao" }
        if ($raizes[$p] -notlike 'OneDrive*' -and -not $env:LAB_TUDO) { '  (sem soltar aqui)'; continue }
        Solta 'da Area de Trabalho, pelo caminho' $p $p $mesa
        Solta 'da pasta temporaria, pelo caminho' $p $p $temp
    }
    '== a lateral do Explorador'
    foreach ($h in 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\Desktop\NameSpace', 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Desktop\NameSpace') { foreach ($n in Get-ChildItem $h -ErrorAction SilentlyContinue) {
        $c = $n.PSChildName; if ($c -notmatch '^\{') { continue }; $x = $null; foreach ($q in "HKCU:\Software\Classes\CLSID\$c", "HKLM:\SOFTWARE\Classes\CLSID\$c") { if (-not $x -and (Test-Path "$q\Instance\InitPropertyBag")) { $x = $q } }; if (-not $x) { continue }
        $destino = [Olhar]::Nome("::$c", [uint32]2147844096); $nome = $raizes[$destino]; if (-not $nome -and $destino -like '*OneDrive*') { $nome = 'OneDrive (sem registro de nuvem)' }; if (-not $nome) { continue }; "  $c $nome, $($h.Substring(0, 4))"
        foreach ($y in @(Get-Item $x) + @(Get-ChildItem $x -Recurse -ErrorAction SilentlyContinue)) { foreach ($v in $y.GetValueNames()) { if ($v -notmatch 'TargetFolderPath') { "      $($y.Name.Substring($y.Name.IndexOf($c) + $c.Length))\$v = $($y.GetValue($v))" } } }
        if ($nome -like 'OneDrive*' -or ($env:LAB_TUDO -and $true)) { Solta 'da Area de Trabalho, pela lateral' "::$c" $destino $mesa; Solta 'da pasta temporaria, pela lateral' "::$c" $destino $temp }
    } }
}
Start-Sleep 2; foreach ($p in $criados) { if ((Split-Path $p -Leaf) -like 'teste_pimdrive_????????.txt') { Remove-Item -LiteralPath $p -Force -ErrorAction SilentlyContinue } }
$sobrou = @($criados | Where-Object { Test-Path -LiteralPath $_ }).Count; $r += "arquivos de teste que sobraram: $sobrou"
$r | Out-File -Encoding utf8 $saida
$r
"Pronto. O resultado ficou em $saida"
