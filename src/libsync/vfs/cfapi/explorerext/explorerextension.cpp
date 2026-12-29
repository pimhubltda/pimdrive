/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

// What Explorer asks the client for besides the state of the files (shellext): the commands "Restaurar" and "Excluir de
// vez" of the files in the folder with the deleted files, which only pass the request on to the client (ShellExtensionsServer).
// The package of the Microsoft Store registers the classes (AppxManifest.xml in pimhubltda/pimhub-windows).

#include "explorerextensionconfig.h"

#include <windows.h>

#include <cfapi.h>
#include <objbase.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shobjidl.h>

#include <memory>
#include <new>
#include <string>
#include <vector>

namespace
{

long s_objectsCount = 0;

constexpr auto trashFolderName = L"Lixeira";

struct HandleCloser
{
    using pointer = HANDLE;
    void operator()(HANDLE handle) const
    {
        if (handle != INVALID_HANDLE_VALUE) {
            CloseHandle(handle);
        }
    }
};
using Handle = std::unique_ptr<HANDLE, HandleCloser>;

std::wstring parentOf(const std::wstring &path)
{
    const auto end = path.find_last_of(L'\\');
    return end == std::wstring::npos ? std::wstring{} : path.substr(0, end);
}

std::wstring nameOf(const std::wstring &path)
{
    const auto end = path.find_last_of(L'\\');
    return end == std::wstring::npos ? path : path.substr(end + 1);
}

/** The file ID of the synchronization folder that contains the path, or 0. */
LONGLONG syncRootOf(const std::wstring &path)
{
    if (path.empty()) {
        return 0;
    }
    auto buffer = std::vector<BYTE>(sizeof(CF_SYNC_ROOT_STANDARD_INFO) + CF_MAX_PROVIDER_NAME_LENGTH * sizeof(wchar_t) + 65536);
    auto length = DWORD{0};
    if (FAILED(CfGetSyncRootInfoByPath(path.c_str(), CF_SYNC_ROOT_INFO_STANDARD, buffer.data(), static_cast<DWORD>(buffer.size()), &length))) {
        return 0;
    }
    return reinterpret_cast<const CF_SYNC_ROOT_STANDARD_INFO *>(buffer.data())->SyncRootFileId.QuadPart;
}

bool isSyncRoot(const std::wstring &path)
{
    const auto root = syncRootOf(path);
    if (root == 0) {
        return false;
    }
    const auto share = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
    const auto folder = Handle{CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES, share, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr)};
    auto information = BY_HANDLE_FILE_INFORMATION{};
    if (folder.get() == INVALID_HANDLE_VALUE || !GetFileInformationByHandle(folder.get(), &information)) {
        return false;
    }
    return ((static_cast<LONGLONG>(information.nFileIndexHigh) << 32) | information.nFileIndexLow) == root;
}

/** The selected files, or nothing unless every one of them is a file of the folder with the deleted files. */
std::vector<std::wstring> deletedFiles(IShellItemArray *items)
{
    auto count = DWORD{0};
    if (!items || FAILED(items->GetCount(&count))) {
        return {};
    }
    auto paths = std::vector<std::wstring>{};
    auto folder = std::wstring{};
    for (auto index = DWORD{0}; index < count; ++index) {
        IShellItem *item = nullptr;
        if (FAILED(items->GetItemAt(index, &item))) {
            return {};
        }
        wchar_t *text = nullptr;
        const auto hasPath = SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &text));
        item->Release();
        if (!hasPath) {
            return {};
        }
        const auto path = std::wstring{text};
        CoTaskMemFree(text);

        const auto parent = parentOf(path);
        if (folder.empty()) {
            if (_wcsicmp(nameOf(parent).c_str(), trashFolderName) != 0 || !isSyncRoot(parentOf(parent))) {
                return {};
            }
            folder = parent;
        } else if (_wcsicmp(parent.c_str(), folder.c_str()) != 0) {
            return {};
        }
        paths.push_back(path);
    }
    return paths;
}

std::string utf8(const std::wstring &text)
{
    const auto size = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    auto result = std::string(static_cast<size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), result.data(), size, nullptr, nullptr);
    return result;
}

