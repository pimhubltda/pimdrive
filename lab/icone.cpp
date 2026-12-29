// O icone do Status no Explorador depois que o arquivo sincroniza: o que a janela mostra e o que o arquivo tem
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <shlobj.h>
#include <gdiplus.h>
#include <shlwapi.h>
#include <exdisp.h>
#include <shobjidl.h>
#include <cstdio>
#include <string>
#include <vector>
#include <atlbase.h>
#include <uiautomation.h>
#include <thread>
#include <atomic>
#include <cfapi.h>
#include <sddl.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.Storage.Provider.h>
#include <winrt/Windows.Security.Cryptography.h>
#pragma comment(lib, "cldapi.lib")
#pragma comment(lib, "windowsapp.lib")
#pragma comment(lib, "uiautomationcore.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "propsys.lib")
#pragma comment(lib, "advapi32.lib")
using namespace std;
wstring raiz, fora;
CComPtr<IFolderView2> Vista(const wstring &pasta, IShellView **sv = nullptr) {
    CComPtr<IShellWindows> w; w.CoCreateInstance(CLSID_ShellWindows); long n = 0; if (!w) { printf("sem janelas\n"); return nullptr; } w->get_Count(&n);
    for (long i = 0; i < n; i++) { CComPtr<IDispatch> d; w->Item(CComVariant(i), &d); CComQIPtr<IServiceProvider> s(d); if (!s) continue; CComPtr<IShellBrowser> b; if (FAILED(s->QueryService(SID_STopLevelBrowser, IID_PPV_ARGS(&b)))) continue; CComPtr<IShellView> v; if (FAILED(b->QueryActiveShellView(&v))) continue;
        CComQIPtr<IFolderView2> f(v); if (!f) continue; CComPtr<IShellItem> it; if (FAILED(f->GetFolder(IID_PPV_ARGS(&it)))) continue; LPWSTR p = nullptr; if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p))) { bool e = !_wcsicmp(p, pasta.c_str()); CoTaskMemFree(p); if (e) { if (sv) { *sv = v; (*sv)->AddRef(); } return f; } } }
    return nullptr;
}
string Ordem(IFolderView2 *f) { string r; int n = 0; if (!f || FAILED(f->ItemCount(SVGIO_ALLVIEW, &n))) return "?"; for (int i = 0; i < n; i++) { CComPtr<IShellItem> it; if (FAILED(f->GetItem(i, IID_PPV_ARGS(&it)))) { r += "!"; continue; } LPWSTR p; if (SUCCEEDED(it->GetDisplayName(SIGDN_PARENTRELATIVEPARSING, &p))) { char c[300]; WideCharToMultiByte(CP_UTF8, 0, p, -1, c, 300, 0, 0); string s = c; r += s.substr(0, s.find('.')) + " "; CoTaskMemFree(p); } } return r; }
string Colunas(IFolderView2 *f) { SORTCOLUMN c[4]; int n = 0; f->GetSortColumnCount(&n); if (FAILED(f->GetSortColumns(c, min(n, 4)))) return "?"; string r; for (int i = 0; i < min(n, 4); i++) { LPWSTR s; if (SUCCEEDED(PSGetNameFromPropertyKey(c[i].propkey, &s))) { char b[200]; WideCharToMultiByte(CP_UTF8, 0, s, -1, b, 200, 0, 0); r += string(b) + (c[i].direction > 0 ? "+ " : "- "); CoTaskMemFree(s); } } return r; }
bool Escreve(const wstring &p) { HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); if (h == INVALID_HANDLE_VALUE) return false; DWORD n; WriteFile(h, "abc", 3, &n, 0); CloseHandle(h); return true; }
void Move(const wstring &de, const wstring &para) { CComPtr<IFileOperation> o; o.CoCreateInstance(CLSID_FileOperation); o->SetOperationFlags(FOF_NO_UI); CComPtr<IShellItem> a, b; SHCreateItemFromParsingName(de.c_str(), 0, IID_PPV_ARGS(&a)); SHCreateItemFromParsingName(para.c_str(), 0, IID_PPV_ARGS(&b)); o->MoveItem(a, b, 0, 0); o->PerformOperations(); }

