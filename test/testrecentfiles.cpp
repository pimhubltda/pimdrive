/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: CC0-1.0
 *
 * This software is in the public domain, furnished "as is", without technical
 * support, and with no warranty, express or implied, as to its usefulness for
 * any purpose.
 */

#include "tray/recentfiles.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace OCC;

class TestRecentFiles : public QObject
{
    Q_OBJECT

private:
    static RecentFile file(const QString &root, const QString &relativePath, const RecentFile::Kind kind = RecentFile::Kind::Received)
    {
        return {root, relativePath, kind, QDateTime::currentDateTime()};
    }

    static void createFile(const QString &root, const QString &relativePath)
    {
        const auto path = QDir(root).filePath(relativePath);
        QVERIFY(QDir{}.mkpath(QFileInfo(path).path()));
        auto created = QFile{path};
        QVERIFY(created.open(QIODevice::WriteOnly));
    }

    static QStringList paths(const QList<RecentFile> &files)
    {
        auto result = QStringList{};
        for (const auto &file : files) {
            result.append(file.relativePath);
        }
        return result;
    }

private Q_SLOTS:
    void place_data()
    {
        QTest::addColumn<QString>("relativePath");
        QTest::addColumn<QString>("name");
        QTest::addColumn<QString>("path");

        QTest::newRow("client folder") << "Processos/Cliente A/Autos.pdf" << "Cliente A" << "/PIMDrive/Processos/Cliente A";
        QTest::newRow("below the client folder") << "Processos/Cliente A/Documentos PIMZap/RG.pdf" << "Cliente A" << "/PIMDrive/Processos/Cliente A";
        QTest::newRow("directly in Processos") << "Processos/Leia.txt" << "Processos" << "/PIMDrive/Processos";
        QTest::newRow("another folder") << "Prompts/Modelos/Inicial.txt" << "Modelos" << "/PIMDrive/Prompts/Modelos";
        QTest::newRow("top of the synchronization folder") << "PIMDrive.txt" << "PIMDrive" << "/PIMDrive";
    }

    void place()
    {
        QFETCH(QString, relativePath);
        QFETCH(QString, name);
        QFETCH(QString, path);

        const auto place = file(QStringLiteral("/PIMDrive/"), relativePath).place();
        QCOMPARE(place.name, name);
        QCOMPARE(place.path, path);
    }

    void elapsedText_data()
    {
        QTest::addColumn<QDateTime>("when");
        QTest::addColumn<QString>("text");

        const auto at = [](const int year, const int month, const int day, const int hour, const int minute) {
            return QDateTime{QDate{year, month, day}, QTime{hour, minute}};
        };
        QTest::newRow("future clock") << at(2026, 12, 23, 10, 45) << "agora";
        QTest::newRow("now") << at(2026, 12, 23, 10, 42) << "agora";
        QTest::newRow("one minute") << at(2026, 12, 23, 10, 41) << QStringLiteral("há 1 minuto");
        QTest::newRow("minutes") << at(2026, 12, 23, 10, 37) << QStringLiteral("há 5 minutos");
        QTest::newRow("one hour") << at(2026, 12, 23, 9, 30) << QStringLiteral("há 1 hora");
        QTest::newRow("hours") << at(2026, 12, 23, 3, 0) << QStringLiteral("há 7 horas");
        QTest::newRow("last night") << at(2026, 12, 22, 23, 50) << QStringLiteral("há 10 horas");
        QTest::newRow("yesterday") << at(2026, 12, 22, 18, 5) << "ontem, 18:05";
        QTest::newRow("this year") << at(2026, 12, 1, 8, 0) << "01/12, 08:00";
        QTest::newRow("another year") << at(2025, 12, 1, 8, 0) << "01/12/2025";
    }

    void elapsedText()
    {
        QFETCH(QDateTime, when);
        QFETCH(QString, text);
        QCOMPARE(RecentFile::elapsedText(when, QDateTime{QDate{2026, 12, 23}, QTime{10, 42}}), text);
    }

