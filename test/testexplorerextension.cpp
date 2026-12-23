/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: CC0-1.0
 *
 * This software is in the public domain, furnished "as is", without technical
 * support, and with no warranty, express or implied, as to its usefulness for
 * any purpose.
 */

#include "explorerextensionconfig.h"

#include "common/shellextensionutils.h"
#include "syncenginetestutils.h"

#include "common/vfs.h"

#include <QFile>
#include <QJsonDocument>
#include <QLocalServer>
#include <QLocalSocket>
#include <QTemporaryDir>
#include <QTest>

#include <qt_windows.h>

#include <objbase.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <wrl/client.h>

using namespace OCC;
using namespace Qt::StringLiterals;
using Microsoft::WRL::ComPtr;

class TestExplorerExtension : public QObject
{
    Q_OBJECT

private:
    HMODULE _library = nullptr;

    template<typename Interface>
    ComPtr<Interface> create(const wchar_t *classId) const
    {
        auto id = CLSID{};
        auto text = std::wstring{L"{"} + classId + L"}";
        if (FAILED(CLSIDFromString(text.c_str(), &id))) {
            return {};
        }
        using GetClassObject = HRESULT(STDAPICALLTYPE *)(REFCLSID, REFIID, void **);
        const auto getClassObject = reinterpret_cast<GetClassObject>(GetProcAddress(_library, "DllGetClassObject"));
        auto factory = ComPtr<IClassFactory>{};
        auto result = ComPtr<Interface>{};
        if (!getClassObject || FAILED(getClassObject(id, IID_PPV_ARGS(&factory))) || FAILED(factory->CreateInstance(nullptr, IID_PPV_ARGS(&result)))) {
            return {};
        }
        return result;
    }

    static ComPtr<IShellItemArray> select(const QStringList &paths)
    {
        auto ids = std::vector<PIDLIST_ABSOLUTE>{};
        for (const auto &path : paths) {
            PIDLIST_ABSOLUTE id = nullptr;
            if (SUCCEEDED(SHParseDisplayName(reinterpret_cast<const wchar_t *>(QDir::toNativeSeparators(path).utf16()), nullptr, &id, 0, nullptr))) {
                ids.push_back(id);
            }
        }
        auto result = ComPtr<IShellItemArray>{};
        SHCreateShellItemArrayFromIDLists(static_cast<UINT>(ids.size()), const_cast<PCIDLIST_ABSOLUTE_ARRAY>(ids.data()), &result);
        for (const auto id : ids) {
            CoTaskMemFree(id);
        }
        return result;
    }

    static EXPCMDSTATE stateOf(const ComPtr<IExplorerCommand> &command, const QStringList &paths)
    {
        auto state = EXPCMDSTATE{ECS_DISABLED};
        return SUCCEEDED(command->GetState(select(paths).Get(), TRUE, &state)) ? state : ECS_DISABLED;
    }

    /** The item that Explorer carries out when these files are dropped on the folder. */
    UINT defaultOfDrop(const QStringList &paths, const QString &folder) const
    {
        const auto handler = create<IShellExtInit>(EXPLORER_EXTENSION_DROP_CLASS_ID);
        auto menuHandler = ComPtr<IContextMenu>{};
        if (!handler || FAILED(handler.As(&menuHandler))) {
            return 0;
        }
        auto data = ComPtr<IDataObject>{};
        if (FAILED(select(paths)->BindToHandler(nullptr, BHID_DataObject, IID_PPV_ARGS(&data)))) {
            return 0;
        }
        PIDLIST_ABSOLUTE target = nullptr;
        if (FAILED(SHParseDisplayName(reinterpret_cast<const wchar_t *>(QDir::toNativeSeparators(folder).utf16()), nullptr, &target, 0, nullptr))) {
            return 0;
        }
        handler->Initialize(target, data.Get(), nullptr);
        CoTaskMemFree(target);

        const auto menu = CreatePopupMenu();
        AppendMenuW(menu, MF_STRING, 1, L"Copiar aqui");
        AppendMenuW(menu, MF_STRING, 2, L"Mover para aqui");
        SetMenuDefaultItem(menu, 2, FALSE);
        menuHandler->QueryContextMenu(menu, 0, 10, 20, CMF_NORMAL);
        const auto chosen = GetMenuDefaultItem(menu, FALSE, 0);
        DestroyMenu(menu);
        return chosen;
    }

    static void connectToWindows(FakeFolder &folder)
    {
        folder.switchToVfs(QSharedPointer<Vfs>(createVfsFromPlugin(Vfs::WindowsCfApi).release()));
    }

