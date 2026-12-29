# Compara o PIMDrive com o OneDrive (e as outras nuvens) deste computador: o que o Explorador faria ao soltar um arquivo em cada um.
# Nao solta, nao move, nao copia e nao apaga nada seu: so pergunta ao Windows. So mexe em arquivos de teste que ele mesmo cria na pasta temporaria.
$ErrorActionPreference = 'Continue'
$saida = Join-Path $PSScriptRoot 'teste_do_pimdrive_3.txt'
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
Add-Type -TypeDefinition @'
using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
public static class Diario {
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true, EntryPoint = "CreateFileW")] static extern IntPtr Abrir(string n, uint a, uint d, IntPtr s, uint c, uint f, IntPtr m);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool DeviceIoControl(IntPtr h, uint c, byte[] e, int te, byte[] s, int ts, out int n, IntPtr o);
    [StructLayout(LayoutKind.Sequential)] struct Id { public uint Tam; public uint Tipo; public long Num; public long Resto; }
    [DllImport("kernel32.dll", SetLastError = true)] static extern IntPtr OpenFileById(IntPtr v, ref Id i, uint a, uint d, IntPtr s, uint f);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern uint GetFinalPathNameByHandleW(IntPtr h, StringBuilder b, uint t, uint f);
    static IntPtr RUIM = new IntPtr(-1);
    static string Caminho(IntPtr v, long id) { Id i = new Id(); i.Tam = (uint)Marshal.SizeOf(typeof(Id)); i.Num = id; IntPtr h = OpenFileById(v, ref i, 0x80, 7, IntPtr.Zero, 0x02200000); if (h == RUIM) return "erro " + Marshal.GetLastWin32Error(); StringBuilder b = new StringBuilder(1024); GetFinalPathNameByHandleW(h, b, 1024, 0); CloseHandle(h); return b.ToString(); }
    public static string Testar(string pasta) {
        StringBuilder r = new StringBuilder(); string de = Path.Combine(pasta, "origem"), para = Path.Combine(pasta, "destino"); Directory.CreateDirectory(de); Directory.CreateDirectory(para); int n;
        IntPtr v = Abrir(@"\\.\" + Path.GetPathRoot(pasta).TrimEnd('\\'), 0x20, 7, IntPtr.Zero, 3, 0, IntPtr.Zero); if (v == RUIM) return "o disco nao abriu: " + Marshal.GetLastWin32Error();
        byte[] d = new byte[80]; if (!DeviceIoControl(v, 0x000900F4, null, 0, d, d.Length, out n, IntPtr.Zero)) return "sem o diario: " + Marshal.GetLastWin32Error();
        long id = BitConverter.ToInt64(d, 0), usn = BitConverter.ToInt64(d, 16); r.AppendLine("diario do disco: sim");
        for (int k = 0; k < 50; ++k) { string a = Path.Combine(de, k + ".txt"), b = Path.Combine(para, k + ".txt"); if (File.Exists(b)) File.Delete(b); File.WriteAllText(a, "teste"); File.Move(a, b); }
        byte[] e = new byte[40]; BitConverter.GetBytes(usn).CopyTo(e, 0); BitConverter.GetBytes(0x3000u).CopyTo(e, 8); BitConverter.GetBytes(id).CopyTo(e, 32); byte[] s = new byte[1 << 18]; int certos = 0, lidos = 0; System.Collections.Generic.Dictionary<long, long> era = new System.Collections.Generic.Dictionary<long, long>(); DateTime t = DateTime.Now;
        for (int volta = 0; volta < 50; ++volta) { if (!DeviceIoControl(v, 0x000903AB, e, e.Length, s, s.Length, out n, IntPtr.Zero)) { r.AppendLine("nao leu o diario: " + Marshal.GetLastWin32Error()); break; } long prox = BitConverter.ToInt64(s, 0);
            for (int o = 8; o + 60 <= n; ) { int tam = BitConverter.ToInt32(s, o); if (tam == 0) break; ++lidos; long f = BitConverter.ToInt64(s, o + 8), p = BitConverter.ToInt64(s, o + 16); uint razao = BitConverter.ToUInt32(s, o + 40);
                if ((razao & 0x1000) != 0) era[f] = p; else if (era.ContainsKey(f)) { if (era[f] != p) { string origem = Caminho(v, era[f]), agora = Caminho(v, f); if (origem.EndsWith(@"teste_do_pimdrive\origem", StringComparison.OrdinalIgnoreCase) && agora.IndexOf(@"teste_do_pimdrive\destino\", StringComparison.OrdinalIgnoreCase) >= 0) ++certos; } era.Remove(f); } o += tam; }
            if (prox <= BitConverter.ToInt64(e, 0) || n <= 8) break; BitConverter.GetBytes(prox).CopyTo(e, 0); }
        r.AppendLine("movidos: 50; achei a origem de: " + certos + " (" + lidos + " registros, " + (int)(DateTime.Now - t).TotalMilliseconds + " ms)"); CloseHandle(v); return r.ToString();
    }
}
'@
$teste = Join-Path $env:TEMP 'teste_do_pimdrive'; New-Item -ItemType Directory -Force "$teste\sem" | Out-Null; Set-Content "$teste\arquivo.txt" 'teste'
$r = & {
    $w = Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion'; "Windows $($w.DisplayVersion) $($w.CurrentBuild).$($w.UBR)"
    "OneDrive aberto: $(if (Get-Process OneDrive -ErrorAction SilentlyContinue) { 'sim' } else { 'nao' }) | PIMDrive aberto: $(if (Get-Process pimdrive -ErrorAction SilentlyContinue) { 'sim' } else { 'nao' })"
    foreach ($s in Get-ChildItem 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\SyncRootManager' -ErrorAction SilentlyContinue) {
        $u = Get-Item "$($s.PSPath)\UserSyncRoots" -ErrorAction SilentlyContinue; if (-not $u) { continue }
        foreach ($v in $u.GetValueNames()) {
            $raiz = "$($u.GetValue($v))".TrimEnd('\'); if (-not $raiz -or -not (Test-Path -LiteralPath $raiz)) { continue }
            "== $($s.PSChildName.Split('!')[0])"
            "  soltar na pasta principal: em cima $([Olhar]::Efeito($raiz, "$teste\arquivo.txt", $false)) | dentro $([Olhar]::Efeito($raiz, "$teste\arquivo.txt", $true)) | atributos $([int][IO.File]::GetAttributes($raiz))"
            $f = @(Get-ChildItem -LiteralPath $raiz -Directory -Force -ErrorAction SilentlyContinue | Select-Object -First 3); $k = 0
            foreach ($p in $f) { $k++; "  soltar na pasta ${k}: em cima $([Olhar]::Efeito($p.FullName, "$teste\arquivo.txt", $false)) | dentro $([Olhar]::Efeito($p.FullName, "$teste\arquivo.txt", $true)) | atributos $([int]$p.Attributes)" }
            $a = Get-ChildItem -LiteralPath $raiz -File -ErrorAction SilentlyContinue | Select-Object -First 1; if (-not $a -and $f.Count) { $a = $f | ForEach-Object { Get-ChildItem -LiteralPath $_.FullName -File -ErrorAction SilentlyContinue } | Select-Object -First 1 }
            if ($a) { "  tirar um arquivo dela para o computador: $([Olhar]::Efeito("$teste\sem", $a.FullName, $true))"; if ($f.Count) { "  de uma pasta dela para outra: $([Olhar]::Efeito($f[0].FullName, $a.FullName, $true))" } }
            foreach ($n in $s.GetValueNames()) { if ($n -notmatch 'Name|Uri|Context|Account|Mail|Icon') { "      $n = $($s.GetValue($n))" } }
            $c = $s.GetValue('NamespaceCLSID'); if (-not $c) { foreach ($x in Get-ChildItem 'HKCU:\Software\Classes\CLSID' -ErrorAction SilentlyContinue) { $b = Get-ItemProperty "$($x.PSPath)\Instance\InitPropertyBag" -ErrorAction SilentlyContinue; if ($b -and "$($b.TargetFolderPath)".TrimEnd('\') -eq $raiz) { $c = $x.PSChildName } } }
            if ($c) { "  pela lateral: em cima $([Olhar]::Efeito("::$c", "$teste\arquivo.txt", $false)) | dentro $([Olhar]::Efeito("::$c", "$teste\arquivo.txt", $true))"; foreach ($y in 'ShellFolder', 'Instance\InitPropertyBag') { $z = Get-Item "HKCU:\Software\Classes\CLSID\$c\$y" -ErrorAction SilentlyContinue; if ($z) { foreach ($n in $z.GetValueNames()) { if ($n -ne 'TargetFolderPath') { "      $y $n = $($z.GetValue($n))" } } } } }
        }
    }
    '== de onde o arquivo saiu'
    [Diario]::Testar($teste)
}
$r | Out-File -Encoding utf8 $saida
$r
"Pronto. O resultado ficou em $saida"