/** The message of ShellExtensionsServer (VfsShellExtensions::Protocol). */
std::string requestFor(const char *action, const std::vector<std::wstring> &paths)
{
    auto message = std::string{R"({"version":"2.0","trashRequest":{"action":")"} + action + R"(","paths":[)";
    for (const auto &path : paths) {
        message += message.back() == '[' ? "\"" : ",\"";
        // The names of files have no control characters.
        for (const auto character : utf8(path)) {
            if (character == '\\' || character == '"') {
                message += '\\';
            }
            message += character;
        }
        message += '"';
    }
    return message + "]}}";
}

bool send(const std::string &message)
{
    auto pipe = Handle{INVALID_HANDLE_VALUE};
    for (auto attempt = 0; attempt < 3 && pipe.get() == INVALID_HANDLE_VALUE; ++attempt) {
        pipe.reset(CreateFileW(EXPLORER_EXTENSION_PIPE, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr));
        if (pipe.get() == INVALID_HANDLE_VALUE && (GetLastError() != ERROR_PIPE_BUSY || !WaitNamedPipeW(EXPLORER_EXTENSION_PIPE, 2000))) {
            return false;
        }
    }
    if (pipe.get() == INVALID_HANDLE_VALUE) {
        return false;
    }
    // The client asks before it deletes for good: its question may come to the front.
    if (auto process = ULONG{0}; GetNamedPipeServerProcessId(pipe.get(), &process)) {
        AllowSetForegroundWindow(process);
    }
    for (auto sent = size_t{0}; sent < message.size();) {
        auto written = DWORD{0};
        if (!WriteFile(pipe.get(), message.data() + sent, static_cast<DWORD>(message.size() - sent), &written, nullptr) || written == 0) {
            return false;
        }
        sent += written;
    }
    // The client answers when it has read everything, and closes the connection.
    char answer[256];
    auto length = DWORD{0};
    while (ReadFile(pipe.get(), answer, sizeof(answer), &length, nullptr) && length > 0) { }
    return true;
}

DWORD WINAPI sendInBackground(void *parameter)
{
    const auto module = [] {
        auto handle = HMODULE{nullptr};
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&s_objectsCount), &handle);
        return handle;
    }();
    {
        const auto message = std::unique_ptr<std::string>{static_cast<std::string *>(parameter)};
        if (!send(*message)) {
            MessageBoxW(nullptr, L"Abra o PIMDrive e tente de novo.", EXPLORER_EXTENSION_APPLICATION_NAME, MB_OK | MB_ICONINFORMATION | MB_SETFOREGROUND | MB_TOPMOST);
        }
    }
    InterlockedDecrement(&s_objectsCount);
    FreeLibraryAndExitThread(module, 0);
}

/** Without making Explorer wait. */
void pass(const char *action, const std::vector<std::wstring> &paths)
{
    auto message = std::make_unique<std::string>(requestFor(action, paths));
    auto module = HMODULE{nullptr};
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&s_objectsCount), &module)) {
        return;
    }
    InterlockedIncrement(&s_objectsCount);
    const auto thread = CreateThread(nullptr, 0, sendInBackground, message.get(), 0, nullptr);
    if (!thread) {
        InterlockedDecrement(&s_objectsCount);
        FreeLibrary(module);
        return;
    }
    message.release();
    CloseHandle(thread);
}

/** "Restaurar" and "Excluir de vez" in the context menu. */
class TrashCommand : public IExplorerCommand
{
public:
    TrashCommand(const wchar_t *title, const char *action)
        : _title(title)
        , _action(action)
    {
        InterlockedIncrement(&s_objectsCount);
    }
    virtual ~TrashCommand()
    {
        InterlockedDecrement(&s_objectsCount);
    }

    IFACEMETHODIMP QueryInterface(REFIID id, void **object) override
    {
        static const QITAB interfaces[] = {QITABENT(TrashCommand, IExplorerCommand), {nullptr}};
        return QISearch(this, interfaces, id, object);
    }
    IFACEMETHODIMP_(ULONG) AddRef() override
    {
        return InterlockedIncrement(&_references);
    }
    IFACEMETHODIMP_(ULONG) Release() override
    {
        const auto references = InterlockedDecrement(&_references);
        if (references == 0) {
            delete this;
        }
        return references;
    }