    static void addFiles(FakeFolder &fakeFolder)
    {
        for (const auto &folder : {u"Lixeira"_s, u"Processos"_s, u"Processos/Lixeira"_s}) {
            fakeFolder.localModifier().mkdir(folder);
            fakeFolder.localModifier().insert(folder + u"/1.txt"_s);
        }
        fakeFolder.localModifier().insert(u"Lixeira/Certidão \"A\".txt"_s.remove(u'"'));
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)));
        const auto path = QDir::toNativeSeparators(QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral(EXPLORER_EXTENSION_LIBRARY)));
        _library = LoadLibraryW(reinterpret_cast<const wchar_t *>(path.utf16()));
        QVERIFY2(_library, qPrintable(path));
    }

    void theNameOfTheServerIsTheSame()
    {
        const auto expected = QString{u"\\\\.\\pipe\\"_s + VfsShellExtensions::serverNameForApplicationNameDefault()};
        QCOMPARE(QString::fromWCharArray(EXPLORER_EXTENSION_PIPE), expected);
    }

    void theCommandsAreOnlyInTheTrashFolder()
    {
        auto fakeFolder = FakeFolder{FileInfo{}};
        connectToWindows(fakeFolder);
        addFiles(fakeFolder);
        QVERIFY(fakeFolder.syncOnce());
        const auto root = fakeFolder.localPath();

        for (const auto &classId : {EXPLORER_EXTENSION_RESTORE_CLASS_ID, EXPLORER_EXTENSION_DELETE_CLASS_ID}) {
            const auto command = create<IExplorerCommand>(classId);
            QVERIFY(command);
            QCOMPARE(stateOf(command, {root + u"Lixeira/1.txt"_s}), ECS_ENABLED);
            QCOMPARE(stateOf(command, {root + u"Lixeira/1.txt"_s, root + u"Lixeira/Certidão A.txt"_s}), ECS_ENABLED);
            QCOMPARE(stateOf(command, {root + u"Processos/1.txt"_s}), ECS_HIDDEN);
            QCOMPARE(stateOf(command, {root + u"Processos/Lixeira/1.txt"_s}), ECS_HIDDEN);
            QCOMPARE(stateOf(command, {root + u"Lixeira"_s}), ECS_HIDDEN);
        }

        const auto outside = QTemporaryDir{};
        QVERIFY(QDir(outside.path()).mkdir(u"Lixeira"_s));
        auto file = QFile{outside.filePath(u"Lixeira/1.txt"_s)};
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();
        QCOMPARE(stateOf(create<IExplorerCommand>(EXPLORER_EXTENSION_RESTORE_CLASS_ID), {file.fileName()}), ECS_HIDDEN);
    }

    void theRequestReachesTheClient()
    {
        auto fakeFolder = FakeFolder{FileInfo{}};
        connectToWindows(fakeFolder);
        addFiles(fakeFolder);
        QVERIFY(fakeFolder.syncOnce());
        const auto files = QStringList{fakeFolder.localPath() + u"Lixeira/1.txt"_s, fakeFolder.localPath() + u"Lixeira/Certidão A.txt"_s};

        auto server = QLocalServer{};
        QVERIFY(server.listen(VfsShellExtensions::serverNameForApplicationNameDefault()));
        const auto command = create<IExplorerCommand>(EXPLORER_EXTENSION_DELETE_CLASS_ID);
        QVERIFY(SUCCEEDED(command->Invoke(select(files).Get(), nullptr)));
        QTRY_VERIFY(server.hasPendingConnections());
        const auto socket = server.nextPendingConnection();
        auto received = QByteArray{};
        QTRY_VERIFY((received += socket->readAll()).endsWith("]}}"));
        const auto message = QJsonDocument::fromJson(received).toVariant().toMap();
        QVERIFY(VfsShellExtensions::Protocol::validateProtocolVersion(message));
        const auto request = message.value(QLatin1String(VfsShellExtensions::Protocol::TrashRequestKey)).toMap();
        QCOMPARE(request.value(QLatin1String(VfsShellExtensions::Protocol::TrashRequestActionKey)).toString(), u"delete"_s);
        auto paths = QStringList{};
        for (const auto &path : request.value(QLatin1String(VfsShellExtensions::Protocol::TrashRequestPathsKey)).toStringList()) {
            paths.append(QDir::fromNativeSeparators(path));
        }
        QCOMPARE(paths, files);
        socket->disconnectFromServer();
        QTest::qWait(200);
    }

    void whatComesFromTheComputerIsCopied()
    {
        auto fakeFolder = FakeFolder{FileInfo{}};
        connectToWindows(fakeFolder);
        addFiles(fakeFolder);
        QVERIFY(fakeFolder.syncOnce());
        const auto root = fakeFolder.localPath();
        const auto outside = QTemporaryDir{};
        QVERIFY(QDir(outside.path()).mkdir(u"Pasta"_s));
        auto file = QFile{outside.filePath(u"Pasta/1.txt"_s)};
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();

        const auto copy = 1U;
        const auto move = 2U;
        QCOMPARE(defaultOfDrop({file.fileName()}, root + u"Processos"_s), copy);
        QCOMPARE(defaultOfDrop({outside.filePath(u"Pasta"_s)}, root + u"Processos"_s), copy);
        QCOMPARE(defaultOfDrop({root + u"Processos/1.txt"_s}, root + u"Processos/Lixeira"_s), move);
        QCOMPARE(defaultOfDrop({root + u"Processos/Lixeira"_s}, root + u"Lixeira"_s), move);
        QCOMPARE(defaultOfDrop({file.fileName()}, outside.path()), move);
        QCOMPARE(defaultOfDrop({root + u"Processos/1.txt"_s}, outside.path()), move);
    }
};

QTEST_GUILESS_MAIN(TestExplorerExtension)
#include "testexplorerextension.moc"
