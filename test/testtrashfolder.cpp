/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: CC0-1.0
 *
 * This software is in the public domain, furnished "as is", without technical
 * support, and with no warranty, express or implied, as to its usefulness for
 * any purpose.
 */

#include "trashfolder.h"

#include "filesystem.h"
#include "syncenginetestutils.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUrlQuery>

using namespace OCC;
using namespace Qt::StringLiterals;

namespace
{

bool write(const QString &path, const QByteArray &content)
{
    auto file = QFile{path};
    return file.open(QIODevice::WriteOnly) && file.write(content) == content.size();
}

void addDeletedFile(FakeFolder &fakeFolder, const QString &path)
{
    fakeFolder.remoteModifier().insert(path, 50);
    fakeFolder.remoteModifier().find(path)->permissions = RemotePermissions::fromServerString(QLatin1String("GV"));
}

/** The server with two deleted files, with the permissions that the Hub gives. */
void addDeletedFiles(FakeFolder &fakeFolder)
{
    auto &remote = fakeFolder.remoteModifier();
    remote.mkdir(u"Processos"_s);
    remote.mkdir(u"Processos/Ana"_s);
    remote.insert(u"Processos/Ana/Laudo.pdf"_s, 20);
    remote.mkdir(u"Lixeira"_s);
    remote.insert(u"Lixeira/Contrato.pdf"_s, 30);
    remote.insert(u"Lixeira/RG & CPF.pdf"_s, 40);
    const auto allow = [&remote](const QString &path, const char *permissions) {
        remote.find(path)->permissions = RemotePermissions::fromServerString(QLatin1String(permissions));
    };
    allow(u"Lixeira"_s, "GCK");
    allow(u"Lixeira/Contrato.pdf"_s, "GV");
    allow(u"Lixeira/RG & CPF.pdf"_s, "GV");
    allow(u"Processos"_s, "GC");
    allow(u"Processos/Ana"_s, "GDCK");
}

}

class TestTrashFolder : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void whatBelongsToTheFolder()
    {
        QVERIFY(TrashFolder::contains(u"Lixeira"_s));
        QVERIFY(TrashFolder::contains(u"Lixeira/a.pdf"_s));
        QVERIFY(!TrashFolder::contains(u"Lixeira antiga/a.pdf"_s));
        QVERIFY(!TrashFolder::contains(u"Processos/Lixeira/a.pdf"_s));
        QCOMPARE(TrashFolder::fileName(u"Lixeira/a.pdf"_s), u"a.pdf"_s);
        QCOMPARE(TrashFolder::fileName(u"Lixeira"_s), QString{});
        QCOMPARE(TrashFolder::fileName(u"Processos/a.pdf"_s), QString{});
        QCOMPARE(TrashFolder::question({u"a.pdf"_s}), u"Excluir \"a.pdf\" de vez?"_s);
        QCOMPARE(TrashFolder::question({u"a.pdf"_s, u"b.pdf"_s}), u"Excluir 2 arquivos de vez?"_s);
    }

    void onlyTheOldShortcutIsRemoved()
    {
        const auto directory = QTemporaryDir{};
        const auto path = directory.filePath(u"Lixeira.url"_s);
        TrashFolder::removeOldShortcut(directory.path());

        QVERIFY(write(path, "[InternetShortcut]\r\nURL=https://example.org/\r\n"));
        TrashFolder::removeOldShortcut(directory.path());
        QVERIFY(QFile::exists(path));

        QVERIFY(write(path, "[InternetShortcut]\r\nURL=https://pimhub.app.br/painel/pimdrive/?pasta=lixeira\r\nIconIndex=31\r\n"));
        TrashFolder::removeOldShortcut(directory.path());
        QVERIFY(!QFile::exists(path));
    }

