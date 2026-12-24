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
$b = 'C:\lab'
foreach ($undo in $true, $false) {
  foreach ($caso in 'livre', 'so o pai', 'pai e cliente') {
    foreach ($o in 'delete', 'rename', 'newdir', 'newdir-dentro', 'copyin', 'move', 'delete-arquivo', 'delete-processo') {
      Tree $b
      $p = "$b\Processos"; $c = "$p\Cliente"
      if ($caso -ne 'livre') { Deny $p 'DeleteSubdirectoriesAndFiles, Delete, WriteData, AppendData, WriteExtendedAttributes' }
      if ($caso -eq 'pai e cliente') { Deny $c 'Delete' }
      $r = switch ($o) {
        'delete' { [Op]::Run('delete', $c, '', $undo) }
        'rename' { [Op]::Run('rename', $c, 'Outro', $undo) }
        'newdir' { [Op]::Run('newdir', $p, 'Nova pasta', $undo) }
        'newdir-dentro' { [Op]::Run('newdir', $c, 'Nova pasta', $undo) }
        'copyin' { [Op]::Run('copyin', $p, "$b\fora.txt", $undo) }
        'move' { [Op]::Run('move', $c, $b, $undo) }
        'delete-arquivo' { [Op]::Run('delete', "$c\a.pdf", '', $undo) }
        'delete-processo' { [Op]::Run('delete', "$c\Processo 1", '', $undo) }
      }
      Write-Output "[undo=$undo] [$caso] $o => $r :: $(Show $b)"
    }
  }
}
