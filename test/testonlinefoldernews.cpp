/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: CC0-1.0
 *
 * This software is in the public domain, furnished "as is", without technical
 * support, and with no warranty, express or implied, as to its usefulness for
 * any purpose.
 */

#include "tray/onlinefoldernews.h"

#include "syncenginetestutils.h"
#include "tray/recentfiles.h"

#include <QSignalSpy>
#include <QTest>

using namespace OCC;
using namespace Qt::StringLiterals;

class TestOnlineFolderNews : public QObject
{
    Q_OBJECT

private:
    static constexpr auto folder = "Processos/Ana/Processo 1";

    static void arrive(FakeFolder &fakeFolder, const QString &path, const QDateTime &when)
    {
        if (!fakeFolder.remoteModifier().find(path)) {
            fakeFolder.remoteModifier().insert(path);
        }
        fakeFolder.remoteModifier().find(path, FileInfo::EtagsAction::Invalidate)->extraDavProperties =
            "<nc:upload_time>" + QByteArray::number(when.toSecsSinceEpoch()) + "</nc:upload_time>";
    }

    static QStringList names(const RecentFiles &recent)
    {
        auto result = QStringList{};
        for (const auto &file : recent.latest(5)) {
            result.append(file.relativePath.section(u'/', 2));
        }
        return result;
    }

private Q_SLOTS:
    void showsTheFilesThatArrived()
    {
        auto fakeFolder = FakeFolder{FileInfo{}};
        fakeFolder.remoteModifier().mkdir(u"Processos"_s);
        fakeFolder.remoteModifier().mkdir(u"Processos/Ana"_s);
        fakeFolder.remoteModifier().mkdir(QString::fromLatin1(folder));
        fakeFolder.remoteModifier().mkdir(u"Processos/Ana/Processo 1/Contratos"_s);
        const auto now = QDateTime::currentDateTime();
        arrive(fakeFolder, u"Processos/Ana/Processo 1/1.pdf"_s, now.addSecs(-60));
        arrive(fakeFolder, u"Processos/Ana/Processo 1/2.pdf"_s, now.addSecs(-30));
        arrive(fakeFolder, u"Processos/Ana/Processo 1/Contratos/3.pdf"_s, now.addSecs(-45));
        // Without the time of the arrival, nothing is known.
        fakeFolder.remoteModifier().insert(u"Processos/Ana/Processo 1/4.pdf"_s);

        auto listed = QStringList{};
        fakeFolder.setServerOverride([&listed](QNetworkAccessManager::Operation, const QNetworkRequest &request, QIODevice *) -> QNetworkReply * {
            listed.append(request.url().path().section(u'/', -1));
            return nullptr;
        });

        auto recent = RecentFiles{QString{}};
        auto news = OnlineFolderNews{&recent};
        news.setDelay(20);
        const auto look = [&] {
            // Several changes in a row are one request.
            for (auto i = 0; i < 3; ++i) {
                news.look(fakeFolder.account(), u"/PIMDrive/"_s, u"/"_s, QString::fromLatin1(folder));
            }
        };

        look();
        QTRY_COMPARE(names(recent), (QStringList{u"Processo 1/2.pdf"_s, u"Processo 1/Contratos/3.pdf"_s, u"Processo 1/1.pdf"_s}));
        QCOMPARE(listed, (QStringList{u"Processo 1"_s, u"Contratos"_s}));
        QCOMPARE(recent.latest(1).constFirst().kind, RecentFile::Kind::Received);
        QCOMPARE(recent.latest(1).constFirst().path(), u"/PIMDrive/Processos/Ana/Processo 1/2.pdf"_s);
        QCOMPARE(recent.latest(1).constFirst().place().name, u"Ana"_s);

        // One is replaced, another one leaves, and the inner folder did not change.
        listed.clear();
        arrive(fakeFolder, u"Processos/Ana/Processo 1/1.pdf"_s, now.addSecs(-5));
        fakeFolder.remoteModifier().remove(u"Processos/Ana/Processo 1/2.pdf"_s);
        look();
        QTRY_COMPARE(names(recent), (QStringList{u"Processo 1/1.pdf"_s, u"Processo 1/Contratos/3.pdf"_s}));
        QCOMPARE(recent.latest(1).constFirst().kind, RecentFile::Kind::Updated);
        QTest::qWait(100);
        QCOMPARE(listed, QStringList{u"Processo 1"_s});
    }

    void anErrorDoesNotStopTheNextOnes()
    {
        auto fakeFolder = FakeFolder{FileInfo{}};
        fakeFolder.remoteModifier().mkdir(u"A"_s);
        arrive(fakeFolder, u"A/1.pdf"_s, QDateTime::currentDateTime());
        auto recent = RecentFiles{QString{}};
        auto news = OnlineFolderNews{&recent};
        news.setDelay(0);
        news.look(fakeFolder.account(), u"/PIMDrive/"_s, u"/"_s, u"missing"_s);
        news.look(fakeFolder.account(), u"/PIMDrive/"_s, u"/"_s, u"A"_s);
        QTRY_COMPARE(recent.latest(5).size(), 1);
        QCOMPARE(recent.latest(5).constFirst().relativePath, u"A/1.pdf"_s);
    }
};

QTEST_GUILESS_MAIN(TestOnlineFolderNews)
#include "testonlinefoldernews.moc"