#ifndef Q_OS_WIN
    // On Windows the files that the user may not change are read-only, and the test cannot delete them. The same with the
    // files of Windows itself: TestSyncCfApi::testWhatIsDeletedFromTheTrashFolderComesBack().
    void whatDisappearsFromTheFolderComesBack()
    {
        auto fakeFolder = FakeFolder{FileInfo{}};
        addDeletedFiles(fakeFolder);
        QVERIFY(fakeFolder.syncOnce());
        fakeFolder.localModifier().remove(u"Lixeira/Contrato.pdf"_s);
        auto spy = ItemCompletedSpy{fakeFolder};
        QVERIFY(fakeFolder.syncOnce());
        QVERIFY(fakeFolder.currentRemoteState().find(u"Lixeira/Contrato.pdf"_s));
        QVERIFY(fakeFolder.currentLocalState().find(u"Lixeira/Contrato.pdf"_s));
        // It is what the folder is for, and no problem to report.
        const auto item = spy.findItem(u"Lixeira/Contrato.pdf"_s);
        QCOMPARE(item->_status, SyncFileItem::Success);
        QCOMPARE(item->_errorString, QString{});

        // The whole folder too.
        fakeFolder.localModifier().remove(u"Lixeira"_s);
        QVERIFY(fakeFolder.syncOnce());
        QCOMPARE(fakeFolder.currentLocalState(), fakeFolder.currentRemoteState());
        QVERIFY(fakeFolder.currentRemoteState().find(u"Lixeira/RG & CPF.pdf"_s));
    }

    void asksAlsoWhenTheSynchronizationIsFaster()
    {
        auto fakeFolder = FakeFolder{FileInfo{}};
        addDeletedFiles(fakeFolder);
        QVERIFY(fakeFolder.syncOnce());

        auto trash = TrashFolder{fakeFolder.account(), fakeFolder.localPath(), u"/"_s};
        trash.setDelay(1500);
        connect(&fakeFolder.syncEngine(), &SyncEngine::itemCompleted, &trash, [&trash](const SyncFileItemPtr &item) {
            trash.noteSynchronized(*item);
        });
        auto asked = QSignalSpy{&trash, &TrashFolder::confirmationNeeded};

        // The user deletes it, and it is back before the question.
        const auto path = QString{fakeFolder.localPath() + u"Lixeira/Contrato.pdf"_s};
        fakeFolder.localModifier().remove(u"Lixeira/Contrato.pdf"_s);
        QVERIFY(trash.noteRemoved(u"Contrato.pdf"_s, 0));
        QVERIFY(fakeFolder.syncOnce());
        QVERIFY(QFile::exists(path));
        QVERIFY(asked.isEmpty());
        QVERIFY(asked.wait());
        QCOMPARE(asked.first().first().toStringList(), QStringList{u"Contrato.pdf"_s});

        // Deleted for good somewhere else: it disappears from the computer, and there is nothing to ask.
        asked.clear();
        fakeFolder.remoteModifier().remove(u"Lixeira/Contrato.pdf"_s);
        QVERIFY(fakeFolder.syncOnce());
        QVERIFY(!QFile::exists(path));
        QVERIFY(!trash.noteRemoved(u"Contrato.pdf"_s, 0));

        // Another file with the same name goes to the trash folder, and the user deletes it.
        addDeletedFile(fakeFolder, u"Lixeira/Contrato.pdf"_s);
        QVERIFY(fakeFolder.syncOnce());
        QVERIFY(QFile::exists(path));
        fakeFolder.localModifier().remove(u"Lixeira/Contrato.pdf"_s);
        QVERIFY(trash.noteRemoved(u"Contrato.pdf"_s, 0));
        QVERIFY(asked.wait());
        QCOMPARE(asked.first().first().toStringList(), QStringList{u"Contrato.pdf"_s});
    }

    void draggingMovesInBothDirections()
    {
        auto fakeFolder = FakeFolder{FileInfo{}};
        addDeletedFiles(fakeFolder);
        QVERIFY(fakeFolder.syncOnce());
        auto moves = QStringList{};
        fakeFolder.setServerOverride([&moves](QNetworkAccessManager::Operation, const QNetworkRequest &request, QIODevice *) -> QNetworkReply * {
            const auto verb = request.attribute(QNetworkRequest::CustomVerbAttribute).toByteArray();
            if (verb == "MOVE" || verb == "DELETE") {
                moves.append(QString::fromUtf8(verb));
            }
            return nullptr;
        });
        fakeFolder.localModifier().rename(u"Lixeira/Contrato.pdf"_s, u"Processos/Ana/Contrato.pdf"_s);
        QVERIFY(fakeFolder.syncOnce());
        fakeFolder.localModifier().rename(u"Processos/Ana/Laudo.pdf"_s, u"Lixeira/Laudo.pdf"_s);
        QVERIFY(fakeFolder.syncOnce());
        QCOMPARE(moves, (QStringList{u"MOVE"_s, u"MOVE"_s}));
        QVERIFY(fakeFolder.currentRemoteState().find(u"Processos/Ana/Contrato.pdf"_s));
        QVERIFY(fakeFolder.currentRemoteState().find(u"Lixeira/Laudo.pdf"_s));
        QCOMPARE(fakeFolder.currentLocalState(), fakeFolder.currentRemoteState());
    }

    void aFolderThatTheServerDoesNotMoveGoesBack()
    {
        auto fakeFolder = FakeFolder{FileInfo{}};
        addDeletedFiles(fakeFolder);
        auto &remote = fakeFolder.remoteModifier();
        remote.mkdir(u"Processos/Ana/Provas"_s);
        remote.insert(u"Processos/Ana/Provas/1.pdf"_s, 10);
        remote.mkdir(u"Outra"_s);
        QVERIFY(fakeFolder.syncOnce());
        fakeFolder.setServerOverride([&fakeFolder](QNetworkAccessManager::Operation operation, const QNetworkRequest &request, QIODevice *) -> QNetworkReply * {
            if (request.attribute(QNetworkRequest::CustomVerbAttribute).toByteArray() == "MOVE") {
                return new FakeErrorReply(operation, request, &fakeFolder.syncEngine(), 403);
            }
            return nullptr;
        });
        fakeFolder.localModifier().rename(u"Processos/Ana/Provas"_s, u"Outra/Provas"_s);
        auto spy = ItemCompletedSpy{fakeFolder};
        QVERIFY(!fakeFolder.syncOnce());
        QCOMPARE(spy.findItem(u"Outra/Provas"_s)->_httpErrorCode, quint16{403});
        QVERIFY(QFile::exists(fakeFolder.localPath() + u"Processos/Ana/Provas/1.pdf"_s));
        QVERIFY(!QFile::exists(fakeFolder.localPath() + u"Outra/Provas"_s));
        QVERIFY(fakeFolder.syncOnce());
        QCOMPARE(fakeFolder.currentLocalState(), fakeFolder.currentRemoteState());
        QVERIFY(fakeFolder.currentRemoteState().find(u"Processos/Ana/Provas/1.pdf"_s));
    }

