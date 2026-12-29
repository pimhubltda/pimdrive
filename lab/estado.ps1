# Le o estado das pastas do PIMDrive como o Windows e o Explorador o veem. So le: nao muda, nao abre e nao apaga nada.
param([string]$Raiz = "$env:USERPROFILE\PIMDrive\Processos", [string]$Saida = "")
$ErrorActionPreference = 'Continue'
$codigo = @'
using System;
using System.Runtime.InteropServices;
public static class Nuvem {
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    public struct Dados {
        public uint Atributos; public long Criado, Acessado, Escrito; public uint TamA, TamB, Reparse, Reservado1;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 260)] public string Nome;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 14)] public string Curto;
    }
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true, EntryPoint = "FindFirstFileW")]
    static extern IntPtr FindFirstFile(string nome, out Dados d);
    [DllImport("kernel32.dll")] static extern bool FindClose(IntPtr h);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true, EntryPoint = "CreateFileW")]
    static extern IntPtr CreateFile(string nome, uint acesso, uint divide, IntPtr s, uint como, uint flags, IntPtr m);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    [DllImport("cldapi.dll")] static extern uint CfGetPlaceholderStateFromAttributeTag(uint atributos, uint tag);
    [DllImport("cldapi.dll")] static extern int CfGetPlaceholderInfo(IntPtr h, int classe, byte[] buf, uint tam, out uint lido);
    [DllImport("ntdll.dll")] static extern byte RtlSetProcessPlaceholderCompatibilityMode(byte modo);
    public static void Mostrar() { RtlSetProcessPlaceholderCompatibilityMode(2); }
    public static string Ler(string caminho) {
        Dados d; caminho = @"\\?\" + caminho; IntPtr h = FindFirstFile(caminho, out d);
        if (h == new IntPtr(-1)) return "nao achado";
        FindClose(h);
        uint e = CfGetPlaceholderStateFromAttributeTag(d.Atributos, d.Reparse);
        string r = "attr=" + d.Atributos.ToString("X8") + " tag=" + d.Reparse.ToString("X8") + " estado=" + e.ToString("X2");
        IntPtr f = CreateFile(caminho, 0x80, 7, IntPtr.Zero, 3, 0x02200000, IntPtr.Zero);
        if (f != new IntPtr(-1)) {
            byte[] b = new byte[4096]; uint n;
            int hr = CfGetPlaceholderInfo(f, 0, b, 4096, out n);
            if (hr == 0 || hr == unchecked((int)0x800700EA)) r += " pin=" + BitConverter.ToInt32(b, 0) + " sinc=" + BitConverter.ToInt32(b, 4);
            else r += " info=" + hr.ToString("X8");
            CloseHandle(f);
        } else r += " abrir=" + Marshal.GetLastWin32Error();
        return r;
    }
}
'@
Add-Type -TypeDefinition $codigo
[Nuvem]::Mostrar()
$shell = New-Object -ComObject Shell.Application
function Linha($pasta, $nome, $nivel) {
    $item = $shell.Namespace($pasta).ParseName($nome)
    $p = foreach ($x in 'System.StorageProviderState', 'System.FilePlaceholderStatus', 'System.StorageProviderAggregatedCustomStates', 'System.StorageProviderTransferProgress') { $v = $item.ExtendedProperty($x); if ($v -is [array]) { $v = $v -join '/' }; "$v" }
    $curto = if ($nome.Length -gt 14) { $nome.Substring(0, 14) } else { $nome }
    "{0}{1,-15} expl={2,-3} status={3,-3} agreg={4} transf={5} {6}" -f ('  ' * $nivel), $curto, $p[0], $p[1], $p[2], $p[3], ([Nuvem]::Ler("$pasta\$nome"))
}
$script:linhas = New-Object System.Collections.Generic.List[string]
$script:linhas.Add("Windows $([Environment]::OSVersion.Version)  $(Get-Date -Format s)")
$pai = Split-Path $Raiz
$script:linhas.Add((Linha $pai (Split-Path $Raiz -Leaf) 0))
# Desce sempre um nivel; dai para baixo, so no que o Explorador mostra como pendente. A pasta que esta so na nuvem nao e aberta.
function Descer($pasta, $nivel) {
    foreach ($s in [IO.Directory]::GetFileSystemEntries($pasta) | Sort-Object) {
        $l = Linha $pasta (Split-Path $s -Leaf) $nivel
        $script:linhas.Add($l)
        $a = [uint32][IO.File]::GetAttributes($s)
        if (($a -band 0x10) -and -not ($a -band 0x400000) -and $nivel -lt 6 -and ($nivel -eq 1 -or $l -match 'expl=(10|0|)\s')) { Descer $s ($nivel + 1) }
    }
}
Descer $Raiz 1
if ($Saida) { [IO.File]::WriteAllLines($Saida, $script:linhas); "Pronto: $($script:linhas.Count) linhas em $Saida" } else { $script:linhas }
