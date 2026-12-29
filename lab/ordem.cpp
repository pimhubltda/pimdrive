// A ordem da lista do Explorador quando o original sai e volta: por tempo de volta e por jeito de por no lugar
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
int wmain(int, wchar_t **a) {
    CoInitializeEx(0, COINIT_APARTMENTTHREADED); SetProcessDPIAware(); uia.CoCreateInstance(CLSID_CUIAutomation); raiz = a[1]; fora = a[2];
    CComPtr<IFolderView2> f; for (int i = 0; i < 60 && !f; i++) { Sleep(500); f = Vista(raiz); } if (!f) { printf("a janela da pasta nao apareceu\n"); return 1; }
    HWND j1 = Janela(raiz), j2 = Janela(fora); int w = GetSystemMetrics(SM_CXSCREEN), h = GetSystemMetrics(SM_CYSCREEN); printf("tela %dx%d janelas %p %p\n", w, h, (void *)j1, (void *)j2); if (!j1 || !j2) return 1;
    ShowWindow(j1, SW_RESTORE); ShowWindow(j2, SW_RESTORE); SetWindowPos(j1, HWND_TOPMOST, 0, 0, w / 2, h - 60, 0); SetWindowPos(j2, HWND_TOPMOST, w / 2, 0, w / 2, h - 60, 0); Sleep(1500); f->SetCurrentViewMode(FVM_LIST); if (auto v2 = Vista(fora)) v2->SetCurrentViewMode(FVM_LIST); Sleep(1000);
    printf("colunas %s\n", Colunas(f).c_str());
    struct { const char *nome; int volta; bool criar; int atualiza; } casos[] = {{"mover: so o aviso de criado", 200, true, -1}, {"mover: criado e pasta, e 700 ms depois", 200, true, -700}, {"mover: volta em 2 s", 2000, true, -700}, {"arrastar: so o aviso de criado", 200, true, -1}, {"arrastar: criado e pasta, e 700 ms depois", 200, true, -700}, {"arrastar: volta em 2 s", 2000, true, -700}, {"arrastar: de novo", 200, true, -700}, {"arrastar: de novo", 200, true, -700}};
    for (auto &k : casos) {
        int topo = 0; f->GetVisibleItem(-1, FALSE, &topo); POINT c; const wchar_t *nome = L"item120.txt"; auto achar = [&] { return Achar(j1, nome, c) || Achar(j1, L"item120", c); }; if (!achar()) { int n = 0; f->ItemCount(SVGIO_ALLVIEW, &n); for (int i = 0; i < n; i++) { CComPtr<IShellItem> it; f->GetItem(i, IID_PPV_ARGS(&it)); LPWSTR q; it->GetDisplayName(SIGDN_PARENTRELATIVEPARSING, &q); if (!wcscmp(q, nome)) f->SelectItem(i, SVSI_ENSUREVISIBLE | SVSI_FOCUSED); CoTaskMemFree(q); } Sleep(800); f->SelectItem(-1, SVSI_DESELECTOTHERS); f->GetVisibleItem(-1, FALSE, &topo); if (!achar()) { printf("nao achou\n"); return 1; } }
        RECT r; GetWindowRect(j2, &r); LONG x = (r.left * 2 + r.right * 3) / 5, y = (r.top + r.bottom * 3) / 4; wstring la = fora + L"\\" + nome, aqui = raiz + L"\\" + nome;
        thread t([&] { for (int i = 0; i < 8000 && GetFileAttributesW(la.c_str()) == INVALID_FILE_ATTRIBUTES; i++) Sleep(1); Sleep(k.volta); if (CopyFileW(la.c_str(), (raiz + L"\\~$x.tmp").c_str(), TRUE)) MoveFileW((raiz + L"\\~$x.tmp").c_str(), aqui.c_str()); if (k.criar) SHChangeNotify(SHCNE_CREATE, SHCNF_PATHW, aqui.c_str(), 0); int d = k.atualiza; if (d == -1) return; if (d <= 0) SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_PATHW, raiz.c_str(), 0); if (d) { Sleep(abs(d)); SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_PATHW, raiz.c_str(), 0); } });
        if (!strncmp(k.nome, "mover", 5)) Move(aqui, fora); else {
        Rato(c.x, c.y, 0); Rato(c.x, c.y, MOUSEEVENTF_LEFTDOWN); Rato(c.x, c.y, MOUSEEVENTF_LEFTUP); Sleep(900); Rato(c.x, c.y, MOUSEEVENTF_LEFTDOWN); Sleep(100); for (int i = 1; i <= 25; i++) Rato(c.x + (x - c.x) * i / 25, c.y + (y - c.y) * i / 25, 0); Sleep(400); Rato(x, y, MOUSEEVENTF_LEFTUP); }
        auto onde = [&]() { int n = 0; f->ItemCount(SVGIO_ALLVIEW, &n); for (int i = n - 1; i >= 0; i--) { CComPtr<IShellItem> it; if (FAILED(f->GetItem(i, IID_PPV_ARGS(&it)))) continue; LPWSTR q; if (FAILED(it->GetDisplayName(SIGDN_PARENTRELATIVEPARSING, &q))) continue; bool e = !wcscmp(q, nome); CoTaskMemFree(q); if (e) return i; } return -1; };
        printf("%s\n", k.nome); int antes = -9; ULONGLONG z = GetTickCount64(); while (GetTickCount64() - z < 4500) { int o = onde(); if (o != antes) { printf("     +%4llu ms %s\n", GetTickCount64() - z, o < 0 ? "fora da lista" : o == 119 ? "no lugar (119)" : ("na posicao " + to_string(o)).c_str()); antes = o; } Sleep(5); } t.join(); printf("     moveu: %s; voltou: %s\n", GetFileAttributesW(la.c_str()) != INVALID_FILE_ATTRIBUTES ? "sim" : "NAO", GetFileAttributesW(aqui.c_str()) != INVALID_FILE_ATTRIBUTES ? "sim" : "NAO");
        int topo2 = 0; f->GetVisibleItem(-1, FALSE, &topo2); int sel = 0; f->ItemCount(SVGIO_SELECTION, &sel); printf("     rolagem: primeiro visivel %d -> %d; selecionados %d\n", topo, topo2, sel); fflush(stdout); DeleteFileW(la.c_str()); SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_PATHW, raiz.c_str(), 0); Sleep(1500);
    }
    return 0;
}
