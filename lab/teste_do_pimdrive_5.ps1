# Ve como um arquivo seu chega ao OneDrive e ao PIMDrive quando VOCE o arrasta com o mouse. So olha: nao cria, nao move e nao apaga nada.
$ErrorActionPreference = 'Continue'
$saida = Join-Path $PSScriptRoot 'teste_do_pimdrive_5.txt'
Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
public class Passo { public long Usn; public ulong Arquivo; public ulong Pasta; public DateTime Hora; public uint Motivo; public uint Atributos; }
public static class Diario {
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr CreateFileW(string n, uint a, uint d, IntPtr s, uint c, uint f, IntPtr m);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool DeviceIoControl(IntPtr h, uint c, byte[] i, int ni, byte[] o, int no, out int r, IntPtr v);
    [DllImport("kernel32.dll", SetLastError = true)] static extern IntPtr OpenFileById(IntPtr v, byte[] d, uint a, uint s, IntPtr x, uint f);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern int GetFinalPathNameByHandleW(IntPtr h, StringBuilder b, int n, uint f);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    static IntPtr V; static ulong Id; static Dictionary<ulong, string> pastas = new Dictionary<ulong, string>();
    public static long Primeiro, Proximo;
    public static string Abrir(string disco) {
        V = CreateFileW("\\\\.\\" + disco, 0x20, 7, IntPtr.Zero, 3, 0, IntPtr.Zero); if (V == new IntPtr(-1)) return "nao abre o disco: " + Marshal.GetLastWin32Error();
        return Agora() ? "" : "sem o diario: " + Marshal.GetLastWin32Error();
    }
    public static bool Agora() { byte[] o = new byte[80]; int r; if (!DeviceIoControl(V, 0x000900f4, null, 0, o, o.Length, out r, IntPtr.Zero)) return false; Id = BitConverter.ToUInt64(o, 0); Primeiro = BitConverter.ToInt64(o, 8); Proximo = BitConverter.ToInt64(o, 16); return true; }
    public static List<Passo> Ler(long de, DateTime desde, out string erro) {
        List<Passo> x = new List<Passo>(); byte[] b = new byte[1 << 16]; erro = "";
        while (true) {
            byte[] q = new byte[40]; BitConverter.GetBytes(de).CopyTo(q, 0); BitConverter.GetBytes((uint)0x3307).CopyTo(q, 8); BitConverter.GetBytes(Id).CopyTo(q, 32);   // escrita, criacao, exclusao e mudanca de nome
            int n; if (!DeviceIoControl(V, 0x000903ab, q, 40, b, b.Length, out n, IntPtr.Zero)) { erro = "erro " + Marshal.GetLastWin32Error(); break; }
            if (n < 8) break; long proximo = BitConverter.ToInt64(b, 0);
            for (int i = 8; i + 60 <= n;) { int t = BitConverter.ToInt32(b, i); if (t == 0) break; if (BitConverter.ToUInt16(b, i + 4) == 2) { Passo p = new Passo(); p.Arquivo = BitConverter.ToUInt64(b, i + 8); p.Pasta = BitConverter.ToUInt64(b, i + 16); p.Usn = BitConverter.ToInt64(b, i + 24); p.Hora = DateTime.FromFileTime(BitConverter.ToInt64(b, i + 32)); p.Motivo = BitConverter.ToUInt32(b, i + 40); p.Atributos = BitConverter.ToUInt32(b, i + 52); if (p.Hora >= desde) x.Add(p); } i += t; }
            if (proximo <= de || n == 8) break; de = proximo;
        }
        return x;
    }
    public static string Caminho(ulong id) {
        byte[] d = new byte[24]; BitConverter.GetBytes(24).CopyTo(d, 0); BitConverter.GetBytes(id).CopyTo(d, 8);
        IntPtr h = OpenFileById(V, d, 0x80, 7, IntPtr.Zero, 0x02200000); if (h == new IntPtr(-1)) return "";
        StringBuilder s = new StringBuilder(2048); int n = GetFinalPathNameByHandleW(h, s, s.Capacity, 0); CloseHandle(h); string c = n > 0 ? s.ToString() : ""; return c.StartsWith("\\\\?\\") ? c.Substring(4) : c;
    }
    public static string Pasta(ulong id) { string c; if (!pastas.TryGetValue(id, out c)) { c = Caminho(id); pastas[id] = c; } return c; }
}
public static class Mouse {
    [DllImport("user32.dll")] static extern short GetAsyncKeyState(int k);
    [DllImport("user32.dll")] static extern bool GetCursorPos(out long p);
    [DllImport("user32.dll")] static extern IntPtr WindowFromPoint(long p);
    [DllImport("user32.dll")] static extern IntPtr GetAncestor(IntPtr h, uint f);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetWindowTextW(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint p);
    static volatile bool olhando; static Thread t; public static List<string> Soltas = new List<string>();
    static string Onde() { long p; GetCursorPos(out p); IntPtr h = WindowFromPoint(p), r = GetAncestor(h, 2); StringBuilder a = new StringBuilder(200), b = new StringBuilder(200), c = new StringBuilder(200); GetClassNameW(h, a, 200); GetClassNameW(r, b, 200); GetWindowTextW(r, c, 200); uint q; GetWindowThreadProcessId(r, out q); string n = ""; try { n = System.Diagnostics.Process.GetProcessById((int)q).ProcessName; } catch { } return n + " | " + b + " | " + a + " | " + c; }
    public static void Olhar() { Soltas.Clear(); olhando = true; t = new Thread(delegate() { bool antes = false; string de = ""; DateTime d = DateTime.Now; while (olhando) { bool agora = (GetAsyncKeyState(1) & 0x8000) != 0; if (agora && !antes) { de = Onde(); d = DateTime.Now; } if (!agora && antes && (DateTime.Now - d).TotalMilliseconds > 250) { string k = ((GetAsyncKeyState(0x11) & 0x8000) != 0 ? "+Ctrl" : "") + ((GetAsyncKeyState(0x10) & 0x8000) != 0 ? "+Shift" : "") + ((GetAsyncKeyState(0x12) & 0x8000) != 0 ? "+Alt" : ""); lock (Soltas) Soltas.Add(DateTime.Now.ToString("HH:mm:ss.fff") + " pegou em [" + de + "] e soltou em [" + Onde() + "] " + k); } antes = agora; Thread.Sleep(8); } }); t.IsBackground = true; t.Start(); }
    public static void Parar() { olhando = false; if (t != null) t.Join(); }
}
'@
$nuvens = [ordered]@{}
foreach ($s in Get-ChildItem 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\SyncRootManager' -ErrorAction SilentlyContinue) { $u = Get-Item "$($s.PSPath)\UserSyncRoots" -ErrorAction SilentlyContinue; if ($u) { foreach ($v in $u.GetValueNames()) { $p = $u.GetValue($v); if ($p) { $nuvens[$p.TrimEnd('\')] = ($s.PSChildName -split '!')[0] } } } }
if ($env:OneDrive -and -not $nuvens.Contains($env:OneDrive.TrimEnd('\'))) { $nuvens[$env:OneDrive.TrimEnd('\')] = 'OneDrive (sem registro)' }
function Nuvem($c) { foreach ($n in $nuvens.Keys) { if ($c -and (($c + '\').StartsWith($n + '\', [StringComparison]::OrdinalIgnoreCase))) { return $n } }; '' }
function Motivos($m) { $r = @(); if ($m -band 0x100) { $r += 'CRIADO' }; if ($m -band 0x1000) { $r += 'SAIU' }; if ($m -band 0x2000) { $r += 'ENTROU' }; if ($m -band 0x200) { $r += 'APAGADO' }; if ($m -band 7) { $r += 'escrito' }; $r -join '+' }
# o que entrou nas nuvens: de fora (o proprio original) ou criado la (uma copia)
function Entradas($passos) {
    $saiu = @{}; $feito = @{}
    foreach ($p in $passos) {
        if ($p.Atributos -band 0x10) { continue }
        if ($p.Motivo -band 0x1000 -and -not ($p.Motivo -band 0x2000)) { $saiu[$p.Arquivo] = $p; continue }
        $c = Nuvem ([Diario]::Pasta($p.Pasta)); if (-not $c) { continue }
        if ($p.Motivo -band 0x2000 -and $saiu.Contains($p.Arquivo)) { $d = [Diario]::Pasta($saiu[$p.Arquivo].Pasta); $saiu.Remove($p.Arquivo); if ((Nuvem $d) -or $feito["$($p.Arquivo)m"]) { continue }; $feito["$($p.Arquivo)m"] = 1; [pscustomobject]@{Nuvem = $c; Texto = "  $($p.Hora.ToString('HH:mm:ss.fff')) MOVIDO de $d para $([Diario]::Pasta($p.Pasta)) | $(Split-Path ([Diario]::Caminho($p.Arquivo) + ' ') -Leaf)" } }
        elseif ($p.Motivo -band 0x100 -and -not $feito["$($p.Arquivo)c"]) { $feito["$($p.Arquivo)c"] = 1; $a = [Diario]::Caminho($p.Arquivo); if (-not $a) { continue }; $n = Split-Path $a -Leaf; $mesa = Join-Path ([Environment]::GetFolderPath('Desktop')) $n; [pscustomobject]@{Nuvem = $c; Texto = "  $($p.Hora.ToString('HH:mm:ss.fff')) CRIADO em $([Diario]::Pasta($p.Pasta)) | $n$(if (Test-Path -LiteralPath $mesa) { ' | o original esta na Area de Trabalho' })" } }
    }
}
$r = New-Object System.Collections.ArrayList; function Diz($t) { [void]$r.Add($t); $t }
$w = Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion'; Diz "Windows $($w.DisplayVersion) $($w.CurrentBuild).$($w.UBR)"
foreach ($n in $nuvens.Keys) { Diz "$($nuvens[$n]): $n" }
$e = [Diario]::Abrir($env:SystemDrive); if ($e) { Diz $e }
else {
    $erro = ''; 'Lendo o que ja aconteceu hoje (pode levar um minuto)...'
    $velhos = [Diario]::Ler([Diario]::Primeiro, (Get-Date).Date, [ref]$erro); Diz "o diario do disco: $($velhos.Count) registros de hoje, desde $(if ($velhos.Count) { $velhos[0].Hora.ToString('HH:mm') }) $erro"
    $todas = @(Entradas $velhos)
    foreach ($n in $nuvens.Keys) { Diz "== o que ja entrou hoje em $($nuvens[$n])"; $l = @($todas | Where-Object Nuvem -eq $n); foreach ($m in 'MOVIDO', 'CRIADO') { $q = @($l | Where-Object Texto -like "*$m*"); Diz " ${m}: $($q.Count)"; $q | Select-Object -Last 15 | ForEach-Object { Diz $_.Texto } } }
    foreach ($n in $nuvens.Keys) {
        ''; $quem = $nuvens[$n]; Diz "== agora, com o mouse: $quem"; [void][Diario]::Agora(); $aqui = [Diario]::Proximo; [Mouse]::Olhar()
        if ($env:LAB) { & ([scriptblock]::Create($env:LAB)) $n; $letra = 'lab' } else {
            Write-Host "Arraste UM arquivo do seu computador para dentro do $quem, do mesmo jeito que voce faz sempre." -ForegroundColor Yellow
            Write-Host 'Antes de soltar, leia a etiqueta que aparece junto do mouse: "Mover para..." ou "Copiar para...".' -ForegroundColor Yellow
            $letra = Read-Host 'Depois de soltar, digite aqui M (Mover), C (Copiar) ou N (nao apareceu) e aperte Enter'
        }
        Start-Sleep 2; [Mouse]::Parar(); Diz "  a etiqueta: $letra"; foreach ($s in [Mouse]::Soltas) { Diz "  mouse: $s" }
        $novos = [Diario]::Ler($aqui, (Get-Date).AddHours(-1), [ref]$erro); foreach ($x in @(Entradas $novos)) { Diz $x.Texto }
        $ids = @{}; foreach ($p in $novos) { if (-not ($p.Atributos -band 0x10) -and (Nuvem ([Diario]::Pasta($p.Pasta)))) { $ids[$p.Arquivo] = 1 } }
        $k = 0; foreach ($p in $novos) { if ($ids[$p.Arquivo] -and $k -lt 40) { $k++; Diz "    $($p.Hora.ToString('HH:mm:ss.fff')) $(Motivos $p.Motivo) em $([Diario]::Pasta($p.Pasta)) | $('{0:X}' -f $p.Arquivo)" } }
    }
}
$r | Out-File -Encoding utf8 $saida
"Pronto. O resultado ficou em $saida"