    IFACEMETHODIMP GetTitle(IShellItemArray *, wchar_t **title) override
    {
        return SHStrDupW(_title, title);
    }
    IFACEMETHODIMP GetIcon(IShellItemArray *, wchar_t **icon) override
    {
        *icon = nullptr;
        return E_NOTIMPL;
    }
    IFACEMETHODIMP GetToolTip(IShellItemArray *, wchar_t **toolTip) override
    {
        *toolTip = nullptr;
        return E_NOTIMPL;
    }
    IFACEMETHODIMP GetCanonicalName(GUID *name) override
    {
        *name = GUID_NULL;
        return S_OK;
    }
    IFACEMETHODIMP GetState(IShellItemArray *items, BOOL, EXPCMDSTATE *state) override
    try {
        *state = deletedFiles(items).empty() ? ECS_HIDDEN : ECS_ENABLED;
        return S_OK;
    } catch (const std::bad_alloc &) {
        *state = ECS_HIDDEN;
        return E_OUTOFMEMORY;
    }
    IFACEMETHODIMP Invoke(IShellItemArray *items, IBindCtx *) override
    try {
        const auto paths = deletedFiles(items);
        if (!paths.empty()) {
            pass(_action, paths);
        }
        return S_OK;
    } catch (const std::bad_alloc &) {
        return E_OUTOFMEMORY;
    }
    IFACEMETHODIMP GetFlags(EXPCMDFLAGS *flags) override
    {
        *flags = ECF_DEFAULT;
        return S_OK;
    }
    IFACEMETHODIMP EnumSubCommands(IEnumExplorerCommand **commands) override
    {
        *commands = nullptr;
        return E_NOTIMPL;
    }

private:
    long _references = 1;
    const wchar_t *_title;
    const char *_action;
};

class ClassFactory : public IClassFactory
{
public:
    using Create = IUnknown *(*)();

    explicit ClassFactory(const Create create)
        : _create(create)
    {
        InterlockedIncrement(&s_objectsCount);
    }
    virtual ~ClassFactory()
    {
        InterlockedDecrement(&s_objectsCount);
    }

    IFACEMETHODIMP QueryInterface(REFIID id, void **object) override
    {
        static const QITAB interfaces[] = {QITABENT(ClassFactory, IClassFactory), {nullptr}};
        return QISearch(this, interfaces, id, object);
    }
    IFACEMETHODIMP_(ULONG) AddRef() override
    {
        return InterlockedIncrement(&_references);
    }
    IFACEMETHODIMP_(ULONG) Release() override
    {
        const auto references = InterlockedDecrement(&_references);
        if (references == 0) {
            delete this;
        }
        return references;
    }
    IFACEMETHODIMP CreateInstance(IUnknown *outer, REFIID id, void **object) override
    {
        *object = nullptr;
        if (outer) {
            return CLASS_E_NOAGGREGATION;
        }
        const auto instance = _create();
        if (!instance) {
            return E_OUTOFMEMORY;
        }
        const auto result = instance->QueryInterface(id, object);
        instance->Release();
        return result;
    }
    IFACEMETHODIMP LockServer(const BOOL lock) override
    {
        if (lock) {
            InterlockedIncrement(&s_objectsCount);
        } else {
            InterlockedDecrement(&s_objectsCount);
        }
        return S_OK;
    }

private:
    long _references = 1;
    Create _create;
};

bool isClass(REFCLSID id, const wchar_t *text)
{
    auto parsed = CLSID{};
    return SUCCEEDED(CLSIDFromString(text, &parsed)) && IsEqualCLSID(id, parsed);
}

}

STDAPI_(BOOL) DllMain(HINSTANCE instance, DWORD reason, void *)
{
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
    }
    return TRUE;
}

STDAPI DllCanUnloadNow()
{
    return s_objectsCount == 0 ? S_OK : S_FALSE;
}

STDAPI DllGetClassObject(REFCLSID classId, REFIID id, void **object)
{
    *object = nullptr;
    ClassFactory::Create create = nullptr;
    if (isClass(classId, L"{" EXPLORER_EXTENSION_RESTORE_CLASS_ID L"}")) {
        create = []() -> IUnknown * { return static_cast<IExplorerCommand *>(new (std::nothrow) TrashCommand(L"Restaurar", "restore")); };
    } else if (isClass(classId, L"{" EXPLORER_EXTENSION_DELETE_CLASS_ID L"}")) {
        create = []() -> IUnknown * { return static_cast<IExplorerCommand *>(new (std::nothrow) TrashCommand(L"Excluir de vez", "delete")); };
    } else {
        return CLASS_E_CLASSNOTAVAILABLE;
    }
    const auto factory = new (std::nothrow) ClassFactory(create);
    if (!factory) {
        return E_OUTOFMEMORY;
    }
    const auto result = factory->QueryInterface(id, object);
    factory->Release();
    return result;
}