#endif

    void asksTheServerForTheseFiles()
    {
        auto fakeFolder = FakeFolder{FileInfo{}};
        addDeletedFiles(fakeFolder);
        auto paths = QStringList{};
        auto bodies = QList<QByteArray>{};
        auto answer = QByteArray{"{\"ok\": true, \"n\": 1, \"mensagem\": \"\\\"RG & CPF.pdf\\\" voltou para onde estava.\"}"};
        fakeFolder.setServerOverride([&](QNetworkAccessManager::Operation operation, const QNetworkRequest &request, QIODevice *body) -> QNetworkReply * {
            if (!request.url().path().endsWith(u"/ocs/v2.php/apps/pimdrive/lixeira"_s)) {
                return nullptr;
            }
            paths.append(request.url().path());
            // The log reads it again.
            bodies.append(body->peek(body->size()));
            return new FakePayloadReply(operation, request, answer, &fakeFolder.syncEngine());
        });

        auto trash = TrashFolder{fakeFolder.account(), fakeFolder.localPath(), u"/"_s};
        auto finished = QSignalSpy{&trash, &TrashFolder::finished};
        trash.restore({u"RG & CPF.pdf"_s});
        QVERIFY(finished.wait());
        const auto id = [&fakeFolder](const QString &path) -> QByteArray {
            return "&id=" + QUrl::toPercentEncoding(QString::fromUtf8(fakeFolder.remoteModifier().find(path)->fileId));
        };
        QCOMPARE(bodies, QList<QByteArray>{QByteArray{"acao=restaurar" + id(u"Lixeira/RG & CPF.pdf"_s)}});
        QCOMPARE(finished.first().at(1).toBool(), true);
        QCOMPARE(finished.first().at(2).toString(), u"\"RG & CPF.pdf\" voltou para onde estava."_s);

        bodies.clear();
        finished.clear();
        answer = "{\"ok\": true, \"n\": 2, \"mensagem\": \"2 arquivos excluídos de vez.\"}";
        trash.deleteForGood({u"contrato.pdf"_s, u"RG & CPF.pdf"_s, u"outro.pdf"_s});
        QVERIFY(finished.wait());
        QCOMPARE(bodies.size(), 1);
        QVERIFY(bodies.first().startsWith("acao=excluir&id="));
        QCOMPARE(bodies.first().count("&id="), 2);

        // Nothing is asked of the server when the file is no longer there.
        bodies.clear();
        finished.clear();
        trash.deleteForGood({u"outro.pdf"_s});
        QVERIFY(finished.wait());
        QVERIFY(bodies.isEmpty());
        QCOMPARE(finished.first().at(1).toBool(), false);
        QCOMPARE(finished.first().at(2).toString(), u"Estes arquivos não estão mais na Lixeira."_s);

        // A refusal says why.
        finished.clear();
        answer = "{\"ok\": false, \"mensagem\": \"Entre de novo no PIMDrive com a sua conta do Hub.\"}";
        trash.restore({u"Contrato.pdf"_s});
        QVERIFY(finished.wait());
        QCOMPARE(finished.first().at(1).toBool(), false);
        QCOMPARE(finished.first().at(2).toString(), u"Entre de novo no PIMDrive com a sua conta do Hub."_s);
    }

    void asksOnceForWhatTheUserDeleted()
    {
        auto fakeFolder = FakeFolder{FileInfo{}};
        addDeletedFiles(fakeFolder);
        auto directory = QTemporaryDir{};
        QVERIFY(QDir(directory.path()).mkdir(u"Lixeira"_s));
        QVERIFY(write(directory.filePath(u"Lixeira/fica.pdf"_s), "x"));

        auto trash = TrashFolder{fakeFolder.account(), directory.path(), u"/"_s};
        trash.setDelay(50);
        trash.setMovedCheck([](const quint64 inode) {
            return inode == 7;
        });
        auto asked = QSignalSpy{&trash, &TrashFolder::confirmationNeeded};
        auto nothing = QSignalSpy{&trash, &TrashFolder::nothingToAsk};
        QVERIFY(trash.noteRemoved(u"a.pdf"_s, 5));
        QVERIFY(trash.noteRemoved(u"a.pdf"_s, 5));
        QVERIFY(trash.noteRemoved(u"b.pdf"_s, 0));
        QVERIFY(!trash.noteRemoved(u"arrastado.pdf"_s, 7));
        QVERIFY(trash.noteRemoved(u"fica.pdf"_s, 6));
        QVERIFY(asked.wait());
        QCOMPARE(asked.size(), 1);
        QCOMPARE(asked.first().first().toStringList(), (QStringList{u"a.pdf"_s, u"b.pdf"_s}));
        QVERIFY(nothing.isEmpty());

        // It is there again, dragged out, or the whole folder disappeared: no question, and the synchronization goes on.
        asked.clear();
        QVERIFY(trash.noteRemoved(u"fica.pdf"_s, 6));
        QVERIFY(nothing.wait());
        QVERIFY(!trash.noteRemoved(u"arrastado.pdf"_s, 7));
        QVERIFY(!asked.wait(300));
        QVERIFY(trash.noteRemoved(u"a.pdf"_s, 5));
        QVERIFY(QDir(directory.filePath(u"Lixeira"_s)).removeRecursively());
        QVERIFY(nothing.wait());
        QCOMPARE(nothing.size(), 2);
        QVERIFY(asked.isEmpty());

        // The user gave up: the file can come back.
        trash.keep();
        QCOMPARE(nothing.size(), 3);
    }

