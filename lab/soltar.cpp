// lab: o que o Explorador faz ao soltar um arquivo numa pasta com o Desktop.ini DefaultDropEffect=1
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shlwapi.h>
#include <cfapi.h>
#include <winioctl.h>
#include <winternl.h>
#include <cstdio>
#include <string>
#include <vector>
#include <atomic>
#include <thread>
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "cldapi.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "uuid.lib")
#pragma comment(lib, "user32.lib")
using std::wstring;
#define CF_SIZE_OF_OP_PARAM(field) (FIELD_OFFSET(CF_OPERATION_PARAMETERS, field) + sizeof(((CF_OPERATION_PARAMETERS *)0)->field))
static void grava(const wstring &p, const char *t) { HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); DWORD n; if (h == INVALID_HANDLE_VALUE) { wprintf(L"  nao gravou %ls: %lu\n", p.c_str(), GetLastError()); return; } WriteFile(h, t, (DWORD)strlen(t), &n, nullptr); CloseHandle(h); }
static const char *INI = "[.ShellClassInfo]\r\nDefaultDropEffect=1\r\n";
static void ini(const wstring &p, bool sistema = true) { grava(p + L"\\desktop.ini", INI); SetFileAttributesW((p + L"\\desktop.ini").c_str(), FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM); if (sistema) SetFileAttributesW(p.c_str(), GetFileAttributesW(p.c_str()) | FILE_ATTRIBUTE_SYSTEM); }
static const wchar_t *nome(DWORD e) { return e == 1 ? L"COPIAR" : e == 2 ? L"MOVER" : e == 4 ? L"ATALHO" : e == 0 ? L"NADA" : L"?"; }
struct Fonte : IDropSource { ULONG r = 1; STDMETHODIMP QueryInterface(REFIID i, void **p) { if (i == IID_IUnknown || i == IID_IDropSource) { *p = this; return S_OK; } *p = nullptr; return E_NOINTERFACE; } STDMETHODIMP_(ULONG) AddRef() { return ++r; } STDMETHODIMP_(ULONG) Release() { return --r; } STDMETHODIMP QueryContinueDrag(BOOL, DWORD) { return S_OK; } STDMETHODIMP GiveFeedback(DWORD) { return S_OK; } };
static IDataObject *dados(const wstring &arq) { IShellItem *i = nullptr; IDataObject *d = nullptr; HRESULT h = SHCreateItemFromParsingName(arq.c_str(), nullptr, IID_PPV_ARGS(&i)); if (SUCCEEDED(h)) { h = i->BindToHandler(nullptr, BHID_DataObject, IID_PPV_ARGS(&d)); i->Release(); } if (FAILED(h)) wprintf(L"  sem dados: %08lx\n", h); return d; }
static void bomba(int ms) { DWORD t = GetTickCount(); MSG m; while (GetTickCount() - t < (DWORD)ms) { while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } Sleep(20); } }
static void ver(const wstring &rotulo, const wstring &pasta, const wstring &arq, bool soltar, DWORD teclas = MK_LBUTTON) {
    for (int modo = 0; modo < 2; ++modo) {              // 0: em cima do ícone da pasta; 1: na janela aberta dela
        IShellItem *i = nullptr; IDropTarget *t = nullptr; HRESULT h = SHCreateItemFromParsingName(pasta.c_str(), nullptr, IID_PPV_ARGS(&i));
        if (FAILED(h)) { wprintf(L"%ls: sem a pasta %08lx\n", rotulo.c_str(), h); return; }
        if (modo == 0) h = i->BindToHandler(nullptr, BHID_SFUIObject, IID_PPV_ARGS(&t));
        else { IShellFolder *f = nullptr; h = i->BindToHandler(nullptr, BHID_SFObject, IID_PPV_ARGS(&f)); if (SUCCEEDED(h)) { h = f->CreateViewObject(GetDesktopWindow(), IID_IDropTarget, (void **)&t); f->Release(); } }
        i->Release();
        if (FAILED(h) || !t) { wprintf(L"%ls [%ls]: sem o alvo %08lx\n", rotulo.c_str(), modo ? L"janela" : L"icone", h); continue; }
        IDataObject *d = dados(arq); if (!d) return;
        DWORD e = DROPEFFECT_COPY | DROPEFFECT_MOVE | DROPEFFECT_LINK; POINTL p{10, 10};
        h = t->DragEnter(d, teclas, p, &e);
        DWORD e2 = DROPEFFECT_COPY | DROPEFFECT_MOVE | DROPEFFECT_LINK; t->DragOver(teclas, p, &e2);
        wprintf(L"%ls [%ls]: %ls (%lu) / DragOver %ls  hr=%08lx\n", rotulo.c_str(), modo ? L"janela" : L"icone", nome(e), e, nome(e2), h);
        if (soltar && modo == 1) { DWORD e3 = DROPEFFECT_COPY | DROPEFFECT_MOVE | DROPEFFECT_LINK; h = t->Drop(d, teclas & ~MK_LBUTTON, p, &e3); bomba(3000); wprintf(L"    soltou: efeito=%lu hr=%08lx original existe=%d chegou=%d\n", e3, h, PathFileExistsW(arq.c_str()), PathFileExistsW((pasta + L"\\" + PathFindFileNameW(arq.c_str())).c_str())); }
        else t->DragLeave();
        d->Release(); t->Release();
    }
}

