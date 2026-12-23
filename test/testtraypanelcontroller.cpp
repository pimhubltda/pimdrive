/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: CC0-1.0
 *
 * This software is in the public domain, furnished "as is", without technical
 * support, and with no warranty, express or implied, as to its usefulness for
 * any purpose.
 */

#include "tray/traypanelcontroller.h"

#include <QTest>

using namespace OCC;

class TestTrayPanelController : public QObject
{
    Q_OBJECT

private:
    static SyncFileItem item(const SyncInstructions instruction, const SyncFileItem::Direction direction)
    {
        auto result = SyncFileItem{};
        result._file = QStringLiteral("Processos/Cliente/Autos.pdf");
        result._type = ItemTypeFile;
        result._instruction = instruction;
        result._direction = direction;
        result._status = SyncFileItem::Success;
        return result;
    }

private Q_SLOTS:
    void kindFollowsWhatHappened()
    {
        using Kind = RecentFile::Kind;
        QCOMPARE(TrayPanelController::kindOf(item(CSYNC_INSTRUCTION_NEW, SyncFileItem::Up)), Kind::Sent);
        QCOMPARE(TrayPanelController::kindOf(item(CSYNC_INSTRUCTION_SYNC, SyncFileItem::Up)), Kind::Sent);
        QCOMPARE(TrayPanelController::kindOf(item(CSYNC_INSTRUCTION_NEW, SyncFileItem::Down)), Kind::Received);
        QCOMPARE(TrayPanelController::kindOf(item(CSYNC_INSTRUCTION_SYNC, SyncFileItem::Down)), Kind::Updated);
        QCOMPARE(TrayPanelController::kindOf(item(CSYNC_INSTRUCTION_RENAME, SyncFileItem::Up)), Kind::Renamed);
        QCOMPARE(TrayPanelController::kindOf(item(CSYNC_INSTRUCTION_REMOVE, SyncFileItem::Down)), Kind::Deleted);
    }

    void whatIsNotASynchronizedFileStaysOut()
    {
        auto folder = item(CSYNC_INSTRUCTION_NEW, SyncFileItem::Down);
        folder._type = ItemTypeDirectory;
        QVERIFY(!TrayPanelController::kindOf(folder));

        auto failed = item(CSYNC_INSTRUCTION_NEW, SyncFileItem::Up);
        failed._status = SyncFileItem::NormalError;
        QVERIFY(!TrayPanelController::kindOf(failed));

        auto madeAvailable = item(CSYNC_INSTRUCTION_SYNC, SyncFileItem::Down);
        madeAvailable._type = ItemTypeVirtualFileDownload;
        QVERIFY(!TrayPanelController::kindOf(madeAvailable));
        madeAvailable._type = ItemTypeVirtualFileDehydration;
        QVERIFY(!TrayPanelController::kindOf(madeAvailable));
    }

    void aFolderWithItsContentOnlineCounts()
    {
        using Kind = RecentFile::Kind;
        auto folder = item(CSYNC_INSTRUCTION_UPDATE_METADATA, SyncFileItem::Down);
        folder._type = ItemTypeVirtualDirectory;
        QCOMPARE(TrayPanelController::kindOfOnlineFolder(folder), Kind::Updated);
        folder._instruction = CSYNC_INSTRUCTION_NEW;
        QCOMPARE(TrayPanelController::kindOfOnlineFolder(folder), Kind::Received);
        QVERIFY(!TrayPanelController::kindOf(folder));

        folder._instruction = CSYNC_INSTRUCTION_UPDATE_VFS_METADATA;
        QVERIFY(!TrayPanelController::kindOfOnlineFolder(folder));
        folder._instruction = CSYNC_INSTRUCTION_NEW;
        folder._direction = SyncFileItem::Up;
        QVERIFY(!TrayPanelController::kindOfOnlineFolder(folder));

        // The files of an ordinary folder are announced one by one.
        auto ordinary = item(CSYNC_INSTRUCTION_UPDATE_METADATA, SyncFileItem::Down);
        ordinary._type = ItemTypeDirectory;
        QVERIFY(!TrayPanelController::kindOfOnlineFolder(ordinary));
    }

    void theTrashIsAPageOfTheSite()
    {
        const auto expected = QUrl{QStringLiteral("https://pimhub.app.br/painel/pimdrive/?pasta=lixeira")};
        QCOMPARE(TrayPanelController::trashUrl(QUrl{QStringLiteral("https://pimhub.app.br")}), expected);
        QCOMPARE(TrayPanelController::trashUrl(QUrl{QStringLiteral("https://pimhub.app.br/")}), expected);
    }

    void aNewOnlinePlaceholderCounts()
    {
        auto placeholder = item(CSYNC_INSTRUCTION_NEW, SyncFileItem::Down);
        placeholder._type = ItemTypeVirtualFile;
        QCOMPARE(TrayPanelController::kindOf(placeholder), RecentFile::Kind::Received);
    }
};

QTEST_GUILESS_MAIN(TestTrayPanelController)
#include "testtraypanelcontroller.moc"
