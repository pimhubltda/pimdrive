# Confere se o Windows deixa o PIMDrive saber de qual pasta um arquivo saiu, para devolver o original ao lugar.
# So mexe em arquivos de teste que ele mesmo cria na pasta temporaria.
$ErrorActionPreference = 'Continue'
$saida = Join-Path $PSScriptRoot 'teste_do_pimdrive_2.txt'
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
$w = Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion'
$r = @("Windows $($w.DisplayVersion) $($w.CurrentBuild).$($w.UBR)", ([Diario]::Testar((Join-Path $env:TEMP 'teste_do_pimdrive'))))
$r | Out-File -Encoding utf8 $saida
$r
"Pronto. O resultado ficou em $saida"
