// A ordem da lista do Explorador quando o original sai e volta: por tempo de volta e por jeito de por no lugar
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <exdisp.h>
#include <shobjidl.h>
#include <cstdio>
#include <string>
#include <vector>
#include <atlbase.h>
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
int wmain(int, wchar_t **a) {
    CoInitializeEx(0, COINIT_APARTMENTTHREADED); raiz = a[1]; fora = a[2]; DWORD s = 0; ProcessIdToSessionId(GetCurrentProcessId(), &s); printf("sessao %lu, janela do shell %p\n", s, (void *)GetShellWindow());
    CComPtr<IShellView> v; CComPtr<IFolderView2> f; for (int i = 0; i < 60 && !f; i++) { Sleep(500); f = Vista(raiz, &v); } if (!f) { printf("a janela da pasta nao apareceu\n"); return 1; }
    Sleep(1500); printf("inicio: %s| %s\n", Ordem(f).c_str(), Colunas(f).c_str());
    auto apos = [&](const char *r) { printf("%-46s %s\n", r, Ordem(f).c_str()); fflush(stdout); };
    struct { int espera; bool pelo_tmp; } casos[] = {{0, true}, {0, false}, {50, true}, {200, true}, {600, true}, {2000, true}, {2000, false}};
    for (auto &c : casos) {
        Move(raiz + L"\\c.txt", fora); if (c.espera) Sleep(c.espera); string meio = Ordem(f);
        if (c.pelo_tmp) { CopyFileW((fora + L"\\c.txt").c_str(), (raiz + L"\\~$x.tmp").c_str(), TRUE); MoveFileW((raiz + L"\\~$x.tmp").c_str(), (raiz + L"\\c.txt").c_str()); } else CopyFileW((fora + L"\\c.txt").c_str(), (raiz + L"\\c.txt").c_str(), TRUE);
        SHChangeNotify(SHCNE_CREATE, SHCNF_PATHW, (raiz + L"\\c.txt").c_str(), 0); DeleteFileW((fora + L"\\c.txt").c_str());
        char t[100]; sprintf_s(t, "volta em %d ms%s", c.espera, c.pelo_tmp ? ", pelo provisorio" : ", direto"); printf("  antes de voltar: %s\n", meio.c_str()); Sleep(300); apos((string(t) + ", 0,3 s").c_str()); Sleep(2500); apos((string(t) + ", 3 s").c_str());
        SORTCOLUMN k[4]; int n = 0; f->GetSortColumnCount(&n); n = min(n, 4); HRESULT h = f->GetSortColumns(k, n), h2 = f->SetSortColumns(k, n); Sleep(500); printf("   as mesmas colunas %08lX %08lX\n", h, h2); apos("   depois de SetSortColumns");
        SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_PATHW, raiz.c_str(), 0); Sleep(1200); apos("   depois de UPDATEDIR");
        h = v->Refresh(); Sleep(1200); printf("   Refresh %08lX\n", h); apos("   depois de Refresh");
    }
    return 0;
}