// ---- a pasta só na nuvem
static CF_CONNECTION_KEY chave; static std::atomic<int> pedidos{0}, lidos{0}; static bool comIni = true; static wstring raiz;
static void CALLBACK buscaPasta(const CF_CALLBACK_INFO *i, const CF_CALLBACK_PARAMETERS *p) {
    ++pedidos; wprintf(L"    <pedido de %ls pattern=%ls pid %s>\n", i->NormalizedPath, p->FetchPlaceholders.Pattern ? p->FetchPlaceholders.Pattern : L"-", i->ProcessInfo && i->ProcessInfo->ProcessId == GetCurrentProcessId() ? L"meu" : L"outro");
    CF_PLACEHOLDER_CREATE_INFO n[2] = {}; LARGE_INTEGER a; FILETIME ft; GetSystemTimeAsFileTime(&ft); a.LowPart = ft.dwLowDateTime; a.HighPart = ft.dwHighDateTime;
    n[0].RelativeFileName = L"documento.txt"; n[1].RelativeFileName = L"desktop.ini";
    for (auto &x : n) { x.FileIdentity = L"x"; x.FileIdentityLength = 4; x.Flags = CF_PLACEHOLDER_CREATE_FLAG_MARK_IN_SYNC; x.FsMetadata.FileSize.QuadPart = strlen(INI); x.FsMetadata.BasicInfo.FileAttributes = FILE_ATTRIBUTE_NORMAL; x.FsMetadata.BasicInfo.CreationTime = x.FsMetadata.BasicInfo.LastWriteTime = x.FsMetadata.BasicInfo.LastAccessTime = x.FsMetadata.BasicInfo.ChangeTime = a; }
    n[1].FsMetadata.BasicInfo.FileAttributes = FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM;
    CF_OPERATION_INFO o = {}; o.StructSize = sizeof o; o.Type = CF_OPERATION_TYPE_TRANSFER_PLACEHOLDERS; o.ConnectionKey = i->ConnectionKey; o.TransferKey = i->TransferKey;
    CF_OPERATION_PARAMETERS q = {}; q.ParamSize = CF_SIZE_OF_OP_PARAM(TransferPlaceholders); q.TransferPlaceholders.Flags = CF_OPERATION_TRANSFER_PLACEHOLDERS_FLAG_DISABLE_ON_DEMAND_POPULATION; q.TransferPlaceholders.PlaceholderTotalCount.QuadPart = q.TransferPlaceholders.PlaceholderCount = comIni ? 2 : 1; q.TransferPlaceholders.PlaceholderArray = n;
    HRESULT h = CfExecute(&o, &q); wprintf(L"    <respondi %08lx>\n", h);
}
static void CALLBACK buscaDados(const CF_CALLBACK_INFO *i, const CF_CALLBACK_PARAMETERS *) {
    ++lidos; wprintf(L"    <conteudo de %ls>\n", i->NormalizedPath);
    CF_OPERATION_INFO o = {}; o.StructSize = sizeof o; o.Type = CF_OPERATION_TYPE_TRANSFER_DATA; o.ConnectionKey = i->ConnectionKey; o.TransferKey = i->TransferKey;
    CF_OPERATION_PARAMETERS q = {}; q.ParamSize = CF_SIZE_OF_OP_PARAM(TransferData); q.TransferData.Buffer = INI; q.TransferData.Length.QuadPart = strlen(INI);
    HRESULT h = CfExecute(&o, &q); wprintf(L"    <mandei o conteudo %08lx>\n", h);
}
static void pastaNaNuvem(const wchar_t *n, DWORD atributos) {
    CF_PLACEHOLDER_CREATE_INFO x = {}; LARGE_INTEGER a; FILETIME ft; GetSystemTimeAsFileTime(&ft); a.LowPart = ft.dwLowDateTime; a.HighPart = ft.dwHighDateTime;
    x.RelativeFileName = n; x.FileIdentity = L"p"; x.FileIdentityLength = 4; x.Flags = CF_PLACEHOLDER_CREATE_FLAG_MARK_IN_SYNC; x.FsMetadata.BasicInfo.FileAttributes = FILE_ATTRIBUTE_DIRECTORY | atributos; x.FsMetadata.BasicInfo.CreationTime = x.FsMetadata.BasicInfo.LastWriteTime = x.FsMetadata.BasicInfo.LastAccessTime = x.FsMetadata.BasicInfo.ChangeTime = a;
    DWORD feitos = 0; HRESULT h = CfCreatePlaceholders(raiz.c_str(), &x, 1, CF_CREATE_FLAG_NONE, &feitos); wprintf(L"pasta %ls: %08lx, atributos %08lx\n", n, h, GetFileAttributesW((raiz + L"\\" + n).c_str()));
}
static void estado(const wstring &p) { WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW(p.c_str(), &d); if (h == INVALID_HANDLE_VALUE) { wprintf(L"  estado: nao existe\n"); return; } FindClose(h); CF_PLACEHOLDER_STATE s = CfGetPlaceholderStateFromFindData(&d); wprintf(L"  estado de %ls: atributos %08lx, marcador=%d em dia=%d parcial=%d\n", PathFindFileNameW(p.c_str()), d.dwFileAttributes, !!(s & CF_PLACEHOLDER_STATE_PLACEHOLDER), !!(s & CF_PLACEHOLDER_STATE_IN_SYNC), !!(s & CF_PLACEHOLDER_STATE_PARTIALLY_ON_DISK)); }

