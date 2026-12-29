/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: CC0-1.0
 *
 * This software is in the public domain, furnished "as is", without technical
 * support, and with no warranty, express or implied, as to its usefulness for
 * any purpose.
 */

#include "explorerstatus.h"

#include "syncenginetestutils.h"

#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <shlobj.h>
#endif

using namespace OCC;
using namespace Qt::StringLiterals;

class TestExplorerStatus : public QObject
{
    Q_OBJECT

    static SyncFileItem item(const QString &file, const SyncInstructions instruction = CSYNC_INSTRUCTION_NEW, const QString &renameTarget = {})
    {
        auto result = SyncFileItem{};
        result._file = file;
        result._instruction = instruction;
        result._renameTarget = renameTarget;
        return result;
    }

    static QStringList sorted(QStringList paths)
    {
        paths.sort();
        return paths;
    }

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
    }

    void showsTheFileAtOnceAndTheFoldersAtTheEnd()
    {
        auto status = ExplorerStatus{u"/home/ana/PIMDrive/"_s};
        auto spy = QSignalSpy{&status, &ExplorerStatus::refreshed};

        status.itemCompleted(item(u"Processos/Ana/Petição.pdf"_s));
        QTRY_COMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0).toStringList(), QStringList{u"/home/ana/PIMDrive/Processos/Ana/Petição.pdf"_s});
        QVERIFY(spy.at(0).at(1).toStringList().isEmpty());

        status.syncFinished();
        QTRY_COMPARE(spy.count(), 2);
        QCOMPARE(sorted(spy.at(1).at(0).toStringList()),
                 (QStringList{u"/home/ana/PIMDrive"_s, u"/home/ana/PIMDrive/Processos"_s, u"/home/ana/PIMDrive/Processos/Ana"_s}));

        // Nothing else changed.
        status.syncFinished();
        QTest::qWait(400);
        QCOMPARE(spy.count(), 2);
    }

    void showsAFileOfTheFirstFolder()
    {
        auto status = ExplorerStatus{u"/home/ana/PIMDrive"_s};
        auto spy = QSignalSpy{&status, &ExplorerStatus::refreshed};
        status.itemCompleted(item(u"download.pdf"_s, CSYNC_INSTRUCTION_UPDATE_METADATA));
        status.syncFinished();
        QTRY_COMPARE(spy.count(), 1);
        QCOMPARE(sorted(spy.at(0).at(0).toStringList()), (QStringList{u"/home/ana/PIMDrive"_s, u"/home/ana/PIMDrive/download.pdf"_s}));
    }

    void showsBothFoldersOfWhatMoved()
    {
        auto status = ExplorerStatus{u"/home/ana/PIMDrive"_s};
        auto spy = QSignalSpy{&status, &ExplorerStatus::refreshed};
        status.itemCompleted(item(u"A/1.pdf"_s, CSYNC_INSTRUCTION_RENAME, u"B/2.pdf"_s));
        status.syncFinished();
        QTRY_COMPARE(spy.count(), 1);
        QCOMPARE(sorted(spy.at(0).at(0).toStringList()),
                 (QStringList{u"/home/ana/PIMDrive"_s, u"/home/ana/PIMDrive/A"_s, u"/home/ana/PIMDrive/B"_s, u"/home/ana/PIMDrive/B/2.pdf"_s}));
    }

    // An empty folder gets its state after the item is completed.
    void showsANewFolderAgainAtTheEnd()
    {
        auto status = ExplorerStatus{u"/home/ana/PIMDrive"_s};
        auto spy = QSignalSpy{&status, &ExplorerStatus::refreshed};
        auto folder = item(u"Ana"_s);
        folder._type = ItemTypeDirectory;
        status.itemCompleted(folder);
        QTRY_COMPARE(spy.count(), 1);
        status.syncFinished();
        QTRY_COMPARE(spy.count(), 2);
        QCOMPARE(sorted(spy.at(1).at(0).toStringList()), (QStringList{u"/home/ana/PIMDrive"_s, u"/home/ana/PIMDrive/Ana"_s}));
    }

    void showsOnlyTheFoldersOfWhatWasRemoved()
    {
        auto status = ExplorerStatus{u"/home/ana/PIMDrive"_s};
        auto spy = QSignalSpy{&status, &ExplorerStatus::refreshed};
        status.itemCompleted(item(u"A/1.pdf"_s, CSYNC_INSTRUCTION_REMOVE));
        status.syncFinished();
        QTRY_COMPARE(spy.count(), 1);
        QCOMPARE(sorted(spy.at(0).at(0).toStringList()), (QStringList{u"/home/ana/PIMDrive"_s, u"/home/ana/PIMDrive/A"_s}));
    }

    void readsTheFolderWhenThereAreManyFiles()
    {
        auto status = ExplorerStatus{u"/home/ana/PIMDrive"_s};
        auto spy = QSignalSpy{&status, &ExplorerStatus::refreshed};
        for (auto i = 0; i < 300; ++i) {
            status.itemCompleted(item(u"A/%1.pdf"_s.arg(i)));
        }
        status.itemCompleted(item(u"B/1.pdf"_s));
        QTRY_COMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0).toStringList(), QStringList{u"/home/ana/PIMDrive/B/1.pdf"_s});
        QCOMPARE(spy.at(0).at(1).toStringList(), QStringList{u"/home/ana/PIMDrive/A"_s});
    }

    void showsTheFilesDuringALongSynchronization()
    {
        auto status = ExplorerStatus{u"/home/ana/PIMDrive"_s};
        auto spy = QSignalSpy{&status, &ExplorerStatus::refreshed};
        for (auto i = 0; i < 20; ++i) {
            status.itemCompleted(item(u"A/%1.pdf"_s.arg(i)));
            QTest::qWait(50);
        }
        QVERIFY(spy.count() >= 3);
    }

    void followsTheSynchronization()
    {
        auto fakeFolder = FakeFolder{FileInfo{}};
        auto status = ExplorerStatus{fakeFolder.localPath()};
        connect(&fakeFolder.syncEngine(), &SyncEngine::itemCompleted, &status, [&status](const SyncFileItemPtr &item) { status.itemCompleted(*item); });
        connect(&fakeFolder.syncEngine(), &SyncEngine::finished, &status, &ExplorerStatus::syncFinished);
        auto spy = QSignalSpy{&status, &ExplorerStatus::refreshed};
        const auto shown = [&spy, &fakeFolder] {
            auto result = QSet<QString>{};
            for (const auto &arguments : std::as_const(spy)) {
                for (const auto &path : arguments.at(0).toStringList()) {
                    result.insert(path.mid(fakeFolder.localPath().size()));
                }
            }
            return result;
        };

        // The computer sends it.
        fakeFolder.localModifier().mkdir(u"Processos"_s);
        fakeFolder.localModifier().insert(u"Processos/enviado.pdf"_s);
        QVERIFY(fakeFolder.syncOnce());
        QTRY_VERIFY(shown().contains(u"Processos/enviado.pdf"_s) && shown().contains(u"Processos"_s));

        // The user changes it.
        spy.clear();
        fakeFolder.localModifier().appendByte(u"Processos/enviado.pdf"_s);
        QVERIFY(fakeFolder.syncOnce());
        QTRY_VERIFY(shown().contains(u"Processos/enviado.pdf"_s) && shown().contains(u"Processos"_s));

        // It comes from the server.
        spy.clear();
        fakeFolder.remoteModifier().insert(u"Processos/recebido.pdf"_s);
        QVERIFY(fakeFolder.syncOnce());
        QTRY_VERIFY(shown().contains(u"Processos/recebido.pdf"_s) && shown().contains(u"Processos"_s));

        // The server only gives it another date.
        spy.clear();
        fakeFolder.remoteModifier().setModTime(u"Processos/enviado.pdf"_s, QDateTime::currentDateTimeUtc().addDays(-2));
        QVERIFY(fakeFolder.syncOnce());
        QTRY_VERIFY(shown().contains(u"Processos/enviado.pdf"_s));

        // There is nothing to show.
        QTest::qWait(400);
        spy.clear();
        QVERIFY(fakeFolder.syncOnce());
        QTest::qWait(400);
        QCOMPARE(spy.count(), 0);
    }