HWND Janela(const wstring &pasta) { CComPtr<IShellWindows> w; w.CoCreateInstance(CLSID_ShellWindows); long n = 0; w->get_Count(&n); for (long i = 0; i < n; i++) { CComPtr<IDispatch> d; w->Item(CComVariant(i), &d); CComQIPtr<IWebBrowser2> b(d); CComQIPtr<IServiceProvider> s(d); if (!b || !s) continue; CComPtr<IShellBrowser> sb; if (FAILED(s->QueryService(SID_STopLevelBrowser, IID_PPV_ARGS(&sb)))) continue; CComPtr<IShellView> v; if (FAILED(sb->QueryActiveShellView(&v))) continue; CComQIPtr<IFolderView2> f(v); CComPtr<IShellItem> it; if (!f || FAILED(f->GetFolder(IID_PPV_ARGS(&it)))) continue; LPWSTR p; if (FAILED(it->GetDisplayName(SIGDN_FILESYSPATH, &p))) continue; bool e = !_wcsicmp(p, pasta.c_str()); CoTaskMemFree(p); if (e) { SHANDLE_PTR h = 0; b->get_HWND(&h); return (HWND)h; } } return nullptr; }
CComPtr<IUIAutomation> uia;
bool Achar(HWND j, const wchar_t *nome, POINT &c) { CComPtr<IUIAutomationElement> r, e; if (FAILED(uia->ElementFromHandle(j, &r)) || !r) return false; CComPtr<IUIAutomationCondition> k, t, q; uia->CreatePropertyCondition(UIA_NamePropertyId, CComVariant(nome), &k); uia->CreatePropertyCondition(UIA_ControlTypePropertyId, CComVariant((long)UIA_ListItemControlTypeId), &t); uia->CreateAndCondition(k, t, &q); if (FAILED(r->FindFirst(TreeScope_Descendants, q, &e)) || !e) return false; RECT x; e->get_CurrentBoundingRectangle(&x); c = {x.left + min(24L, (x.right - x.left) / 2), (x.top + x.bottom) / 2}; return true; }
void Rato(LONG x, LONG y, DWORD m) { INPUT i = {}; i.type = INPUT_MOUSE; i.mi.dx = MulDiv(x, 65535, GetSystemMetrics(SM_CXSCREEN) - 1); i.mi.dy = MulDiv(y, 65535, GetSystemMetrics(SM_CYSCREEN) - 1); i.mi.dwFlags = MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_MOVE | m; SendInput(1, &i, sizeof(i)); Sleep(25); }
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "gdi32.lib")
void Foto(const wchar_t *nome) { using namespace Gdiplus; static ULONG_PTR t = 0; GdiplusStartupInput i; if (!t) GdiplusStartup(&t, &i, 0); int w = GetSystemMetrics(SM_CXSCREEN), h = GetSystemMetrics(SM_CYSCREEN); HDC d = GetDC(0), m = CreateCompatibleDC(d); HBITMAP b = CreateCompatibleBitmap(d, w, h); SelectObject(m, b); BitBlt(m, 0, 0, w, h, d, 0, 0, SRCCOPY); CURSORINFO ci = {sizeof(ci)}; GetCursorInfo(&ci); DrawIcon(m, ci.ptScreenPos.x, ci.ptScreenPos.y, ci.hCursor); { Bitmap x(b, 0); CLSID png; CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}", &png); x.Save(nome, &png, 0); } DeleteDC(m); DeleteObject(b); ReleaseDC(0, d); }

CF_CONNECTION_KEY chave;
string Hex(long h) { char c[20]; sprintf_s(c, "%08lX", h); return c; }
void Registrar() {
    wstring sid; { HANDLE t; OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t); BYTE b[200]; DWORD n; GetTokenInformation(t, TokenUser, b, 200, &n); LPWSTR s; ConvertSidToStringSidW(((TOKEN_USER *)b)->User.Sid, &s); sid = s; CloseHandle(t); }
    thread t([&] { winrt::init_apartment(); try {
        using namespace winrt::Windows::Storage; using namespace winrt::Windows::Storage::Provider; using namespace winrt::Windows::Security::Cryptography;
        StorageProviderSyncRootInfo i; wstring id = L"Lab!" + sid + L"!1"; i.Id(id); i.Path(StorageFolder::GetFolderFromPathAsync(raiz).get()); i.DisplayNameResource(L"Lab"); i.IconResource(L"%SystemRoot%\\system32\\imageres.dll,-1043"); i.Version(L"1.0");
        i.HydrationPolicy(StorageProviderHydrationPolicy::Full); i.HydrationPolicyModifier(StorageProviderHydrationPolicyModifier::None); i.PopulationPolicy(StorageProviderPopulationPolicy::AlwaysFull); i.InSyncPolicy(StorageProviderInSyncPolicy::PreserveInsyncForSyncEngine);
        i.HardlinkPolicy(StorageProviderHardlinkPolicy::None); i.AllowPinning(true); i.Context(CryptographicBuffer::ConvertStringToBinary(id, BinaryStringEncoding::Utf8)); StorageProviderSyncRootManager::Register(i); printf("registrada\n");
    } catch (winrt::hresult_error const &e) { printf("registro: %s %ls\n", Hex(e.code()).c_str(), e.message().c_str()); } }); t.join();
    CF_CALLBACK_REGISTRATION r[] = {CF_CALLBACK_REGISTRATION_END}; printf("ligada %s\n", Hex(CfConnectSyncRoot(raiz.c_str(), r, nullptr, CF_CONNECT_FLAG_NONE, &chave)).c_str());
}
// como o programa abre o arquivo (handleForPath): sem acesso e sem dividir
DWORD divide = 0;
HANDLE Abrir(const wstring &p) { if (GetFileAttributesW(p.c_str()) & FILE_ATTRIBUTE_DIRECTORY) { HANDLE h = 0; long r = CfOpenFileWithOplock(p.c_str(), CF_OPEN_FILE_FLAG_NONE, &h); if (r) printf("     pasta %08lX\n", r); return h; } for (int i = 0; i < 100; i++) { HANDLE h = CreateFileW((L"\\\\?\\" + p).c_str(), 0, divide, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0); if (h != INVALID_HANDLE_VALUE) return h; Sleep(20); } printf("     nao abre %lu\n", GetLastError()); return INVALID_HANDLE_VALUE; }
void Pin(const wstring &p, CF_PIN_STATE s) { HANDLE h = Abrir(p); long r = CfSetPinState(h, s, CF_SET_PIN_FLAG_NONE, 0); if (r) printf("     pin %s\n", Hex(r).c_str()); CloseHandle(h); }
void Converter(const wstring &p) { HANDLE h = Abrir(p); wstring id = L"arquivo-1"; long r = CfConvertToPlaceholder(h, id.c_str(), (DWORD)(id.size() + 1) * 2, CF_CONVERT_FLAG_MARK_IN_SYNC, 0, 0); if (r) printf("     converter %s\n", Hex(r).c_str()); CloseHandle(h); Pin(p, CF_PIN_STATE_INHERIT); }
void Atualizar(const wstring &p, int segundos, bool dados) { WIN32_FILE_ATTRIBUTE_DATA a; GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &a); CF_FS_METADATA m = {}; m.FileSize.LowPart = a.nFileSizeLow; LARGE_INTEGER t; t.LowPart = a.ftLastWriteTime.dwLowDateTime; t.HighPart = a.ftLastWriteTime.dwHighDateTime; t.QuadPart -= 10000000LL * segundos; t.QuadPart -= t.QuadPart % 10000000;
    m.BasicInfo.CreationTime = m.BasicInfo.LastWriteTime = m.BasicInfo.LastAccessTime = m.BasicInfo.ChangeTime = t; HANDLE h = Abrir(p); long r = CfUpdatePlaceholder(h, dados ? &m : nullptr, "arquivo-1", 9, 0, 0, CF_UPDATE_FLAG_MARK_IN_SYNC, 0, 0); if (r) printf("     atualizar %s\n", Hex(r).c_str()); CloseHandle(h); Pin(p, CF_PIN_STATE_INHERIT); }