int wmain(int, wchar_t **argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    OleInitialize(nullptr);
    if (argv[1] && wstring(argv[1]) == L"y") {          // o que o Explorador faz ao abrir a pasta de cima: o nome, o icone, a selecao e o conteudo de cada pasta
        IShellItem *pai = nullptr; IEnumShellItems *e = nullptr; SHCreateItemFromParsingName(argv[2], nullptr, IID_PPV_ARGS(&pai)); pai->BindToHandler(nullptr, BHID_EnumItems, IID_PPV_ARGS(&e));
        IShellItem *f; ULONG n; while (e && e->Next(1, &f, &n) == S_OK) {
            PWSTR c = nullptr; f->GetDisplayName(SIGDN_FILESYSPATH, &c); wprintf(L"  olhei %ls\n", PathFindFileNameW(c)); PWSTR d = nullptr; f->GetDisplayName(SIGDN_NORMALDISPLAY, &d); wprintf(L"    nome\n");
            SHFILEINFOW i = {}; SHGetFileInfoW(c, 0, &i, sizeof i, SHGFI_ICON | SHGFI_DISPLAYNAME | SHGFI_TYPENAME | SHGFI_ATTRIBUTES); wprintf(L"    icone\n");
            IShellItem2 *i2 = nullptr; f->QueryInterface(IID_PPV_ARGS(&i2)); IPropertyStore *ps = nullptr; if (i2) { i2->GetPropertyStore(GPS_BESTEFFORT, IID_PPV_ARGS(&ps)); if (ps) ps->Release(); i2->Release(); } wprintf(L"    propriedades\n");
            IShellItemImageFactory *g = nullptr; HBITMAP bm = nullptr; f->QueryInterface(IID_PPV_ARGS(&g)); if (g) { g->GetImage({96, 96}, SIIGBF_RESIZETOFIT, &bm); g->Release(); } wprintf(L"    miniatura\n"); }
        return 0; }
    if (argv[1] && wstring(argv[1]) == L"p") {          // outro programa grava o desktop.ini (o PIMDrive): "p pasta modo"
        wstring p = argv[2]; int modo = _wtoi(argv[3]); FILETIME antes; HANDLE x = CreateFileW(p.c_str(), FILE_READ_ATTRIBUTES, 7, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr); GetFileTime(x, nullptr, nullptr, &antes); CloseHandle(x);
        if (modo != 5) ini(p);
        if (modo == 1) { SHChangeNotify(SHCNE_UPDATEITEM, SHCNF_PATHW | SHCNF_FLUSH, p.c_str(), nullptr); SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_PATHW | SHCNF_FLUSH, p.c_str(), nullptr); }
        if (modo == 2) SHChangeNotify(SHCNE_ATTRIBUTES, SHCNF_PATHW | SHCNF_FLUSH, p.c_str(), nullptr);
        if (modo == 3) SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST | SHCNF_FLUSH, nullptr, nullptr);
        if (modo == 4) { SHFOLDERCUSTOMSETTINGS f = {}; f.dwSize = sizeof f; f.dwMask = FCSM_INFOTIP; wchar_t t[] = L"PIMDrive"; f.pszInfoTip = t; HRESULT h = SHGetSetFolderCustomSettings(&f, p.c_str(), FCS_FORCEWRITE); wprintf(L"    SHGetSet %08lx\n", h); WritePrivateProfileStringW(L".ShellClassInfo", L"DefaultDropEffect", L"1", (p + L"\\desktop.ini").c_str()); }
        if (modo == 6) { x = CreateFileW(p.c_str(), FILE_WRITE_ATTRIBUTES, 7, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr); SetFileTime(x, nullptr, nullptr, &antes); CloseHandle(x); }
        return 0; }
    if (argv[1] && wstring(argv[1]) == L"m") {          // v1.0.26: o que faz o Explorador ja aberto reparar no desktop.ini gravado por outro programa
        wchar_t casa[MAX_PATH]; ExpandEnvironmentStringsW(L"%USERPROFILE%\\labno", casa, MAX_PATH); wstring b = casa, r = b + L"\\raiz", fonte = b + L"\\fonte"; CreateDirectoryW(b.c_str(), nullptr); CreateDirectoryW(r.c_str(), nullptr); CreateDirectoryW(fonte.c_str(), nullptr); grava(fonte + L"\\u.txt", "x");
        const wstring no = L"::{5A5E1B7C-0000-4A2D-9F0A-3C6D1E2F4B5A}";
        auto alvo = [](const wstring &p) { IShellItem *i = nullptr; IDropTarget *t = nullptr; if (FAILED(SHCreateItemFromParsingName(p.c_str(), nullptr, IID_PPV_ARGS(&i)))) return t; IShellFolder *f = nullptr; if (SUCCEEDED(i->BindToHandler(nullptr, BHID_SFObject, IID_PPV_ARGS(&f)))) { f->CreateViewObject(GetDesktopWindow(), IID_IDropTarget, (void **)&t); f->Release(); } i->Release(); return t; };
        auto olha = [&](IDropTarget *t) -> const wchar_t * { if (!t) return L"sem alvo"; IDataObject *d = dados(fonte + L"\\u.txt"); DWORD e = 7; POINTL p{10, 10}; t->DragEnter(d, MK_LBUTTON, p, &e); t->DragLeave(); d->Release(); return nome(e); };
        auto filho = [&](const wstring &resto) { wstring cmd = wstring(L"\"") + argv[0] + L"\" " + resto; STARTUPINFOW si = {sizeof si}; PROCESS_INFORMATION pi; std::vector<wchar_t> l(cmd.begin(), cmd.end()); l.push_back(0); if (CreateProcessW(nullptr, l.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi)) { WaitForSingleObject(pi.hProcess, 60000); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); } };
        const wchar_t *modos[] = {L"so grava", L"UPDATEITEM+UPDATEDIR", L"ATTRIBUTES", L"ASSOCCHANGED", L"SHGetSetFolderCustomSettings", L"nada (sem ini)", L"grava e devolve a data"};
        for (int m = 0; m < 7; ++m) {
            wstring p = r + L"\\m" + std::to_wstring(m), q = no + L"\\m" + std::to_wstring(m); CreateDirectoryW(p.c_str(), nullptr); bomba(300);
            IDropTarget *aberta = alvo(p); wprintf(L"%ls: antes %ls", modos[m], olha(aberta));
            filho(L"p \"" + p + L"\" " + std::to_wstring(m));
            wprintf(L" | logo depois, mesma janela %ls, janela nova %ls", olha(aberta), olha(alvo(p)));
            bomba(3000); wprintf(L" | 3 s: mesma %ls, nova %ls, pelo no %ls", olha(aberta), olha(alvo(p)), olha(alvo(q)));
            bomba(12000); wprintf(L" | 15 s: mesma %ls, nova %ls\n", olha(aberta), olha(alvo(p)));
            filho(L"x \"" + p + L"\" \"" + fonte + L"\\u.txt\"");
        }
        wprintf(L"== a raiz\n"); IDropTarget *aberta = alvo(r), *abertaNo = alvo(no); wprintf(L"antes: caminho %ls, no %ls\n", olha(aberta), olha(abertaNo));
        filho(L"p \"" + r + L"\" 0"); bomba(3000); wprintf(L"so grava: caminho %ls/%ls, no %ls/%ls\n", olha(aberta), olha(alvo(r)), olha(abertaNo), olha(alvo(no)));
        filho(L"x \"" + r + L"\" \"" + fonte + L"\\u.txt\""); filho(L"x " + no + L" \"" + fonte + L"\\u.txt\"");
        for (int m : {1, 2, 3, 4}) { filho(L"p \"" + r + L"\" " + std::to_wstring(m)); bomba(3000); wprintf(L"%ls: caminho %ls/%ls, no %ls/%ls\n", modos[m], olha(aberta), olha(alvo(r)), olha(abertaNo), olha(alvo(no))); }
        return 0; }
    if (argv[1] && wstring(argv[1]) == L"c") {          // "c pasta": a chamada documentada, numa pasta qualquer
        SHFOLDERCUSTOMSETTINGS f = {}; f.dwSize = sizeof f; f.dwMask = FCSM_INFOTIP; wchar_t t[] = L"PIMDrive"; f.pszInfoTip = t; wprintf(L"    SHGetSet %08lx\n", SHGetSetFolderCustomSettings(&f, argv[2], FCS_FORCEWRITE)); return 0; }
    if (argv[1] && wstring(argv[1]) == L"g") {
        wchar_t casa[MAX_PATH]; ExpandEnvironmentStringsW(L"%USERPROFILE%\\labno", casa, MAX_PATH); wstring b = casa, r = b + L"\\raiz", fonte = b + L"\\fonte", outra = b + L"\\outra"; for (auto &d : {b, r, r + L"\\a", r + L"\\b", r + L"\\d", fonte, outra}) CreateDirectoryW(d.c_str(), nullptr); grava(fonte + L"\\u.txt", "x");
        const wstring no = L"::{5A5E1B7C-0000-4A2D-9F0A-3C6D1E2F4B5A}";
        auto alvo = [](const wstring &p) { IShellItem *i = nullptr; IDropTarget *t = nullptr; if (FAILED(SHCreateItemFromParsingName(p.c_str(), nullptr, IID_PPV_ARGS(&i)))) return t; IShellFolder *f = nullptr; if (SUCCEEDED(i->BindToHandler(nullptr, BHID_SFObject, IID_PPV_ARGS(&f)))) { f->CreateViewObject(GetDesktopWindow(), IID_IDropTarget, (void **)&t); f->Release(); } i->Release(); return t; };
        auto icone = [](const wstring &p) { IShellItem *i = nullptr; IDropTarget *t = nullptr; if (FAILED(SHCreateItemFromParsingName(p.c_str(), nullptr, IID_PPV_ARGS(&i)))) return t; i->BindToHandler(nullptr, BHID_SFUIObject, IID_PPV_ARGS(&t)); i->Release(); return t; };
        auto olha = [&](IDropTarget *t, bool solta = true) -> const wchar_t * { if (!t) return L"sem alvo"; IDataObject *d = dados(fonte + L"\\u.txt"); DWORD e = 7; POINTL p{10, 10}; t->DragEnter(d, MK_LBUTTON, p, &e); t->DragLeave(); d->Release(); if (solta) t->Release(); return nome(e); };
        auto filho = [&](const wstring &resto) { wstring cmd = wstring(L"\"") + argv[0] + L"\" " + resto; STARTUPINFOW si = {sizeof si}; PROCESS_INFORMATION pi; std::vector<wchar_t> l(cmd.begin(), cmd.end()); l.push_back(0); if (CreateProcessW(nullptr, l.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi)) { WaitForSingleObject(pi.hProcess, 60000); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); } };
        auto tudo = [&](const wchar_t *q) { wprintf(L"%ls: a %ls/%ls | b %ls/%ls | raiz %ls/%ls | no %ls/%ls | a pelo no %ls/%ls\n", q, olha(alvo(r + L"\\a")), olha(icone(r + L"\\a")), olha(alvo(r + L"\\b")), olha(icone(r + L"\\b")), olha(alvo(r)), olha(icone(r)), olha(alvo(no)), olha(icone(no)), olha(alvo(no + L"\\a")), olha(icone(no + L"\\a"))); };
        tudo(L"antes (janela/icone)");
        filho(L"p \"" + r + L"\\a\" 0"); filho(L"p \"" + r + L"\\b\" 6"); filho(L"p \"" + r + L"\" 0"); bomba(1000); tudo(L"os ini gravados");
        filho(L"c \"" + outra + L"\""); tudo(L"a chamada em outra pasta, na hora"); bomba(3000); tudo(L"a chamada em outra pasta, 3 s");
        IShellItem *preso = nullptr; SHCreateItemFromParsingName(no.c_str(), nullptr, IID_PPV_ARGS(&preso)); IDropTarget *aberta = alvo(r + L"\\d"); wprintf(L"d antes %ls\n", olha(aberta, false));
        filho(L"p \"" + r + L"\\d\" 0"); filho(L"c \"" + outra + L"\""); bomba(1000); wprintf(L"d com a janela ainda aberta: ela %ls, outra janela %ls, icone %ls\n", olha(aberta, false), olha(alvo(r + L"\\d")), olha(icone(r + L"\\d")));
        tudo(L"no fim");
        PIDLIST_ABSOLUTE l = nullptr; SHParseDisplayName(no.c_str(), nullptr, &l, 0, nullptr);
        auto so = [&](const wchar_t *q) { bomba(1500); wprintf(L"%ls: no %ls/%ls\n", q, olha(alvo(no)), olha(icone(no))); };
        SHChangeNotify(SHCNE_UPDATEITEM, SHCNF_IDLIST | SHCNF_FLUSH, l, nullptr); SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_IDLIST | SHCNF_FLUSH, l, nullptr); so(L"UPDATEITEM+UPDATEDIR no no");
        SHChangeNotify(SHCNE_ATTRIBUTES, SHCNF_IDLIST | SHCNF_FLUSH, l, nullptr); so(L"ATTRIBUTES no no");
        SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST | SHCNF_FLUSH, nullptr, nullptr); so(L"ASSOCCHANGED");
        SHChangeNotify(SHCNE_RMDIR, SHCNF_IDLIST | SHCNF_FLUSH, l, nullptr); so(L"RMDIR"); SHChangeNotify(SHCNE_MKDIR, SHCNF_IDLIST | SHCNF_FLUSH, l, nullptr); so(L"MKDIR");
        const wchar_t *ns = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Desktop\\NameSpace\\{5A5E1B7C-0000-4A2D-9F0A-3C6D1E2F4B5A}"; RegDeleteKeyW(HKEY_CURRENT_USER, ns); SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST | SHCNF_FLUSH, nullptr, nullptr); so(L"saiu da lateral"); HKEY k; RegCreateKeyW(HKEY_CURRENT_USER, ns, &k); RegCloseKey(k); SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST | SHCNF_FLUSH, nullptr, nullptr); so(L"voltou para a lateral");
        filho(L"c \"" + r + L"\""); so(L"a chamada na raiz"); filho(L"c " + no); so(L"a chamada no no"); preso->Release(); so(L"o item solto");
        CoFreeUnusedLibraries(); so(L"bibliotecas soltas"); { IDropTarget *t = nullptr; std::thread([&] { OleInitialize(nullptr); wprintf(L"em outra linha (uma janela nova do Explorador): no %ls\n", olha(alvo(no))); OleUninitialize(); }).join(); }
        return 0; }
    if (argv[1] && wstring(argv[1]) == L"ouvir") {          // "ouvir segundos": os avisos do Explorador, de outro programa
        static std::vector<std::pair<wstring, wstring>> achados; static int outros = 0; static long ultimo = 0;
        WNDCLASSW wc = {}; wc.lpszClassName = L"LabOuvir"; wc.hInstance = GetModuleHandleW(nullptr); wc.lpfnWndProc = [](HWND h, UINT m, WPARAM w, LPARAM l) -> LRESULT { if (m != WM_APP) return DefWindowProcW(h, m, w, l);
            PIDLIST_ABSOLUTE *ids = nullptr; LONG e = 0; HANDLE k = SHChangeNotification_Lock((HANDLE)w, (DWORD)l, &ids, &e); if (!k) return 0; wchar_t a[1024] = L"?", b[1024] = L"?"; if (ids && ids[0]) SHGetPathFromIDListEx(ids[0], a, 1024, GPFIDL_DEFAULT); if (ids && ids[1]) SHGetPathFromIDListEx(ids[1], b, 1024, GPFIDL_DEFAULT);
            if (e & (SHCNE_RENAMEITEM | SHCNE_RENAMEFOLDER)) { achados.emplace_back(a, b); if (achados.size() < 8) wprintf(L"    <%ls %ls -> %ls>\n", e & SHCNE_RENAMEFOLDER ? L"PASTA" : L"ARQUIVO", a, b); } else { ++outros; if (outros < 12) wprintf(L"    <outro %08lx %ls | %ls>\n", e, a, b); } SHChangeNotification_Unlock(k); return 0; };
        RegisterClassW(&wc); HWND h = CreateWindowW(L"LabOuvir", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, wc.hInstance, nullptr);
        PIDLIST_ABSOLUTE d = nullptr; SHGetSpecialFolderLocation(nullptr, CSIDL_DESKTOP, &d); SHChangeNotifyEntry en = {d, TRUE}; ULONG id = SHChangeNotifyRegister(h, SHCNRF_ShellLevel | SHCNRF_NewDelivery, argv[3] ? SHCNE_ALLEVENTS : SHCNE_RENAMEITEM | SHCNE_RENAMEFOLDER | SHCNE_UPDATEDIR, WM_APP, 1, &en);
        wprintf(L"  ouvindo %lu\n", id); HANDLE pronto = CreateEventW(nullptr, TRUE, FALSE, L"LabPronto"); SetEvent(pronto); bomba(_wtoi(argv[2]) * 1000);
        wprintf(L"  ouvi %zu movidos, %d outros\n", achados.size(), outros); SHChangeNotifyDeregister(id); return 0; }
    if (argv[1] && wstring(argv[1]) == L"usn") {          // "usn arquivo": de onde ele veio, pelo diario do disco, sem ser administrador
        HANDLE f = CreateFileW(argv[2], FILE_READ_ATTRIBUTES, 7, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr); BY_HANDLE_FILE_INFORMATION i = {}; GetFileInformationByHandle(f, &i); DWORDLONG frn = (DWORDLONG)i.nFileIndexHigh << 32 | i.nFileIndexLow;
        BYTE bf[1024]; DWORD n = 0; BOOL k = DeviceIoControl(f, FSCTL_READ_FILE_USN_DATA, nullptr, 0, bf, sizeof bf, &n, nullptr); USN u = k ? ((USN_RECORD_V2 *)bf)->Usn : 0; wprintf(L"  usn do arquivo %d %lld (%lu)\n", k, u, k ? 0 : GetLastError()); CloseHandle(f);
        wchar_t vol[] = L"\\\\.\\C:"; vol[4] = argv[2][0]; HANDLE v = CreateFileW(vol, FILE_TRAVERSE, 7, nullptr, OPEN_EXISTING, 0, nullptr); if (v == INVALID_HANDLE_VALUE) { wprintf(L"  volume %lu\n", GetLastError()); return 0; }
        USN_JOURNAL_DATA_V0 j = {}; k = DeviceIoControl(v, FSCTL_QUERY_USN_JOURNAL, nullptr, 0, &j, sizeof j, &n, nullptr); wprintf(L"  diario %d (%lu) id %llx proximo %lld\n", k, k ? 0 : GetLastError(), j.UsnJournalID, j.NextUsn);
        READ_USN_JOURNAL_DATA_V0 r = {}; r.StartUsn = u > 200000 ? u - 200000 : 0; if (r.StartUsn < j.FirstUsn) r.StartUsn = j.FirstUsn; r.StartUsn = r.StartUsn & ~7; r.ReasonMask = 0xffffffff; r.UsnJournalID = j.UsnJournalID; std::vector<BYTE> z(1 << 20);
        k = DeviceIoControl(v, FSCTL_READ_UNPRIVILEGED_USN_JOURNAL, &r, sizeof r, z.data(), (DWORD)z.size(), &n, nullptr); wprintf(L"  lendo %d (%lu) %lu bytes\n", k, k ? 0 : GetLastError(), n);
        int q = 0; for (DWORD o = sizeof(USN); k && o < n;) { auto *x = (USN_RECORD_V2 *)(z.data() + o); if (!x->RecordLength) break; ++q; if (x->FileReferenceNumber == frn && (x->Reason & (USN_REASON_RENAME_OLD_NAME | USN_REASON_RENAME_NEW_NAME))) { FILE_ID_DESCRIPTOR d = {sizeof d}; d.FileId.QuadPart = x->ParentFileReferenceNumber; HANDLE pp = OpenFileById(v, &d, FILE_READ_ATTRIBUTES, 7, nullptr, FILE_FLAG_BACKUP_SEMANTICS); wchar_t c[1024] = L"?"; if (pp != INVALID_HANDLE_VALUE) { GetFinalPathNameByHandleW(pp, c, 1024, 0); CloseHandle(pp); } wprintf(L"    <%ls: %ls \\ %.*ls>\n", x->Reason & USN_REASON_RENAME_OLD_NAME ? L"ERA" : L"FICOU", c, x->FileNameLength / 2, (wchar_t *)((BYTE *)x + x->FileNameOffset)); } o += x->RecordLength; }
        wprintf(L"  %d registros\n", q); return 0; }
    if (argv[1] && wstring(argv[1]) == L"s") {          // soltar 1, 60 e uma pasta, com outro programa ouvindo
        wchar_t casa[MAX_PATH]; ExpandEnvironmentStringsW(L"%USERPROFILE%\\labso", casa, MAX_PATH); wstring b = casa, fonte = b + L"\\fonte", para = b + L"\\drive"; for (auto &d : {b, fonte, para, fonte + L"\\pasta", fonte + L"\\pasta\\sub", fonte + L"\\muitos"}) CreateDirectoryW(d.c_str(), nullptr);
        grava(fonte + L"\\um.txt", "x"); grava(fonte + L"\\shift.txt", "x"); grava(fonte + L"\\pasta\\1.txt", "x"); for (int k = 0; k < 60; ++k) grava(fonte + L"\\muitos\\m" + std::to_wstring(k) + L".txt", "x");
        wstring cmd = wstring(L"\"") + argv[0] + L"\" ouvir 14" + (argv[2] ? L" tudo" : L""); STARTUPINFOW si = {sizeof si}; PROCESS_INFORMATION pi; std::vector<wchar_t> l(cmd.begin(), cmd.end()); l.push_back(0); HANDLE pronto = CreateEventW(nullptr, TRUE, FALSE, L"LabPronto"); ResetEvent(pronto); CreateProcessW(nullptr, l.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi); WaitForSingleObject(pronto, 10000);
        ver(L"um", para, fonte + L"\\um.txt", true); ver(L"uma pasta", para, fonte + L"\\pasta", true);
        // 60 de uma vez
        IShellItem *pasta = nullptr; SHCreateItemFromParsingName((fonte + L"\\muitos").c_str(), nullptr, IID_PPV_ARGS(&pasta)); IEnumShellItems *en = nullptr; pasta->BindToHandler(nullptr, BHID_EnumItems, IID_PPV_ARGS(&en)); std::vector<PIDLIST_ABSOLUTE> ids; IShellItem *x; ULONG n; while (en->Next(1, &x, &n) == S_OK) { PIDLIST_ABSOLUTE z = nullptr; SHGetIDListFromObject(x, &z); ids.push_back(z); x->Release(); }
        IShellItemArray *ar = nullptr; SHCreateShellItemArrayFromIDLists((UINT)ids.size(), (PCIDLIST_ABSOLUTE_ARRAY)ids.data(), &ar); IDataObject *d = nullptr; ar->BindToHandler(nullptr, BHID_DataObject, IID_PPV_ARGS(&d));
        IShellItem *i = nullptr; SHCreateItemFromParsingName(para.c_str(), nullptr, IID_PPV_ARGS(&i)); IShellFolder *f = nullptr; i->BindToHandler(nullptr, BHID_SFObject, IID_PPV_ARGS(&f)); IDropTarget *t = nullptr; f->CreateViewObject(GetDesktopWindow(), IID_IDropTarget, (void **)&t); DWORD e = 7; POINTL p{10, 10}; t->DragEnter(d, MK_LBUTTON, p, &e); e = 7; HRESULT h = t->Drop(d, 0, p, &e); bomba(3000); wprintf(L"%zu de uma vez: hr %08lx\n", ids.size(), h);
        WaitForSingleObject(pi.hProcess, 30000);
        STARTUPINFOW s2 = {sizeof s2}; wstring c2 = wstring(L"\"") + argv[0] + L"\" usn \"" + para + L"\\um.txt\""; std::vector<wchar_t> l2(c2.begin(), c2.end()); l2.push_back(0); if (CreateProcessW(nullptr, l2.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &s2, &pi)) WaitForSingleObject(pi.hProcess, 30000);
        return 0; }
    if (argv[1] && wstring(argv[1]) == L"j") {          // "j pasta": o diario do disco, lido de onde estava antes, sem ser administrador
        wstring b = argv[2], fonte = b + L"\\fonte", para = b + L"\\drive"; for (auto &d : {b, fonte, para, para + L"\\dentro", fonte + L"\\pasta", fonte + L"\\pasta\\sub"}) CreateDirectoryW(d.c_str(), nullptr);
        for (int k = 0; k < 200; ++k) grava(fonte + L"\\m" + std::to_wstring(k) + L".txt", "x"); grava(fonte + L"\\pasta\\1.txt", "x"); grava(fonte + L"\\temporario.tmp", "x");
        wchar_t vol[] = L"\\\\.\\C:"; vol[4] = b[0]; HANDLE v = CreateFileW(vol, FILE_TRAVERSE, 7, nullptr, OPEN_EXISTING, 0, nullptr); wprintf(L"  volume %d (%lu)\n", v != INVALID_HANDLE_VALUE, GetLastError()); DWORD n = 0;
        USN_JOURNAL_DATA_V0 j = {}; BOOL k = DeviceIoControl(v, FSCTL_QUERY_USN_JOURNAL, nullptr, 0, &j, sizeof j, &n, nullptr); wprintf(L"  diario %d (%lu) tamanho %lld\n", k, k ? 0 : GetLastError(), j.MaximumSize);
        for (int m = 0; m < 200; ++m) { auto z = L"\\m" + std::to_wstring(m) + L".txt"; MoveFileExW((fonte + z).c_str(), (para + z).c_str(), 0); } MoveFileExW((fonte + L"\\pasta").c_str(), (para + L"\\dentro\\pasta").c_str(), 0); MoveFileExW((fonte + L"\\temporario.tmp").c_str(), (para + L"\\Peticao.docx").c_str(), 0); MoveFileExW((para + L"\\m0.txt").c_str(), (para + L"\\dentro\\m0.txt").c_str(), 0);
        std::vector<BYTE> z(1 << 16); USN de = j.NextUsn; int q = 0, pares = 0, pedidos2 = 0; DWORD t0 = GetTickCount(); std::vector<std::pair<DWORDLONG, wstring>> velhos;
        auto pai = [&](DWORDLONG id) { FILE_ID_DESCRIPTOR d = {sizeof d}; d.FileId.QuadPart = id; HANDLE h = OpenFileById(v, &d, FILE_READ_ATTRIBUTES, 7, nullptr, FILE_FLAG_BACKUP_SEMANTICS); wchar_t c[1024] = L"?"; if (h != INVALID_HANDLE_VALUE) { GetFinalPathNameByHandleW(h, c, 1024, 0); CloseHandle(h); } else swprintf(c, 1024, L"? %lu", GetLastError()); return wstring(c); };
        for (;;) { READ_USN_JOURNAL_DATA_V0 r = {}; r.StartUsn = de; r.ReasonMask = USN_REASON_RENAME_OLD_NAME | USN_REASON_RENAME_NEW_NAME; r.UsnJournalID = j.UsnJournalID; ++pedidos2; k = DeviceIoControl(v, FSCTL_READ_UNPRIVILEGED_USN_JOURNAL, &r, sizeof r, z.data(), (DWORD)z.size(), &n, nullptr); if (!k) { wprintf(L"  lendo falhou %lu\n", GetLastError()); break; }
            for (DWORD o = sizeof(USN); o < n;) { auto *x = (USN_RECORD_V2 *)(z.data() + o); if (!x->RecordLength) break; ++q; wstring nm((wchar_t *)((BYTE *)x + x->FileNameOffset), x->FileNameLength / 2); if (q < 7 || nm == L"pasta" || nm.find(L"Peti") == 0 || nm.find(L"temp") == 0 || nm == L"m0.txt") wprintf(L"    %ls %ls\\%ls v%d razao %08lx\n", x->Reason & USN_REASON_RENAME_OLD_NAME ? L"ERA  " : L"FICOU", pai(x->ParentFileReferenceNumber).c_str(), nm.c_str(), x->MajorVersion, x->Reason); if (x->Reason & USN_REASON_RENAME_NEW_NAME && !(x->Reason & USN_REASON_CLOSE)) ++pares; o += x->RecordLength; }
            USN prox = *(USN *)z.data(); if (prox == de || n <= sizeof(USN)) break; de = prox; }
        wprintf(L"  %d registros, %d movidos, %d leituras, %lu ms\n", q, pares, pedidos2, GetTickCount() - t0); return 0; }
    if (argv[1] && (wstring(argv[1]) == L"-Embedding" || wstring(argv[1]) == L"/Embedding")) {          // o servidor do CopyHook
        static HANDLE fim = CreateEventW(nullptr, TRUE, FALSE, nullptr); static wchar_t casa2[MAX_PATH]; ExpandEnvironmentStringsW(L"%USERPROFILE%\\labho", casa2, MAX_PATH);
        static auto diz = [](const wstring &t) { HANDLE f = CreateFileW((wstring(casa2) + L"\\hook.txt").c_str(), FILE_APPEND_DATA, 7, nullptr, OPEN_ALWAYS, 0, nullptr); auto u = t + L"\r\n"; int n = WideCharToMultiByte(CP_UTF8, 0, u.c_str(), (int)u.size(), nullptr, 0, nullptr, nullptr); std::string z(n, 0); WideCharToMultiByte(CP_UTF8, 0, u.c_str(), (int)u.size(), z.data(), n, nullptr, nullptr); DWORD w; WriteFile(f, z.data(), n, &w, nullptr); CloseHandle(f); };
        struct Hook : IStorageProviderCopyHook { LONG n = 1; STDMETHODIMP QueryInterface(REFIID i, void **p) override { if (i == __uuidof(IUnknown) || i == __uuidof(IStorageProviderCopyHook)) { *p = static_cast<IStorageProviderCopyHook *>(this); AddRef(); return S_OK; } LPOLESTR z; StringFromIID(i, &z); diz(wstring(L"  QI ") + z); *p = nullptr; return E_NOINTERFACE; } STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&n); } STDMETHODIMP_(ULONG) Release() override { LONG k = InterlockedDecrement(&n); if (!k) delete this; return k; }
            STDMETHODIMP CopyCallback(HWND h, UINT op, UINT fl, LPCWSTR de, DWORD da, LPCWSTR para, DWORD pa, UINT *r) override { *r = PathFileExistsW((wstring(casa2) + L"\\converter").c_str()) && op == FO_MOVE && de && !wcsstr(de, L"\\nuvem") ? IDNO : IDYES; diz(L"  HOOK op " + std::to_wstring(op) + L" flags " + std::to_wstring(fl) + L" de " + (de ? de : L"-") + L" (" + std::to_wstring(da) + L") para " + (para ? para : L"-") + L" (" + std::to_wstring(pa) + L") janela " + std::to_wstring(h != nullptr) + L" -> " + std::to_wstring(*r)); return S_OK; } };
        struct Fab : IClassFactory { STDMETHODIMP QueryInterface(REFIID i, void **p) override { if (i == __uuidof(IUnknown) || i == __uuidof(IClassFactory)) { *p = static_cast<IClassFactory *>(this); return S_OK; } *p = nullptr; return E_NOINTERFACE; } STDMETHODIMP_(ULONG) AddRef() override { return 2; } STDMETHODIMP_(ULONG) Release() override { return 1; } STDMETHODIMP CreateInstance(IUnknown *, REFIID i, void **p) override { diz(L"  criado"); auto *x = new Hook; HRESULT h = x->QueryInterface(i, p); x->Release(); return h; } STDMETHODIMP LockServer(BOOL) override { return S_OK; } };
        CLSID c; CLSIDFromString(L"{5A5E1B7C-0001-4A2D-9F0A-3C6D1E2F4B5A}", &c); static Fab fab; DWORD k = 0; HRESULT h = CoRegisterClassObject(c, &fab, CLSCTX_LOCAL_SERVER, REGCLS_MULTIPLEUSE, &k); diz(L"  servidor " + std::to_wstring(h)); bomba(90000); return 0; }
    if (argv[1] && wstring(argv[1]) == L"h") {
        wchar_t casa[MAX_PATH]; ExpandEnvironmentStringsW(L"%USERPROFILE%\\labho", casa, MAX_PATH); wstring b = casa, fonte = b + L"\\fonte"; raiz = b + L"\\nuvem"; wstring no = argv[2] ? argv[2] : L"";
        for (auto &d : {b, fonte, raiz, raiz + L"\\Processos", raiz + L"\\Outra", fonte + L"\\pasta", fonte + L"\\pasta2"}) CreateDirectoryW(d.c_str(), nullptr); for (int k = 0; k < 12; ++k) grava(fonte + L"\\c" + std::to_wstring(k) + L".txt", "abc"); grava(fonte + L"\\pasta\\1.txt", "abc"); grava(fonte + L"\\pasta2\\1.txt", "abc"); grava(raiz + L"\\dentro.txt", "abc"); grava(raiz + L"\\dentro2.txt", "abc");
        CF_SYNC_REGISTRATION r = {}; r.StructSize = sizeof r; r.ProviderName = L"Lab"; r.ProviderVersion = L"1"; static const GUID g = {0x1b2c3d4e, 1, 2, {3, 4, 5, 6, 7, 8, 9, 11}}; r.ProviderId = g; wstring sid = argv[3] ? argv[3] : L"Lab!x!y"; r.SyncRootIdentity = sid.c_str(); r.SyncRootIdentityLength = (DWORD)(sid.size() + 1) * 2;
        CF_SYNC_POLICIES sp = {}; sp.StructSize = sizeof sp; sp.Hydration.Primary = CF_HYDRATION_POLICY_FULL; sp.Population.Primary = CF_POPULATION_POLICY_ALWAYS_FULL; sp.InSync = CF_INSYNC_POLICY_PRESERVE_INSYNC_FOR_SYNC_ENGINE; sp.HardLink = CF_HARDLINK_POLICY_NONE; wprintf(L"registro %08lx\n", CfRegisterSyncRoot(raiz.c_str(), &r, &sp, CF_REGISTER_FLAG_NONE)); CF_CALLBACK_REGISTRATION cb[] = {CF_CALLBACK_REGISTRATION_END}; CF_CONNECTION_KEY ck; wprintf(L"ligacao %08lx\n", CfConnectSyncRoot(raiz.c_str(), cb, nullptr, CF_CONNECT_FLAG_NONE, &ck));
        auto olha = [&] { bomba(1500); HANDLE f = CreateFileW((b + L"\\hook.txt").c_str(), GENERIC_READ, 7, nullptr, OPEN_EXISTING, 0, nullptr); if (f == INVALID_HANDLE_VALUE) { wprintf(L"  (nada do hook)\n"); return; } char z[20000]; DWORD n = 0; ReadFile(f, z, sizeof z, &n, nullptr); CloseHandle(f); DeleteFileW((b + L"\\hook.txt").c_str()); wchar_t w[20000]; int m = MultiByteToWideChar(CP_UTF8, 0, z, n, w, 20000); wprintf(L"%.*ls", m, w); };
        auto tudo = [&](int k) { auto c = [&](int q) { return fonte + L"\\c" + std::to_wstring(q + k * 6) + L".txt"; };
            wprintf(L"-- arquivo para a raiz\n"); ver(L"raiz", raiz, c(0), true); olha(); wprintf(L"-- arquivo para uma pasta\n"); ver(L"Processos", raiz + L"\\Processos", c(1), true); olha(); wprintf(L"-- pasta para dentro\n"); ver(L"Processos", raiz + L"\\Processos", fonte + (k ? L"\\pasta2" : L"\\pasta"), true); olha();
            if (!no.empty()) { wprintf(L"-- arquivo pela lateral\n"); ver(L"no", no, c(2), true); olha(); } wprintf(L"-- de dentro para outra pasta de dentro\n"); ver(L"Outra", raiz + L"\\Outra", raiz + (k ? L"\\dentro2.txt" : L"\\dentro.txt"), true); olha(); wprintf(L"-- de dentro para fora\n"); ver(L"fonte", fonte, raiz + L"\\Outra" + (k ? L"\\dentro2.txt" : L"\\dentro.txt"), true); olha(); };
        wprintf(L"== so olhando\n"); tudo(0); grava(b + L"\\converter", "x"); wprintf(L"== o hook diz nao ao mover de fora\n"); tudo(1);
        CfDisconnectSyncRoot(ck); CfUnregisterSyncRoot(raiz.c_str()); return 0; }
    if (argv[1] && wstring(argv[1]) == L"mv") { BOOL k = MoveFileExW(argv[2], argv[3], 0); wprintf(L"    moveu %d (%lu)\n", k, k ? 0 : GetLastError()); return 0; }
    if (argv[1] && wstring(argv[1]) == L"r") {          // o aviso da nuvem quando algo de fora entra
        wchar_t casa[MAX_PATH]; ExpandEnvironmentStringsW(L"%USERPROFILE%\\labav", casa, MAX_PATH); wstring b = casa, fonte = b + L"\\fonte"; raiz = b + L"\\nuvem";
        for (auto &d : {b, fonte, raiz, raiz + L"\\Processos", raiz + L"\\Processos\\Ana", fonte + L"\\pasta", fonte + L"\\pasta\\sub"}) CreateDirectoryW(d.c_str(), nullptr);
        for (int k = 0; k < 12; ++k) grava(fonte + L"\\c" + std::to_wstring(k) + L".txt", "abc"); grava(fonte + L"\\pasta\\1.txt", "abc"); grava(fonte + L"\\pasta\\sub\\2.txt", "abc"); grava(raiz + L"\\dentro.txt", "abc");
        CF_SYNC_REGISTRATION r = {}; r.StructSize = sizeof r; r.ProviderName = L"Lab"; r.ProviderVersion = L"1"; static const GUID g = {0x1b2c3d4e, 1, 2, {3, 4, 5, 6, 7, 8, 9, 11}}; r.ProviderId = g;
        CF_SYNC_POLICIES sp = {}; sp.StructSize = sizeof sp; sp.Hydration.Primary = CF_HYDRATION_POLICY_FULL; sp.Population.Primary = CF_POPULATION_POLICY_ALWAYS_FULL; sp.InSync = CF_INSYNC_POLICY_PRESERVE_INSYNC_FOR_SYNC_ENGINE; sp.HardLink = CF_HARDLINK_POLICY_NONE;
        wprintf(L"registro %08lx\n", CfRegisterSyncRoot(raiz.c_str(), &r, &sp, CF_REGISTER_FLAG_NONE));
        CF_CALLBACK_REGISTRATION c[] = {
            {CF_CALLBACK_TYPE_NOTIFY_RENAME, [](const CF_CALLBACK_INFO *i, const CF_CALLBACK_PARAMETERS *p) {
                wprintf(L"    <ANTES %ls -> %ls flags %x por %ls; o de origem existe=%d>\n", i->NormalizedPath, p->Rename.TargetPath, p->Rename.Flags, i->ProcessInfo ? i->ProcessInfo->ImagePath : L"?", PathFileExistsW((wstring(i->VolumeDosName ? i->VolumeDosName : L"") + i->NormalizedPath).c_str()));
                CF_OPERATION_INFO o = {}; o.StructSize = sizeof o; o.Type = CF_OPERATION_TYPE_ACK_RENAME; o.ConnectionKey = i->ConnectionKey; o.TransferKey = i->TransferKey; o.RequestKey = i->RequestKey; CF_OPERATION_PARAMETERS q = {}; q.ParamSize = CF_SIZE_OF_OP_PARAM(AckRename); q.AckRename.CompletionStatus = 0; HRESULT h = CfExecute(&o, &q); if (FAILED(h)) wprintf(L"    <resposta %08lx>\n", h); }},
            {CF_CALLBACK_TYPE_NOTIFY_RENAME_COMPLETION, [](const CF_CALLBACK_INFO *i, const CF_CALLBACK_PARAMETERS *p) { wprintf(L"    <DEPOIS %ls veio de %ls flags %x por %ls>\n", i->NormalizedPath, p->RenameCompletion.SourcePath, p->RenameCompletion.Flags, i->ProcessInfo ? i->ProcessInfo->ImagePath : L"?"); }},
            CF_CALLBACK_REGISTRATION_END};
        CF_CONNECTION_KEY ck; wprintf(L"ligacao %08lx\n", CfConnectSyncRoot(raiz.c_str(), c, nullptr, CF_CONNECT_FLAG_REQUIRE_PROCESS_INFO | CF_CONNECT_FLAG_REQUIRE_FULL_FILE_PATH, &ck));
        auto conv = [&](const wstring &p) { HANDLE h = CreateFileW(p.c_str(), GENERIC_READ | GENERIC_WRITE, 7, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr); wprintf(L"  marcador %ls %08lx\n", PathFindFileNameW(p.c_str()), CfConvertToPlaceholder(h, L"x", 4, CF_CONVERT_FLAG_MARK_IN_SYNC, nullptr, nullptr)); CloseHandle(h); };
        auto filho = [&](const wstring &resto) { wstring cmd = wstring(L"\"") + argv[0] + L"\" " + resto; STARTUPINFOW si = {sizeof si}; PROCESS_INFORMATION pi; std::vector<wchar_t> l(cmd.begin(), cmd.end()); l.push_back(0); if (CreateProcessW(nullptr, l.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi)) { WaitForSingleObject(pi.hProcess, 60000); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); } };
        auto mv = [&](const wchar_t *q, const wstring &de, const wstring &para) { wprintf(L"%ls\n", q); filho(L"mv \"" + de + L"\" \"" + para + L"\""); Sleep(700); };
        mv(L"1 de fora para a raiz, pasta comum", fonte + L"\\c0.txt", raiz + L"\\c0.txt"); mv(L"2 de fora para uma pasta comum dentro", fonte + L"\\c1.txt", raiz + L"\\Processos\\Ana\\c1.txt");
        conv(raiz + L"\\Processos"); conv(raiz + L"\\Processos\\Ana");
        mv(L"3 de fora para uma pasta marcador", fonte + L"\\c2.txt", raiz + L"\\Processos\\Ana\\c2.txt"); mv(L"4 uma pasta de fora", fonte + L"\\pasta", raiz + L"\\Processos\\Ana\\pasta");
        mv(L"5 de dentro para dentro, comum", raiz + L"\\dentro.txt", raiz + L"\\Processos\\dentro.txt"); conv(raiz + L"\\Processos\\dentro.txt"); mv(L"6 de dentro para dentro, marcador", raiz + L"\\Processos\\dentro.txt", raiz + L"\\dentro.txt"); mv(L"7 de dentro para fora, marcador", raiz + L"\\dentro.txt", fonte + L"\\dentro.txt"); mv(L"8 de fora, o que ja foi marcador", fonte + L"\\dentro.txt", raiz + L"\\dentro.txt");
        wprintf(L"9 o Explorador soltando\n"); ver(L"raiz", raiz, fonte + L"\\c3.txt", true); ver(L"Ana", raiz + L"\\Processos\\Ana", fonte + L"\\c4.txt", true); ver(L"Ana, pasta", raiz + L"\\Processos\\Ana", fonte, false);
        CfDisconnectSyncRoot(ck); CfUnregisterSyncRoot(raiz.c_str()); return 0; }
    if (argv[1]) { ver(PathFindFileNameW(argv[2]), argv[2], argv[3], false); return 0; }
    wchar_t casa[MAX_PATH]; ExpandEnvironmentStringsW(L"%USERPROFILE%\\lab", casa, MAX_PATH); wstring b = casa; CreateDirectoryW(b.c_str(), nullptr);
    for (auto n : {L"fonte", L"comum", L"cini", L"sematributo", L"leitura", L"cini\\dentro"}) CreateDirectoryW((b + L"\\" + n).c_str(), nullptr);
    for (int k = 0; k < 8; ++k) grava(b + L"\\fonte\\a" + std::to_wstring(k) + L".txt", "x");
    CreateDirectoryW((b + L"\\fonte\\pasta").c_str(), nullptr); grava(b + L"\\fonte\\pasta\\d.txt", "x");
    ini(b + L"\\cini"); ini(b + L"\\sematributo", false); ini(b + L"\\leitura", false); SetFileAttributesW((b + L"\\leitura").c_str(), FILE_ATTRIBUTE_READONLY);
    wprintf(L"== pastas comuns\n");
    ver(L"comum", b + L"\\comum", b + L"\\fonte\\a0.txt", true);
    ver(L"com Desktop.ini", b + L"\\cini", b + L"\\fonte\\a1.txt", true);
    ver(L"com Desktop.ini, uma pasta", b + L"\\cini", b + L"\\fonte\\pasta", true);
    ver(L"com Desktop.ini, sem SYSTEM", b + L"\\sematributo", b + L"\\fonte\\a2.txt", true);
    ver(L"com Desktop.ini, READONLY", b + L"\\leitura", b + L"\\fonte\\a3.txt", true);
    ver(L"com Desktop.ini, Shift", b + L"\\cini", b + L"\\fonte\\a4.txt", true, MK_LBUTTON | MK_SHIFT);
    ver(L"com Desktop.ini, Ctrl", b + L"\\cini", b + L"\\fonte\\a5.txt", false, MK_LBUTTON | MK_CONTROL);
    ver(L"de dentro para a pasta de dentro sem ini", b + L"\\cini\\dentro", b + L"\\cini\\a1.txt", false);
    // o Colar depois do Recortar
    wprintf(L"== arquivos so na nuvem\n");
    raiz = b + L"\\nuvem"; CreateDirectoryW(raiz.c_str(), nullptr);
    CF_SYNC_REGISTRATION r = {}; r.StructSize = sizeof r; r.ProviderName = L"Lab"; r.ProviderVersion = L"1"; static const GUID g = {0x1b2c3d4e, 1, 2, {3, 4, 5, 6, 7, 8, 9, 10}}; r.ProviderId = g;
    CF_SYNC_POLICIES s = {}; s.StructSize = sizeof s; s.Hydration.Primary = CF_HYDRATION_POLICY_FULL; s.Population.Primary = CF_POPULATION_POLICY_PARTIAL; s.InSync = CF_INSYNC_POLICY_PRESERVE_INSYNC_FOR_SYNC_ENGINE; s.HardLink = CF_HARDLINK_POLICY_NONE;
    HRESULT h = CfRegisterSyncRoot(raiz.c_str(), &r, &s, CF_REGISTER_FLAG_DISABLE_ON_DEMAND_POPULATION_ON_ROOT); wprintf(L"registro %08lx\n", h);
    CF_CALLBACK_REGISTRATION c[] = {{CF_CALLBACK_TYPE_FETCH_PLACEHOLDERS, buscaPasta}, {CF_CALLBACK_TYPE_FETCH_DATA, buscaDados}, CF_CALLBACK_REGISTRATION_END};
    h = CfConnectSyncRoot(raiz.c_str(), c, nullptr, CF_CONNECT_FLAG_REQUIRE_PROCESS_INFO | CF_CONNECT_FLAG_REQUIRE_FULL_FILE_PATH, &chave); wprintf(L"ligacao %08lx\n", h);
    {
        pastaNaNuvem(L"simples", 0); pastaNaNuvem(L"sistema", FILE_ATTRIBUTE_SYSTEM); pastaNaNuvem(L"sistema-sem-ini", FILE_ATTRIBUTE_SYSTEM);
        // o alvo é olhado por outro programa, como o Explorador
        for (auto n : {L"simples", L"sistema", L"sistema-sem-ini"}) {
            comIni = wstring(n) != L"sistema-sem-ini"; estado(raiz + L"\\" + n);
            wstring cmd = wstring(L"\"") + argv[0] + L"\" x \"" + raiz + L"\\" + n + L"\" \"" + b + L"\\fonte\\a6.txt\""; STARTUPINFOW si = {sizeof si}; PROCESS_INFORMATION pi; std::vector<wchar_t> l(cmd.begin(), cmd.end()); l.push_back(0);
            if (CreateProcessW(nullptr, l.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi)) { WaitForSingleObject(pi.hProcess, 60000); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); }
            estado(raiz + L"\\" + n); estado(raiz + L"\\" + n + L"\\desktop.ini");
        }
        // abrir a pasta de cima preenche as de dentro?
        wstring m2 = raiz + L"\\cima"; CreateDirectoryW(m2.c_str(), nullptr); CfConvertToPlaceholder(CreateFileW(m2.c_str(), GENERIC_READ | GENERIC_WRITE, 7, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr), L"c", 4, CF_CONVERT_FLAG_MARK_IN_SYNC, nullptr, nullptr);
        { wstring guardada = raiz; raiz = m2; pastaNaNuvem(L"so-nuvem", 0); pastaNaNuvem(L"ini-sem-system", 0); pastaNaNuvem(L"ini-com-system", 0); raiz = guardada; }
        ini(m2 + L"\\ini-sem-system", false); ini(m2 + L"\\ini-com-system", true); comIni = false;
        { wstring cmd = wstring(L"\"") + argv[0] + L"\" y \"" + m2 + L"\""; STARTUPINFOW si = {sizeof si}; PROCESS_INFORMATION pi; std::vector<wchar_t> l(cmd.begin(), cmd.end()); l.push_back(0);
          if (CreateProcessW(nullptr, l.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi)) { WaitForSingleObject(pi.hProcess, 90000); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); } }
        for (auto n : {L"so-nuvem", L"ini-sem-system", L"ini-com-system"}) estado(m2 + L"\\" + n);
        // o Desktop.ini comum, gravado pelo programa na pasta que continua so na nuvem: sem o SYSTEM e com ele
        pastaNaNuvem(L"ini-comum", 0); pastaNaNuvem(L"ini-comum-sistema", 0); pastaNaNuvem(L"mae", 0);
        ini(raiz + L"\\ini-comum", false); ini(raiz + L"\\ini-comum-sistema", true); comIni = false;
        for (auto n : {L"ini-comum", L"ini-comum-sistema"}) {
            estado(raiz + L"\\" + n);
            wstring cmd = wstring(L"\"") + argv[0] + L"\" x \"" + raiz + L"\\" + n + L"\" \"" + b + L"\\fonte\\a6.txt\""; STARTUPINFOW si = {sizeof si}; PROCESS_INFORMATION pi; std::vector<wchar_t> l(cmd.begin(), cmd.end()); l.push_back(0);
            if (CreateProcessW(nullptr, l.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi)) { WaitForSingleObject(pi.hProcess, 60000); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); }
            estado(raiz + L"\\" + n); estado(raiz + L"\\" + n + L"\\desktop.ini");
            wstring dir = L"cmd /c dir /a /b \"" + raiz + L"\\" + n + L"\""; std::vector<wchar_t> m(dir.begin(), dir.end()); m.push_back(0);       // outro programa abre a pasta: ela se preenche?
            if (CreateProcessW(nullptr, m.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi)) { WaitForSingleObject(pi.hProcess, 60000); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); }
            estado(raiz + L"\\" + n); wprintf(L"  existe=%d criar de novo: ", PathFileExistsW((raiz + L"\\" + n + L"\\desktop.ini").c_str()));
            HANDLE z = CreateFileW((raiz + L"\\" + n + L"\\desktop.ini").c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr); wprintf(L"%lu\n", z == INVALID_HANDLE_VALUE ? GetLastError() : 0); if (z != INVALID_HANDLE_VALUE) CloseHandle(z);
        }
        // o Desktop.ini gravado pelo programa numa pasta ja preenchida: ela continua "em dia"?
        wstring q = raiz + L"\\simples"; FILETIME antes, depois; HANDLE x = CreateFileW(q.c_str(), FILE_READ_ATTRIBUTES, 7, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr); GetFileTime(x, nullptr, nullptr, &antes); CloseHandle(x);
        DeleteFileW((q + L"\\desktop.ini").c_str()); estado(q); ini(q); estado(q); estado(q + L"\\desktop.ini"); estado(raiz);
        x = CreateFileW(q.c_str(), FILE_WRITE_ATTRIBUTES | FILE_READ_ATTRIBUTES, 7, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr); GetFileTime(x, nullptr, nullptr, &depois); wprintf(L"  data da pasta mudou=%d\n", CompareFileTime(&antes, &depois)); wprintf(L"  devolvi a data: %d\n", SetFileTime(x, nullptr, nullptr, &antes)); CloseHandle(x); estado(q);
        CfDisconnectSyncRoot(chave); CfUnregisterSyncRoot(raiz.c_str());
    }
    return 0;
}