#ifdef Q_OS_WIN
    void windowsGetsTheNotices()
    {
        static auto received = QStringList{};
        received.clear();
        auto folder = QTemporaryDir{};
        QVERIFY(folder.isValid());
        const auto root = QString{QFileInfo{folder.path()}.canonicalFilePath() + u"/PIMDrive"_s};
        QVERIFY(QDir{}.mkpath(root + u"/Área"_s));
        auto file = QFile{root + u"/Área/Petição.pdf"_s};
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();

        // What an open window of Explorer registers.
        constexpr auto message = WM_USER + 1;
        const auto procedure = [](HWND window, UINT id, WPARAM wParam, LPARAM lParam) -> LRESULT {
            if (id != message) {
                return DefWindowProcW(window, id, wParam, lParam);
            }
            PIDLIST_ABSOLUTE *items = nullptr;
            LONG event = 0;
            if (const auto lock = SHChangeNotification_Lock(reinterpret_cast<HANDLE>(wParam), static_cast<DWORD>(lParam), &items, &event)) {
                wchar_t path[MAX_PATH] = {};
                if (event == SHCNE_UPDATEITEM && items && items[0] && SHGetPathFromIDListW(items[0], path)) {
                    received.append(QDir::fromNativeSeparators(QString::fromWCharArray(path)));
                }
                SHChangeNotification_Unlock(lock);
            }
            return 0;
        };
        auto windowClass = WNDCLASSW{};
        windowClass.lpfnWndProc = procedure;
        windowClass.hInstance = GetModuleHandleW(nullptr);
        windowClass.lpszClassName = L"ExplorerStatusTest";
        QVERIFY(RegisterClassW(&windowClass));
        const auto window = CreateWindowW(windowClass.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, windowClass.hInstance, nullptr);
        QVERIFY(window);
        const auto list = ILCreateFromPathW(QDir::toNativeSeparators(root).toStdWString().c_str());
        QVERIFY(list);
        const auto entry = SHChangeNotifyEntry{list, TRUE};
        const auto registration = SHChangeNotifyRegister(window, SHCNRF_ShellLevel | SHCNRF_NewDelivery, SHCNE_ALLEVENTS, message, 1, &entry);
        QVERIFY(registration);

        auto status = ExplorerStatus{root + u'/'};
        status.itemCompleted(item(u"Área/Petição.pdf"_s));
        status.syncFinished();
        QTRY_VERIFY_WITH_TIMEOUT(received.contains(root + u"/Área/Petição.pdf"_s) && received.contains(root + u"/Área"_s), 10000);

        SHChangeNotifyDeregister(registration);
        ILFree(list);
        DestroyWindow(window);
    }
#endif
};

QTEST_GUILESS_MAIN(TestExplorerStatus)
#include "testexplorerstatus.moc"