string Estado(const wstring &p) { WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW(p.c_str(), &d); if (h == INVALID_HANDLE_VALUE) return "nao existe"; FindClose(h); auto e = CfGetPlaceholderStateFromFindData(&d); string r = string(e & CF_PLACEHOLDER_STATE_PLACEHOLDER ? "nuvem" : "comum") + (e & CF_PLACEHOLDER_STATE_IN_SYNC ? " em dia" : " PENDENTE"); 
    HANDLE f = CreateFileW(p.c_str(), FILE_READ_ATTRIBUTES, 7, 0, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, 0); BYTE b[1000]; DWORD n; if (f != INVALID_HANDLE_VALUE) { if (SUCCEEDED(CfGetPlaceholderInfo(f, CF_PLACEHOLDER_INFO_BASIC, b, 1000, &n))) r += ((CF_PLACEHOLDER_BASIC_INFO *)b)->InSyncState == CF_IN_SYNC_STATE_IN_SYNC ? " (info: em dia)" : " (info: PENDENTE)"; CloseHandle(f); }
    char c[40]; sprintf_s(c, " attr=%08lX", d.dwFileAttributes); return r + c; }
string Shell(const wstring &p) { CComPtr<IShellItem2> i; if (FAILED(SHCreateItemFromParsingName(p.c_str(), 0, IID_PPV_ARGS(&i)))) return "?"; PROPERTYKEY k; string r; for (auto n : {L"System.StorageProviderState", L"System.FilePlaceholderStatus"}) { PSGetPropertyKeyFromName(n, &k); ULONG v = 999; i->GetUInt32(k, &v); r += to_string(v) + "/"; } return r; }
// o que a janela mostra na linha do arquivo
string Celula(HWND j, const wchar_t *nome, bool tudo = false) { CComPtr<IUIAutomationElement> r, e; if (FAILED(uia->ElementFromHandle(j, &r)) || !r) return "sem janela"; CComPtr<IUIAutomationCondition> k, t, q; wstring n = nome; CComPtr<IUIAutomationCondition> k1, k2; uia->CreatePropertyCondition(UIA_NamePropertyId, CComVariant(nome), &k1); uia->CreatePropertyCondition(UIA_NamePropertyId, CComVariant(n.substr(0, n.find(L'.')).c_str()), &k2); uia->CreateOrCondition(k1, k2, &k); uia->CreatePropertyCondition(UIA_ControlTypePropertyId, CComVariant((long)UIA_ListItemControlTypeId), &t); uia->CreateAndCondition(k, t, &q);
    if (FAILED(r->FindFirst(TreeScope_Descendants, q, &e)) || !e) return "fora da lista"; CComPtr<IUIAutomationCondition> v; uia->CreateTrueCondition(&v); CComPtr<IUIAutomationElementArray> a; e->FindAll(TreeScope_Descendants, v, &a); int c = 0; if (a) a->get_Length(&c); string s; for (int i = 0; i < c; i++) { CComPtr<IUIAutomationElement> x; a->GetElement(i, &x); CComBSTR id, nm; x->get_CurrentAutomationId(&id); x->get_CurrentName(&nm); CComVariant va; x->GetCurrentPropertyValue(UIA_ValueValuePropertyId, &va); wstring w = id ? (BSTR)id : L""; if (!tudo && w.find(L"StorageProvider") == wstring::npos && w.find(L"tatus") == wstring::npos && w.find(L"DateModified") == wstring::npos) continue; char b[400]; sprintf_s(b, "[%ls|%ls|%ls]", w.c_str(), nm ? (BSTR)nm : L"", va.vt == VT_BSTR && va.bstrVal ? va.bstrVal : L""); s += b; } return s.empty() ? "sem a celula" : s; }