    void newestFirstWithoutRepetition()
    {
        const auto directory = QTemporaryDir{};
        const auto root = directory.path();
        for (const auto &name : {"a.pdf", "b.pdf", "c.pdf"}) {
            createFile(root, QString::fromLatin1(name));
        }

        auto recent = RecentFiles{QString{}};
        auto changed = QSignalSpy{&recent, &RecentFiles::changed};
        recent.add(file(root, QStringLiteral("a.pdf")));
        recent.add(file(root, QStringLiteral("b.pdf")));
        recent.add(file(root, QStringLiteral("a.pdf"), RecentFile::Kind::Sent));
        recent.add(file(root, QStringLiteral("c.pdf")));
        recent.add(file(root, QString{}));

        QCOMPARE(paths(recent.latest(5)), (QStringList{"c.pdf", "a.pdf", "b.pdf"}));
        QCOMPARE(recent.latest(5).at(1).kind, RecentFile::Kind::Sent);
        QCOMPARE(paths(recent.latest(2)), (QStringList{"c.pdf", "a.pdf"}));
        QCOMPARE(changed.count(), 4);
    }

    void deletedFilesLeave()
    {
        const auto directory = QTemporaryDir{};
        const auto root = directory.path();
        const auto names = QStringList{"Processos/A/1.pdf", "Processos/A/2.pdf", "Processos/AB/3.pdf", "4.pdf"};
        auto recent = RecentFiles{QString{}};
        for (const auto &name : names) {
            createFile(root, name);
            recent.add(file(root, name));
        }

        // Deleted on the computer before the synchronization noticed it.
        QVERIFY(QFile::remove(QDir(root).filePath(QStringLiteral("4.pdf"))));
        QCOMPARE(paths(recent.latest(5)), (QStringList{"Processos/AB/3.pdf", "Processos/A/2.pdf", "Processos/A/1.pdf"}));

        // A deleted folder takes its files along, but not those of a folder with a similar name.
        recent.remove(root, QStringLiteral("Processos/A"));
        QCOMPARE(paths(recent.latest(5)), QStringList{"Processos/AB/3.pdf"});

        auto changed = QSignalSpy{&recent, &RecentFiles::changed};
        recent.remove(root, QStringLiteral("other.pdf"));
        QCOMPARE(changed.count(), 0);
    }

    void completeKeepsTheEntriesAndTheNewest()
    {
        const auto directory = QTemporaryDir{};
        auto recent = RecentFiles{QString{}};
        const auto now = QDateTime::currentDateTime();
        createFile(directory.path(), "a.pdf");
        recent.add({directory.path(), "a.pdf", RecentFile::Kind::Sent, now.addSecs(-30)});

        auto files = QList<RecentFile>{{directory.path(), "a.pdf", RecentFile::Kind::Updated, now.addDays(-2)}};
        for (auto number = 0; number < RecentFiles::maximumStoredFiles + 5; ++number) {
            const auto name = QStringLiteral("%1.pdf").arg(number);
            createFile(directory.path(), name);
            files.append({directory.path(), name, RecentFile::Kind::Updated, now.addSecs(-60 * number)});
        }
        recent.complete(files);

        const auto latest = recent.latest(100);
        QCOMPARE(latest.size(), RecentFiles::maximumStoredFiles);
        QCOMPARE(paths(latest.first(3)), (QStringList{"0.pdf", "a.pdf", "1.pdf"}));
        QCOMPARE(latest.at(1).kind, RecentFile::Kind::Sent);
        QCOMPARE(paths(latest).count("a.pdf"), 1);
        recent.clear();
        QVERIFY(recent.latest(100).isEmpty());
    }

