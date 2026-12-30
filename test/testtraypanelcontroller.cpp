/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: CC0-1.0
 *
 * This software is in the public domain, furnished "as is", without technical
 * support, and with no warranty, express or implied, as to its usefulness for
 * any purpose.
 */

#include "tray/traypanelcontroller.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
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

    void theDeletedFilesAreShownWhereTheyWere()
    {
        using Kind = RecentFile::Kind;
        const auto moved = [](const QString &from, const QString &to) {
            auto result = item(CSYNC_INSTRUCTION_RENAME, SyncFileItem::Down);
            result._file = from;
            result._originalFile = from;
            result._renameTarget = to;
            return TrayPanelController::recentFileOf(result);
        };
        const auto original = QStringLiteral("Processos/Ana/a.pdf");
        const auto deleted = QStringLiteral("Lixeira/a.pdf");
        QCOMPARE(moved(original, deleted), std::make_pair(original, Kind::Deleted));
        QCOMPARE(moved(deleted, original), std::make_pair(original, Kind::Received));
        QVERIFY(!moved(deleted, QStringLiteral("Lixeira/a (excluído em 23-12 às 15h02).pdf")));

        auto inside = item(CSYNC_INSTRUCTION_NEW, SyncFileItem::Down);
        inside._file = deleted;
        QVERIFY(!TrayPanelController::recentFileOf(inside));
        inside._instruction = CSYNC_INSTRUCTION_REMOVE;
        QVERIFY(!TrayPanelController::recentFileOf(inside));
        inside._file = original;
        QCOMPARE(TrayPanelController::recentFileOf(inside), std::make_pair(original, Kind::Deleted));
    }

    void theTrashIsTheFolderOfTheComputer()
    {
        const auto dir = QTemporaryDir{};
        QVERIFY(dir.isValid());
        const auto first = QString{dir.path() + QStringLiteral("/um/")};
        const auto second = QString{dir.path() + QStringLiteral("/dois/")};
        QVERIFY(QDir{}.mkpath(first));
        QVERIFY(TrayPanelController::trashPath({}).isEmpty());
        QVERIFY(TrayPanelController::trashPath({first, second}).isEmpty());

        // A file with the name is not the folder.
        auto file = QFile{QString{first + QStringLiteral("Lixeira")}};
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();
        QVERIFY(TrayPanelController::trashPath({first}).isEmpty());

        QVERIFY(QDir{}.mkpath(second + QStringLiteral("Lixeira")));
        QCOMPARE(TrayPanelController::trashPath({first, second}), QString{second + QStringLiteral("Lixeira")});
    }

    void theHubOpensOnThePageOfWhoIsSignedIn()
    {
        const auto expected = QUrl{QStringLiteral("https://pimhub.app.br/painel/")};
        QCOMPARE(TrayPanelController::hubUrl(QUrl{QStringLiteral("https://pimhub.app.br")}), expected);
        QCOMPARE(TrayPanelController::hubUrl(QUrl{QStringLiteral("https://pimhub.app.br/")}), expected);
    }

    void theTrashIsAlsoAPageOfTheSite()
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
