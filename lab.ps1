$ErrorActionPreference = 'Continue'
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Op {
  [ComImport, Guid("43826d1e-e718-42ee-bc55-a1e261c37bfe"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
  public interface IShellItem { }
  [ComImport, Guid("947aab5f-0a5c-4c13-b4d6-4bf7836fc9f8"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
  public interface IFileOperation {
    uint Advise(IntPtr s); void Unadvise(uint c); void SetOperationFlags(uint f); void SetProgressMessage([MarshalAs(UnmanagedType.LPWStr)] string m);
    void SetProgressDialog(IntPtr d); void SetProperties(IntPtr p); void SetOwnerWindow(uint w); void ApplyPropertiesToItem(IShellItem i); void ApplyPropertiesToItems([MarshalAs(UnmanagedType.IUnknown)] object o);
    void RenameItem(IShellItem i, [MarshalAs(UnmanagedType.LPWStr)] string n, IntPtr s); void RenameItems([MarshalAs(UnmanagedType.IUnknown)] object o, [MarshalAs(UnmanagedType.LPWStr)] string n);
    void MoveItem(IShellItem i, IShellItem d, [MarshalAs(UnmanagedType.LPWStr)] string n, IntPtr s); void MoveItems([MarshalAs(UnmanagedType.IUnknown)] object o, IShellItem d);
    void CopyItem(IShellItem i, IShellItem d, [MarshalAs(UnmanagedType.LPWStr)] string n, IntPtr s); void CopyItems([MarshalAs(UnmanagedType.IUnknown)] object o, IShellItem d);
    void DeleteItem(IShellItem i, IntPtr s); void DeleteItems([MarshalAs(UnmanagedType.IUnknown)] object o);
    void NewItem(IShellItem d, uint a, [MarshalAs(UnmanagedType.LPWStr)] string n, [MarshalAs(UnmanagedType.LPWStr)] string t, IntPtr s);
    [PreserveSig] int PerformOperations(); [return: MarshalAs(UnmanagedType.Bool)] bool GetAnyOperationsAborted();
  }
  [ComImport, Guid("3ad05575-8857-4850-9277-11b85bdb8e09")] public class FileOperation { }
  [DllImport("shell32.dll", CharSet = CharSet.Unicode, PreserveSig = false)]
  static extern void SHCreateItemFromParsingName(string p, IntPtr b, [In] ref Guid r, [MarshalAs(UnmanagedType.Interface)] out IShellItem i);
  static IShellItem Item(string p) { var g = typeof(IShellItem).GUID; IShellItem i; SHCreateItemFromParsingName(p, IntPtr.Zero, ref g, out i); return i; }
  // FOF_SILENT 4, NOCONFIRMATION 0x10, ALLOWUNDO 0x40, NOCONFIRMMKDIR 0x200, NOERRORUI 0x400
  public static string Run(string what, string path, string extra, bool undo) {
    try {
      var op = (IFileOperation)new FileOperation(); op.SetOperationFlags(0x4u | 0x10u | 0x200u | 0x400u | (undo ? 0x40u : 0u));
      if (what == "delete") op.DeleteItem(Item(path), IntPtr.Zero);
      if (what == "rename") op.RenameItem(Item(path), extra, IntPtr.Zero);
      if (what == "newdir") op.NewItem(Item(path), 0x10, extra, null, IntPtr.Zero);
      if (what == "move") op.MoveItem(Item(path), Item(extra), null, IntPtr.Zero);
      if (what == "copyin") op.CopyItem(Item(extra), Item(path), null, IntPtr.Zero);
      var hr = op.PerformOperations(); return String.Format("0x{0:X8} aborted={1}", hr, op.GetAnyOperationsAborted());
    } catch (Exception e) { return "EXC " + e.Message; }
  }
}
'@
whoami /groups | Select-String 'BUILTIN'
$users = New-Object System.Security.Principal.SecurityIdentifier 'S-1-5-32-545'
function Deny($path, $rights) {
  $acl = Get-Acl $path
  $acl.AddAccessRule((New-Object System.Security.AccessControl.FileSystemAccessRule($users, $rights, 'None', 'None', 'Deny')))
  Set-Acl $path $acl
}
function Tree($base) {
  if (Test-Path $base) { icacls $base /reset /T /C /Q | Out-Null; Remove-Item $base -Recurse -Force -ErrorAction SilentlyContinue }
  New-Item -ItemType Directory "$base\Processos\Cliente\Processo 1\Provas" -Force | Out-Null
  New-Item -ItemType Directory "$base\Processos\Cliente\Documentos" -Force | Out-Null
  'x' | Set-Content "$base\Processos\Cliente\a.pdf"; 'x' | Set-Content "$base\Processos\Cliente\Processo 1\b.pdf"; 'x' | Set-Content "$base\Processos\Cliente\Processo 1\Provas\c.pdf"
  'x' | Set-Content "$base\fora.txt"
}
function Show($base) { (Get-ChildItem $base -Recurse | ForEach-Object { $_.FullName.Substring($base.Length + 1) }) -join ' | ' }

$logon = (whoami /logonid | Out-String).Trim()
Write-Output "undo=logon $logon"
$sid = if ($logon -match '^S-1-5-5-') { New-Object System.Security.Principal.SecurityIdentifier $logon } else { $users }
function DenyLogon($path, $rights) {
  $acl = Get-Acl $path
  $acl.AddAccessRule((New-Object System.Security.AccessControl.FileSystemAccessRule($sid, $rights, 'None', 'None', 'Deny')))
  Set-Acl $path $acl
}
$b = 'C:\lab'
$raiz = "$b\PIMDrive"
function Arvore {
  if (Test-Path $b) { icacls $b /reset /T /C /Q | Out-Null; cmd /c "rd /s /q $b" }
  New-Item -ItemType Directory "$raiz\Processos\Cliente\Processo 1\Provas" -Force | Out-Null
  New-Item -ItemType Directory "$raiz\Processos\Cliente\Documentos" -Force | Out-Null
  New-Item -ItemType Directory "$raiz\Lixeira" -Force | Out-Null
  New-Item -ItemType Directory "$raiz\Minha" -Force | Out-Null
  foreach ($f in 'Processos\Cliente\a.pdf', 'Processos\Cliente\Processo 1\b.pdf', 'Processos\Cliente\Processo 1\Provas\c.pdf', 'Lixeira\l.pdf', 'Minha\m.pdf', 'solto.pdf', 'Processos\Cliente\lido.pdf') { 'x' | Set-Content "$raiz\$f" }
  Deny "$raiz\Processos\Cliente\lido.pdf" 'Delete, WriteData, AppendData, WriteExtendedAttributes'
  Deny "$raiz\Lixeira\l.pdf" 'Delete, WriteData, AppendData, WriteExtendedAttributes'
}
function Trancar($quais) {
  if ($quais -ne 'sem a raiz') { DenyLogon $raiz 'DeleteSubdirectoriesAndFiles' }
  DenyLogon "$raiz\Lixeira" 'Delete'
  DenyLogon "$raiz\Processos\Cliente" 'Delete'
  Deny "$raiz\Processos" 'DeleteSubdirectoriesAndFiles, Delete, WriteData, AppendData, WriteExtendedAttributes'
}
foreach ($undo in $true, $false) {
  foreach ($caso in 'com a raiz', 'sem a raiz') {
    foreach ($o in 'delete Processos', 'delete Processos\Cliente', 'delete Processos\Cliente\Documentos', 'delete Processos\Cliente\lido.pdf', 'delete Lixeira', 'delete Lixeira\l.pdf', 'delete Minha', 'delete solto.pdf', 'delete .', 'rename Processos', 'rename Lixeira', 'rename Minha', 'rename Processos\Cliente') {
      Arvore; Trancar $caso
      $q, $onde = $o -split ' ', 2
      $alvo = if ($onde -eq '.') { $raiz } else { "$raiz\$onde" }
      $r = [Op]::Run($q, $alvo, 'Outro', $undo)
      $falta = @('Processos\Cliente\a.pdf', 'Processos\Cliente\Processo 1\b.pdf', 'Processos\Cliente\Processo 1\Provas\c.pdf', 'Processos\Cliente\lido.pdf', 'Processos\Cliente\Documentos', 'Lixeira\l.pdf', 'Minha\m.pdf', 'solto.pdf') | Where-Object { -not (Test-Path "$raiz\$_") }
      Write-Output "undo=$undo [$caso] $o => $r :: sumiu: $($falta -join ', ')"
    }
  }
}
Arvore; Trancar 'com a raiz'
Write-Output "undo=cmd rd: $(cmd /c "rd /s /q $raiz\Processos\Cliente 2>&1")"
Write-Output "undo=ficou: $(Show $raiz)"
Arvore; Trancar 'com a raiz'
Write-Output "undo=ps: $(Remove-Item "$raiz\Processos\Cliente" -Recurse -Force 2>&1 | Select-Object -First 2)"
Write-Output "undo=ficou: $(Show $raiz)"