    void filesOfAnOnlineFolder()
    {
        const auto directory = QTemporaryDir{};
        const auto root = directory.path();
        const auto storage = directory.filePath("lista.json");
        const auto folder = QStringLiteral("Processos/A/Processo 1");
        const auto now = QDateTime::currentDateTime();
        const auto online = [&](const QString &name, const int secondsAgo) {
            return RecentFile{root, folder + "/" + name, RecentFile::Kind::Received, now.addSecs(-secondsAgo)};
        };
        createFile(root, "local.pdf");
        {
            auto recent = RecentFiles{storage};
            recent.add({root, "local.pdf", RecentFile::Kind::Sent, now.addSecs(-20)});
            recent.setOnlineFiles(root, folder, {online("1.pdf", 10), online("2.pdf", 30)});
        }
        auto recent = RecentFiles{storage};
        // They are not on the computer, and stay in the list anyway.
        QCOMPARE(paths(recent.latest(5)), (QStringList{folder + "/1.pdf", "local.pdf", folder + "/2.pdf"}));

        // Documents joined into one: the pieces leave and the file is updated. Another folder is not touched.
        recent.setOnlineFiles(root, "Processos/A/Processo 2", {RecentFile{root, "Processos/A/Processo 2/3.pdf", RecentFile::Kind::Received, now.addSecs(-5)}});
        recent.setOnlineFiles(root, folder, {online("2.pdf", 0)});
        QCOMPARE(paths(recent.latest(5)), (QStringList{folder + "/2.pdf", "Processos/A/Processo 2/3.pdf", "local.pdf"}));
        QCOMPARE(recent.latest(1).constFirst().kind, RecentFile::Kind::Updated);

        // The same listing again changes nothing.
        recent.setOnlineFiles(root, folder, {online("2.pdf", 0)});
        QCOMPARE(recent.latest(1).constFirst().kind, RecentFile::Kind::Updated);

        // The folder was opened on the computer, and from then on its files come from the synchronization.
        recent.add({root, folder + "/2.pdf", RecentFile::Kind::Updated, now.addSecs(1)});
        QCOMPARE(paths(recent.latest(5)), (QStringList{"Processos/A/Processo 2/3.pdf", "local.pdf"}));
    }

    void deletionsStayAndAreGroupedByPlace()
    {
        const auto directory = QTemporaryDir{};
        const auto storage = directory.filePath("lista.json");
        const auto now = QDateTime::currentDateTime();
        {
            auto recent = RecentFiles{storage};
            for (const auto &name : {"Processos/Maria/X/1.pdf", "Processos/Maria/X/2.pdf", "Processos/Maria/Y/3.pdf"}) {
                recent.add({directory.path(), name, RecentFile::Kind::Deleted, now});
            }
            recent.add({directory.path(), "Prompts/prompt.txt", RecentFile::Kind::Deleted, now});
            // Received again: only a deletion with an entry of its own is forgotten.
            createFile(directory.path(), "1.pdf");
            recent.add({directory.path(), "1.pdf", RecentFile::Kind::Deleted, now});
            recent.add({directory.path(), "1.pdf", RecentFile::Kind::Received, now});
            // Much later, from the same place.
            recent.add({directory.path(), "Processos/Maria/X/4.pdf", RecentFile::Kind::Deleted, now.addSecs(600)});
        }

        const auto files = RecentFiles{storage}.latest(5);
        QCOMPARE(files.size(), 4);
        QCOMPARE(files.at(0).fileName(), QStringLiteral("4.pdf"));
        QCOMPARE(files.at(0).verb(), QStringLiteral("Excluído de"));
        QCOMPARE(files.at(1).fileName(), QStringLiteral("1.pdf"));
        QCOMPARE(files.at(1).kind, RecentFile::Kind::Received);
        QCOMPARE(files.at(2).fileName(), QStringLiteral("prompt.txt"));
        QCOMPARE(files.at(3).fileName(), QStringLiteral("3 arquivos"));
        QCOMPARE(files.at(3).verb(), QStringLiteral("Excluídos de"));
        QCOMPARE(files.at(3).place().name, QStringLiteral("Maria"));
    }

    void survivesARestart()
    {
        const auto directory = QTemporaryDir{};
        const auto root = directory.path();
        const auto storage = directory.filePath(QStringLiteral("recentes.json"));
        createFile(root, QStringLiteral("Petição.docx"));
        const auto when = QDateTime{QDate{2026, 12, 23}, QTime{10, 42}};
        {
            auto recent = RecentFiles{storage};
            recent.add({root, QStringLiteral("Petição.docx"), RecentFile::Kind::Updated, when});
        }

        const auto files = RecentFiles{storage}.latest(5);
        QCOMPARE(files.size(), 1);
        QCOMPARE(files.constFirst().fileName(), QStringLiteral("Petição.docx"));
        QCOMPARE(files.constFirst().kind, RecentFile::Kind::Updated);
        QCOMPARE(files.constFirst().when, when);
    }

    void ignoresADamagedStorage()
    {
        const auto directory = QTemporaryDir{};
        const auto storage = directory.filePath(QStringLiteral("recentes.json"));
        auto damaged = QFile{storage};
        QVERIFY(damaged.open(QIODevice::WriteOnly));
        damaged.write("[{\"root\":\"/x\"},{\"path\":");
        damaged.close();
        QVERIFY(RecentFiles{storage}.latest(5).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestRecentFiles)
#include "testrecentfiles.moc"