#ifdef Q_OS_WIN
    void knowsWhetherAFileWasMovedOrDeleted()
    {
        auto fakeFolder = FakeFolder{FileInfo{}};
        addDeletedFiles(fakeFolder);
        auto directory = QTemporaryDir{};
        QVERIFY(QDir(directory.path()).mkdir(u"Lixeira"_s));
        QVERIFY(QDir(directory.path()).mkdir(u"Processos"_s));
        const auto moved = directory.filePath(u"Lixeira/arrastado.pdf"_s);
        const auto deleted = directory.filePath(u"Lixeira/apagado.pdf"_s);
        QVERIFY(write(moved, "x"));
        QVERIFY(write(deleted, "y"));
        auto movedInode = quint64{0};
        auto deletedInode = quint64{0};
        QVERIFY(FileSystem::getInode(moved, &movedInode));
        QVERIFY(FileSystem::getInode(deleted, &deletedInode));

        auto trash = TrashFolder{fakeFolder.account(), directory.path(), u"/"_s};
        trash.setDelay(50);
        trash.rememberFiles();
        QVERIFY(QFile::rename(moved, directory.filePath(u"Processos/arrastado.pdf"_s)));
        QVERIFY(QFile::moveToTrash(deleted) || QFile::remove(deleted));
        // Another synchronization, before the program is told that they are gone.
        trash.rememberFiles();

        auto asked = QSignalSpy{&trash, &TrashFolder::confirmationNeeded};
        trash.noteRemoved(u"arrastado.pdf"_s, movedInode);
        trash.noteRemoved(u"apagado.pdf"_s, deletedInode);
        QVERIFY(asked.wait());
        QCOMPARE(asked.first().first().toStringList(), QStringList{u"apagado.pdf"_s});

        // Another file with that name, that the program does not know yet: it asks.
        asked.clear();
        trash.noteRemoved(u"arrastado.pdf"_s, movedInode + 1);
        QVERIFY(asked.wait());
        QCOMPARE(asked.first().first().toStringList(), QStringList{u"arrastado.pdf"_s});
    }
#endif
};

QTEST_GUILESS_MAIN(TestTrashFolder)
#include "testtrashfolder.moc"