int wmain(int, wchar_t **a) {
    CoInitializeEx(0, COINIT_APARTMENTTHREADED); SetProcessDPIAware(); uia.CoCreateInstance(CLSID_CUIAutomation); raiz = a[1]; fora = a[2]; wstring fotos = a[3]; Registrar(); if (wcscmp(a[4], L"so")) {}
    for (int i = 1; i <= 6; i++) { wstring p = raiz + L"\\antigo" + to_wstring(i) + L".txt"; Escreve(p); Converter(p); } Sleep(500);
    ShellExecuteW(0, L"open", L"explorer.exe", fora.c_str(), 0, SW_SHOW); Sleep(4000); ShellExecuteW(0, L"open", L"explorer.exe", raiz.c_str(), 0, SW_SHOW);
    CComPtr<IFolderView2> f; for (int i = 0; i < 60 && !f; i++) { Sleep(500); f = Vista(raiz); } if (!f) { printf("a janela da pasta nao apareceu\n"); return 1; }
    HWND j1 = Janela(raiz), j2 = Janela(fora); int w = GetSystemMetrics(SM_CXSCREEN), h = GetSystemMetrics(SM_CYSCREEN); printf("tela %dx%d\n", w, h); if (!j1 || !j2) return 1;
    ShowWindow(j1, SW_RESTORE); ShowWindow(j2, SW_RESTORE); SetWindowPos(j1, HWND_TOPMOST, w / 3, 0, w * 2 / 3, h - 60, 0); SetWindowPos(j2, HWND_TOPMOST, 0, 0, w / 3, h - 60, 0); Sleep(1500); f->SetCurrentViewMode(FVM_DETAILS); { CComQIPtr<IColumnManager> cm(f); PROPERTYKEY ks[4]; PSGetPropertyKeyFromName(L"System.ItemNameDisplay", &ks[0]); long r1 = PSGetPropertyKeyFromName(L"System.StorageProviderUIStatus", &ks[1]); PSGetPropertyKeyFromName(L"System.DateModified", &ks[2]); PSGetPropertyKeyFromName(L"System.ItemTypeText", &ks[3]); printf("colunas %s %s\n", Hex(r1).c_str(), Hex(cm ? cm->SetColumns(ks, 4) : -1).c_str()); } if (auto v2 = Vista(fora)) v2->SetCurrentViewMode(FVM_LIST); Sleep(1500);
    printf("antigo1: %s\n", Celula(j1, L"antigo1.txt", true).c_str()); Foto((fotos + L"\\inicio.png").c_str());
    auto fechar = [&](HANDLE hh) { CloseHandle(hh); };
    auto converterPasta = [&](const wstring &p) { HANDLE hh = 0; long r = CfOpenFileWithOplock(p.c_str(), CF_OPEN_FILE_FLAG_NONE, &hh); wstring id = L"pasta-1"; long r2 = CfConvertToPlaceholder(hh, id.c_str(), (DWORD)(id.size() + 1) * 2, CF_CONVERT_FLAG_MARK_IN_SYNC | CF_CONVERT_FLAG_ALWAYS_FULL, 0, 0); if (r || r2) printf("     pasta %s %s\n", Hex(r).c_str(), Hex(r2).c_str()); CfSetPinState(hh, CF_PIN_STATE_INHERIT, CF_SET_PIN_FLAG_NONE, 0); CfCloseHandle(hh); };
    auto avisar = [&](const wstring &p, long que = SHCNE_UPDATEITEM) { SHChangeNotify(que, SHCNF_PATHW, p.c_str(), 0); };
    auto olhar = [&](const wstring &nome, const wstring &aqui, ULONGLONG z, int ate) { string antes; while (GetTickCount64() - z < (ULONGLONG)ate) { string o = Celula(j1, nome.c_str()); size_t q = o.find("Status|"); if (q != string::npos) { o = o.substr(q + 7); o = o.substr(0, o.find(']')); } o += "  " + Estado(aqui); if (o != antes) { printf("     +%5llu ms %s\n", GetTickCount64() - z, o.c_str()); antes = o; fflush(stdout); } Sleep(50); } };
    auto arrastar = [&](const wstring &nome) { wstring la = fora + L"\\" + nome; Escreve(la); Sleep(2500); POINT c; if (!Achar(j2, nome.c_str(), c) && !Achar(j2, nome.substr(0, nome.find(L'.')).c_str(), c)) { printf("nao achou para arrastar\n"); return; } RECT r; GetWindowRect(j1, &r); LONG x = (r.left + r.right) / 2, y = r.bottom - 60;
        Rato(c.x, c.y, 0); Rato(c.x, c.y, MOUSEEVENTF_LEFTDOWN); Rato(c.x, c.y, MOUSEEVENTF_LEFTUP); Sleep(900); Rato(c.x, c.y, MOUSEEVENTF_LEFTDOWN); Sleep(100); for (int i = 1; i <= 25; i++) Rato(c.x + (x - c.x) * i / 25, c.y + (y - c.y) * i / 25, 0); Sleep(400); Rato(x, y, MOUSEEVENTF_LEFTUP); };
    auto esperar = [&](const wstring &p) { for (int i = 0; i < 9000 && GetFileAttributesW(p.c_str()) == INVALID_FILE_ATTRIBUTES; i++) Sleep(1); return GetTickCount64(); };
    auto lista = [&](IFolderView2 *v) { return [v](const wstring &nome) { int n = 0; v->ItemCount(SVGIO_ALLVIEW, &n); for (int i = n - 1; i >= 0; i--) { CComPtr<IShellItem> it; if (FAILED(v->GetItem(i, IID_PPV_ARGS(&it)))) continue; LPWSTR q; if (FAILED(it->GetDisplayName(SIGDN_PARENTRELATIVEPARSING, &q))) continue; bool e = !_wcsicmp(q, nome.c_str()); CoTaskMemFree(q); if (e) return i; } return -1; }; };
    auto fora2 = Vista(fora); auto naRaiz = lista(f), naFora = lista(fora2);
    auto ver = [&](auto &onde, const wstring &nome, int ate, const char *q) { ULONGLONG z = GetTickCount64(); int antes = -9; while (GetTickCount64() - z < (ULONGLONG)ate) { int o = onde(nome); if (o != antes) { printf("     %s +%5llu ms posicao %d\n", q, GetTickCount64() - z, o); antes = o; fflush(stdout); } Sleep(20); } };
    printf("1 pasta comum: outro programa cria, sem aviso\n"); Escreve(fora + L"\\comum1.txt"); ver(naFora, L"comum1.txt", 12000, "criado");
    printf("  e exclui, sem aviso\n"); DeleteFileW((fora + L"\\comum1.txt").c_str()); ver(naFora, L"comum1.txt", 12000, "excluido");
    printf("2 pasta da nuvem: outro programa cria, sem aviso\n"); Escreve(raiz + L"\\nuvem1.txt"); ver(naRaiz, L"nuvem1.txt", 12000, "criado"); printf("  com o aviso de criado\n"); avisar(raiz + L"\\nuvem1.txt", SHCNE_CREATE); ver(naRaiz, L"nuvem1.txt", 3000, "criado");
    printf("  de novo o aviso de criado (nao pode aparecer duas vezes)\n"); { int a0 = 0, b0 = 0; f->ItemCount(SVGIO_ALLVIEW, &a0); avisar(raiz + L"\\nuvem1.txt", SHCNE_CREATE); avisar(raiz + L"\\nuvem1.txt"); Sleep(2500); f->ItemCount(SVGIO_ALLVIEW, &b0); printf("     itens %d -> %d\n", a0, b0); }
    printf("  muda de nome, sem aviso\n"); MoveFileW((raiz + L"\\nuvem1.txt").c_str(), (raiz + L"\\nuvem2.txt").c_str()); ver(naRaiz, L"nuvem2.txt", 5000, "nome novo"); printf("  com o aviso de nome\n"); SHChangeNotify(SHCNE_RENAMEITEM, SHCNF_PATHW, (raiz + L"\\nuvem1.txt").c_str(), (raiz + L"\\nuvem2.txt").c_str()); ver(naRaiz, L"nuvem2.txt", 3000, "nome novo"); ver(naRaiz, L"nuvem1.txt", 500, "nome velho");
    printf("  exclui, sem aviso\n"); DeleteFileW((raiz + L"\\nuvem2.txt").c_str()); ver(naRaiz, L"nuvem2.txt", 5000, "excluido"); printf("  com o aviso de excluido\n"); avisar(raiz + L"\\nuvem2.txt", SHCNE_DELETE); ver(naRaiz, L"nuvem2.txt", 3000, "excluido");
    printf("  o que nao existe, com o aviso de atualizado\n"); avisar(raiz + L"\\nunca.txt"); ver(naRaiz, L"nunca.txt", 2500, "nao existe");
    for (int i = 0; i < 200; i++) { wstring p = raiz + L"\\item" + to_wstring(1000 + i) + L".txt"; Escreve(p); Converter(p); } avisar(raiz, SHCNE_UPDATEDIR); Sleep(4000);
    auto estado = [&](const char *q) { int topo = 0, sel = 0, n = 0; f->GetVisibleItem(-1, FALSE, &topo); f->ItemCount(SVGIO_SELECTION, &sel); f->ItemCount(SVGIO_ALLVIEW, &n); CComPtr<IUIAutomationElement> e; uia->GetFocusedElement(&e); CONTROLTYPEID t = 0; CComBSTR nm; if (e) { e->get_CurrentControlType(&t); e->get_CurrentName(&nm); } printf("     %s: primeiro visivel %d, selecionados %d, itens %d, foco %s [%ls]\n", q, topo, sel, n, t == UIA_EditControlTypeId ? "NA CAIXA DO NOME" : to_string(t).c_str(), nm ? (BSTR)nm : L""); fflush(stdout); };
    int meio = naRaiz(L"item1120.txt"); f->SelectItem(meio, SVSI_SELECT | SVSI_DESELECTOTHERS | SVSI_ENSUREVISIBLE | SVSI_FOCUSED); Sleep(1000); printf("3 lista rolada, um selecionado\n"); estado("antes");
    avisar(raiz + L"\\item1121.txt"); Sleep(2000); estado("aviso do vizinho"); avisar(raiz + L"\\item1120.txt"); Sleep(2000); estado("aviso do selecionado"); avisar(raiz, SHCNE_UPDATEDIR); Sleep(2500); estado("aviso da pasta");
    for (int i = 0; i < 30; i++) avisar(raiz + L"\\item" + to_wstring(1000 + i) + L".txt"); Sleep(2500); estado("30 avisos");
    printf("4 a pessoa esta mudando o nome (F2)\n"); { POINT c; if (Achar(j1, L"item1120.txt", c) || Achar(j1, L"item1120", c)) { for (const char *q : {"nada", "aviso do vizinho", "aviso do mesmo", "aviso da pasta", "30 avisos"}) { Rato(c.x, c.y, 0); Rato(c.x, c.y, MOUSEEVENTF_LEFTDOWN); Rato(c.x, c.y, MOUSEEVENTF_LEFTUP); Sleep(900); keybd_event(VK_F2, 0, 0, 0); keybd_event(VK_F2, 0, KEYEVENTF_KEYUP, 0); Sleep(900); estado("com o F2"); string t = q;
        if (t == "aviso do vizinho") avisar(raiz + L"\\item1121.txt"); if (t == "aviso do mesmo") avisar(raiz + L"\\item1120.txt"); if (t == "aviso da pasta") avisar(raiz, SHCNE_UPDATEDIR); if (t == "30 avisos") for (int i = 100; i < 130; i++) avisar(raiz + L"\\item" + to_wstring(1000 + i) + L".txt"); Sleep(2500); estado(q); keybd_event(VK_ESCAPE, 0, 0, 0); keybd_event(VK_ESCAPE, 0, KEYEVENTF_KEYUP, 0); Sleep(700); } } else printf("     nao achou\n"); }
    printf("5 arraste com a lista rolada; o aviso muda a posicao?\n"); for (int k = 0; k < 3; k++) { f->SelectItem(meio, SVSI_SELECT | SVSI_DESELECTOTHERS | SVSI_ENSUREVISIBLE | SVSI_FOCUSED); Sleep(800); wstring nome = L"item1050b" + to_wstring(k) + L".txt", aqui = raiz + L"\\" + nome; atomic<ULONGLONG> z{0}; const char *q[] = {"sem aviso", "aviso do arquivo", "aviso da pasta"}; printf("  %s\n", q[k]);
        thread t([&] { esperar(aqui); z = GetTickCount64(); Sleep(1300); Converter(aqui); if (k) avisar(k == 1 ? aqui : raiz, k == 1 ? SHCNE_UPDATEITEM : SHCNE_UPDATEDIR); }); arrastar(nome); ver(naRaiz, nome, 5000, "arrastado"); estado("depois"); olhar(nome, aqui, GetTickCount64(), 600); t.join(); }
    printf("6 arraste para dentro de uma subpasta, vendo a pasta de cima\n"); { wstring p = raiz + L"\\subpasta"; CreateDirectoryW(p.c_str(), 0); converterPasta(p); avisar(p, SHCNE_MKDIR); Sleep(2500); f->SelectItem(naRaiz(L"subpasta"), SVSI_SELECT | SVSI_DESELECTOTHERS | SVSI_ENSUREVISIBLE); Sleep(800); olhar(L"subpasta", p, GetTickCount64(), 300); Escreve(p + L"\\novo.txt"); printf("  arquivo novo dentro, sem aviso\n"); olhar(L"subpasta", p, GetTickCount64(), 4000); printf("  aviso do arquivo de dentro\n"); avisar(p + L"\\novo.txt", SHCNE_CREATE); olhar(L"subpasta", p, GetTickCount64(), 3000); printf("  aviso da subpasta\n"); avisar(p); olhar(L"subpasta", p, GetTickCount64(), 3000);
        Converter(p + L"\\novo.txt"); HANDLE hh = 0; CfOpenFileWithOplock(p.c_str(), CF_OPEN_FILE_FLAG_NONE, &hh); CfSetInSyncState(hh, CF_IN_SYNC_STATE_IN_SYNC, CF_SET_IN_SYNC_FLAG_NONE, 0); CfCloseHandle(hh); printf("  em dia, so o aviso do arquivo de dentro\n"); avisar(p + L"\\novo.txt"); olhar(L"subpasta", p, GetTickCount64(), 3000); printf("  aviso da subpasta\n"); avisar(p); olhar(L"subpasta", p, GetTickCount64(), 3000); }
    Rato(w - 5, 5, 0); Sleep(500); Foto((fotos + L"\\fim.png").c_str()); CfDisconnectSyncRoot(chave); return 0;
}
