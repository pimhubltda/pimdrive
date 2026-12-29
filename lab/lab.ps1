$ErrorActionPreference = 'Continue'
$codigo = @'
using System;
using System.IO;
using System.Runtime.InteropServices;
public static class Provedor {
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    struct Registro { public uint Tam; public string Nome, Versao; public IntPtr Id; public uint IdTam; public IntPtr Arq; public uint ArqTam; public Guid Prov; }
    [StructLayout(LayoutKind.Sequential)]
    struct Politicas { public uint Tam; public ushort Hid, HidM, Pop, PopM; public uint InSync, Hard, Ger; }
    [StructLayout(LayoutKind.Sequential)] struct Retorno { public uint Tipo; public IntPtr F; }
    [StructLayout(LayoutKind.Sequential)]
    struct Basico { public long Criado, Acessado, Escrito, Mudado; public uint Atributos; public uint pad; }
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    struct Novo { public string Nome; public Basico B; public long Tamanho; public IntPtr Id; public uint IdTam; public uint Flags; public int Resultado; public long Usn; }
    [DllImport("cldapi.dll", CharSet = CharSet.Unicode)] static extern int CfRegisterSyncRoot(string p, ref Registro r, ref Politicas o, uint f);
    [DllImport("cldapi.dll", CharSet = CharSet.Unicode)] static extern int CfConnectSyncRoot(string p, Retorno[] t, IntPtr c, uint f, out long k);
    [DllImport("cldapi.dll", CharSet = CharSet.Unicode)] static extern int CfConvertToPlaceholder(IntPtr h, byte[] id, uint n, uint f, IntPtr usn, IntPtr o);
    [DllImport("cldapi.dll", CharSet = CharSet.Unicode)] static extern int CfUpdatePlaceholder(IntPtr h, IntPtr meta, byte[] id, uint n, IntPtr r, uint rn, uint f, IntPtr usn, IntPtr o);
    [DllImport("cldapi.dll", CharSet = CharSet.Unicode)] static extern int CfUnregisterSyncRoot(string p);
    [DllImport("cldapi.dll")] static extern int CfDisconnectSyncRoot(long k);
    public static string Sair(string p) { int a = CfDisconnectSyncRoot(chave); int b = CfUnregisterSyncRoot(p); return a.ToString("X8") + " " + b.ToString("X8"); }
    [DllImport("cldapi.dll", CharSet = CharSet.Unicode)] static extern int CfSetInSyncState(IntPtr h, uint s, uint f, IntPtr usn);
    [DllImport("cldapi.dll", CharSet = CharSet.Unicode)] static extern int CfSetPinState(IntPtr h, uint s, uint f, IntPtr o);
    [DllImport("cldapi.dll", CharSet = CharSet.Unicode)] static extern int CfCreatePlaceholders(string b, [In, Out] Novo[] n, uint q, uint f, out uint feitos);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true, EntryPoint = "CreateFileW")]
    static extern IntPtr CreateFile(string nome, uint acesso, uint divide, IntPtr s, uint como, uint flags, IntPtr m);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    [DllImport("shell32.dll", CharSet = CharSet.Unicode)] static extern void SHChangeNotify(int e, uint f, string a, string b);
    static IntPtr Abrir(string p) { return CreateFile(p, 0xC0000000, 7, IntPtr.Zero, 3, 0x02200000, IntPtr.Zero); }
    static byte[] id = new byte[] { 65, 0, 66, 0, 0, 0 };
    static long chave;
    public static string Registrar(string p) {
        Registro r = new Registro(); r.Tam = (uint)Marshal.SizeOf(typeof(Registro)); r.Nome = "Lab"; r.Versao = "1"; r.Prov = new Guid("11111111-2222-3333-4444-555555555555");
        r.Id = Marshal.AllocHGlobal(4); r.IdTam = 4;
        Politicas o = new Politicas(); o.Tam = (uint)Marshal.SizeOf(typeof(Politicas)); o.Hid = 2; o.Pop = 2; o.InSync = 0x80000000;
        int a = CfRegisterSyncRoot(p, ref r, ref o, 0);
        int b = CfConnectSyncRoot(p, new Retorno[] { new Retorno { Tipo = 0xffffffff } }, IntPtr.Zero, 0, out chave);
        return a.ToString("X8") + " " + b.ToString("X8");
    }
    public static string Converter(string p, uint f) { IntPtr h = Abrir(p); int r = CfConvertToPlaceholder(h, id, 6, f, IntPtr.Zero, IntPtr.Zero); CloseHandle(h); return r.ToString("X8"); }
    public static string Atualizar(string p, uint f) { IntPtr h = Abrir(p); int r = CfUpdatePlaceholder(h, IntPtr.Zero, id, 6, IntPtr.Zero, 0, f, IntPtr.Zero, IntPtr.Zero); CloseHandle(h); return r.ToString("X8"); }
    public static string Marcar(string p, uint s) { IntPtr h = Abrir(p); int r = CfSetInSyncState(h, s, 0, IntPtr.Zero); CloseHandle(h); return r.ToString("X8"); }
    public static string Pino(string p, uint s) { IntPtr h = Abrir(p); int r = CfSetPinState(h, s, 0, IntPtr.Zero); CloseHandle(h); return r.ToString("X8"); }
    public static string Criar(string pasta, string nome, bool dir, uint f) {
        Novo n = new Novo(); n.Nome = nome; long t = DateTime.UtcNow.ToFileTimeUtc(); n.B.Criado = n.B.Acessado = n.B.Escrito = n.B.Mudado = t; n.B.Atributos = dir ? 0x10u : 0x20u;
        n.Tamanho = dir ? 0 : 5000; n.Id = Marshal.AllocHGlobal(6); Marshal.Copy(id, 0, n.Id, 6); n.IdTam = 6; n.Flags = f; uint q;
        Novo[] v = new Novo[] { n }; int r = CfCreatePlaceholders(pasta, v, 1, 0, out q); return r.ToString("X8") + " " + v[0].Resultado.ToString("X8");
    }
    public static void Avisar(string p) { SHChangeNotify(0x2000, 0x1005, p, null); SHChangeNotify(0x1000, 0x1005, Path.GetDirectoryName(p), null); }
}
'@
Add-Type -TypeDefinition $codigo
$src = Get-Content "$PSScriptRoot\estado.ps1" -Raw
$c2 = [regex]::Match($src, "(?s)@'\r?\n(.*?)\r?\n'@").Groups[1].Value
Add-Type -TypeDefinition $c2; [Nuvem]::Mostrar()
$shell = New-Object -ComObject Shell.Application
$fn = [regex]::Match($src, '(?s)function Linha.*?\r?\n\}').Value
Invoke-Expression $fn
function Ver($titulo) {
    Start-Sleep -Milliseconds 600
    $script:shell = New-Object -ComObject Shell.Application
    "--- $titulo"
    Linha $raiz 'Processos' 0
    foreach ($c in 'Alda', 'Bia') { if (Test-Path "$raiz\Processos\$c") { Linha "$raiz\Processos" $c 1; foreach ($s in [IO.Directory]::GetFileSystemEntries("$raiz\Processos\$c") | Sort-Object) { Linha "$raiz\Processos\$c" (Split-Path $s -Leaf) 2 } } }
}
$raiz = "$env:USERPROFILE\LabDrive"; New-Item -ItemType Directory -Force $raiz | Out-Null
$sid = [Security.Principal.WindowsIdentity]::GetCurrent().User.Value
$k = "HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\SyncRootManager\Lab!$sid!um"
New-Item -Force $k | Out-Null; New-ItemProperty $k DisplayNameResource -Value 'Lab' | Out-Null; New-ItemProperty $k IconResource -Value '%SystemRoot%\system32\shell32.dll,1' -PropertyType ExpandString | Out-Null
New-ItemProperty $k Flags -Value 0x22 -PropertyType DWord | Out-Null
New-Item -Force "$k\UserSyncRoots" | Out-Null; New-ItemProperty "$k\UserSyncRoots" $sid -Value $raiz | Out-Null
"registro: $([Provedor]::Registrar($raiz))"
$IS = 1; $FULL = 8; $DEMANDA = 4    # CF_CONVERT_FLAG: MARK_IN_SYNC=1, DEHYDRATE=2, ENABLE_ON_DEMAND_POPULATION=4, ALWAYS_FULL=8
foreach ($d in 'Processos', 'Processos\Alda', 'Processos\Bia') { New-Item -ItemType Directory "$raiz\$d" | Out-Null; "$d converter $([Provedor]::Converter("$raiz\$d", $IS + $FULL)) pino $([Provedor]::Pino("$raiz\$d", 4))" }

$ini = "[.ShellClassInfo]`r`nDefaultDropEffect=1`r`n"
function Gravar($p) { [IO.File]::WriteAllText("$p\desktop.ini", $ini); [IO.File]::SetAttributes("$p\desktop.ini", 'Hidden,System') }
function Sistema($p) { [IO.File]::SetAttributes($p, ([IO.File]::GetAttributes($p) -bor [IO.FileAttributes]::System)) }
[IO.File]::WriteAllText("$raiz\Processos\Alda\a.txt", 'x'); "a converter $([Provedor]::Converter("$raiz\Processos\Alda\a.txt", $IS))"
Ver 'D0 sem o desktop.ini'
Gravar "$raiz\Processos\Alda"; Sistema "$raiz\Processos\Alda"; Ver 'D1 comum em Alda'
"pino excluido $([Provedor]::Pino("$raiz\Processos\Alda\desktop.ini", 3))"; Ver 'D2 comum com o pino excluido'
"converter $([Provedor]::Converter("$raiz\Processos\Alda\desktop.ini", $IS + $FULL))"; Ver 'D3 convertido, sempre inteiro (ainda excluido)'
Gravar "$raiz\Processos\Bia"; Sistema "$raiz\Processos\Bia"; "Bia converter $([Provedor]::Converter("$raiz\Processos\Bia\desktop.ini", $IS + $FULL))"; Ver 'D4 convertido em Bia, sem o pino'
[IO.File]::WriteAllText("$raiz\Processos\Bia\novo.txt", 'x'); Ver 'D5 um arquivo comum em Bia (o que deve ficar pendente)'
"existe: " + (Test-Path -LiteralPath "$raiz\Processos\Bia\desktop.ini") + " " + [IO.File]::ReadAllText("$raiz\Processos\Bia\desktop.ini").Length
"sair $([Provedor]::Sair($raiz))"
