/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "keptoriginals.h"

#include "logger.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

#include <qt_windows.h>

using namespace OCC;
using namespace Qt::StringLiterals;

class TestKeptOriginals : public QObject
{
    Q_OBJECT

    QTemporaryDir _home;
    QString _drive;
    QString _desktop;
    QString _programs;
    std::unique_ptr<KeptOriginals> _keptOriginals;

    static bool write(const QString &path, const QByteArray &content)
    {
        auto file = QFile{path};
        return file.open(QIODevice::WriteOnly) && file.write(content) == content.size();
    }

    static QByteArray read(const QString &path)
    {
        auto file = QFile{path};
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
    }

    /** What Explorer does in the same disk. */
    static bool move(const QString &from, const QString &to)
    {
        return MoveFileExW(QDir::toNativeSeparators(from).toStdWString().c_str(), QDir::toNativeSeparators(to).toStdWString().c_str(), 0);
    }

private Q_SLOTS:
    void initTestCase()
    {
        Logger::instance()->setLogFlush(true);
        Logger::instance()->setLogDebug(true);
        QStandardPaths::setTestModeEnabled(true);
        QVERIFY(_home.isValid());
    }

    void init()
    {
        const auto home = QString{_home.path() + u'/' + QString::fromLatin1(QTest::currentTestFunction())};
        _drive = home + u"/PIMDrive"_s;
        _desktop = home + u"/Área de Trabalho"_s;
        _programs = home + u"/AppData"_s;
        for (const auto &folder : QStringList{_drive + u"/Processos/Ana"_s, _drive + u"/Lixeira"_s, _desktop, _programs + u"/Temp"_s}) {
            QVERIFY(QDir{}.mkpath(folder));
        }
        _keptOriginals = std::make_unique<KeptOriginals>(_drive + u'/', QStringList{_programs});
        QTest::qWait(500);
    }

    void cleanup()
    {
        _keptOriginals.reset();
    }

    void testAFileThatIsMovedAlsoStays()
    {
        const auto original = QString{_desktop + u"/Petição.pdf"_s};
        QVERIFY(write(original, "conteúdo"));
        const auto date = QDateTime::currentDateTime().addDays(-40);
        {
            auto file = QFile{original};
            QVERIFY(file.open(QIODevice::ReadWrite));
            QVERIFY(file.setFileTime(date, QFileDevice::FileModificationTime));
            QVERIFY(file.setFileTime(date, QFileDevice::FileBirthTime));
        }
        auto kept = QSignalSpy{_keptOriginals.get(), &KeptOriginals::kept};
        const auto moved = QString{_drive + u"/Processos/Ana/Petição.pdf"_s};
        QVERIFY(move(original, moved));
        QVERIFY(!QFile::exists(original));
        _keptOriginals->check();
        QVERIFY(kept.wait(20000));
        QCOMPARE(read(original), QByteArray{"conteúdo"});
        QCOMPARE(read(moved), QByteArray{"conteúdo"});
        QCOMPARE(QFileInfo{original}.lastModified().toSecsSinceEpoch(), date.toSecsSinceEpoch());
        QCOMPARE(QFileInfo{original}.birthTime().toSecsSinceEpoch(), date.toSecsSinceEpoch());
        QCOMPARE(QDir{_desktop}.entryList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot), QStringList{u"Petição.pdf"_s});

        // The same file once more, with another name in the drive.
        QVERIFY(QFile::remove(moved));
        QVERIFY(move(original, _drive + u"/Petição.pdf"_s));
        _keptOriginals->check();
        QVERIFY(kept.wait(20000));
        QVERIFY(QFile::exists(original));
    }

    void testAFolderAndManyFiles()
    {
        const auto folder = QString{_desktop + u"/Documentos da Ana"_s};
        QVERIFY(QDir{}.mkpath(folder + u"/Laudos/2025"_s));
        QVERIFY(write(folder + u"/RG.pdf"_s, "1"));
        QVERIFY(write(folder + u"/Laudos/2025/Laudo.pdf"_s, "2"));
        QVERIFY(SetFileAttributesW(QDir::toNativeSeparators(QString{folder + u"/RG.pdf"_s}).toStdWString().c_str(), FILE_ATTRIBUTE_READONLY));
        constexpr auto count = 150;
        for (auto number = 0; number < count; ++number) {
            QVERIFY(write(_desktop + u"/%1.txt"_s.arg(number), QByteArray::number(number)));
        }
        auto kept = QSignalSpy{_keptOriginals.get(), &KeptOriginals::kept};
        QVERIFY(move(folder, _drive + u"/Processos/Ana/Documentos da Ana"_s));
        _keptOriginals->check();
        for (auto number = 0; number < count; ++number) {
            QVERIFY(move(_desktop + u"/%1.txt"_s.arg(number), _drive + u"/%1.txt"_s.arg(number)));
            _keptOriginals->check();
        }
        QTRY_COMPARE_WITH_TIMEOUT(kept.size(), count + 1, 60000);
        QCOMPARE(read(folder + u"/RG.pdf"_s), QByteArray{"1"});
        QVERIFY(!QFileInfo{folder + u"/RG.pdf"_s}.isWritable());
        QCOMPARE(read(folder + u"/Laudos/2025/Laudo.pdf"_s), QByteArray{"2"});
        for (auto number = 0; number < count; ++number) {
            QCOMPARE(read(_desktop + u"/%1.txt"_s.arg(number)), QByteArray::number(number));
            QVERIFY(QFile::exists(_drive + u"/%1.txt"_s.arg(number)));
        }
    }

    void testWhatStaysMoved()
    {
        auto kept = QSignalSpy{_keptOriginals.get(), &KeptOriginals::kept};
        // A program that makes its files in its own folder, and the user who deletes, organizes or takes a file out.
        for (const auto &path : QStringList{_programs + u"/Temp/1.txt"_s, _desktop + u"/2.txt"_s, _drive + u"/3.txt"_s, _drive + u"/4.txt"_s, _desktop + u"/5.txt"_s}) {
            QVERIFY(write(path, "1"));
        }
        QVERIFY(move(_programs + u"/Temp/1.txt"_s, _drive + u"/1.txt"_s));
        QVERIFY(move(_desktop + u"/2.txt"_s, _drive + u"/Lixeira/2.txt"_s));
        QVERIFY(move(_drive + u"/3.txt"_s, _drive + u"/Processos/3.txt"_s));
        QVERIFY(move(_drive + u"/4.txt"_s, _desktop + u"/4.txt"_s));
        QVERIFY(move(_desktop + u"/5.txt"_s, _programs + u"/5.txt"_s));
        _keptOriginals->check();
        QTest::qWait(4000);
        QCOMPARE(kept.size(), 0);
        for (const auto &path : QStringList{_programs + u"/Temp/1.txt"_s, _desktop + u"/2.txt"_s, _drive + u"/3.txt"_s, _drive + u"/4.txt"_s, _desktop + u"/5.txt"_s}) {
            QVERIFY2(!QFile::exists(path), qPrintable(path));
        }
    }

    void testNothingIsReplaced()
    {
        auto kept = QSignalSpy{_keptOriginals.get(), &KeptOriginals::kept};
        auto failed = QSignalSpy{_keptOriginals.get(), &KeptOriginals::failed};
        QVERIFY(write(_desktop + u"/1.txt"_s, "o que foi movido"));
        QVERIFY(move(_desktop + u"/1.txt"_s, _drive + u"/1.txt"_s));
        QVERIFY(write(_desktop + u"/1.txt"_s, "outro"));
        _keptOriginals->check();
        QTest::qWait(3000);
        QCOMPARE(kept.size() + failed.size(), 0);
        QCOMPARE(read(_desktop + u"/1.txt"_s), QByteArray{"outro"});
    }

    void testTheProgramCloses()
    {
        // In the middle of a big file.
        QVERIFY(write(_desktop + u"/audiência.mp4"_s, QByteArray(300 * 1024 * 1024, 'x')));
        QVERIFY(move(_desktop + u"/audiência.mp4"_s, _drive + u"/audiência.mp4"_s));
        _keptOriginals->check();
        QTest::qWait(260);
        auto timer = QElapsedTimer{};
        timer.start();
        _keptOriginals.reset();
        QVERIFY(timer.elapsed() < 10000);
        QCOMPARE(QFileInfo{_drive + u"/audiência.mp4"_s}.size(), 300 * 1024 * 1024);
        const auto left = QDir{_desktop}.entryList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
        QVERIFY(left.isEmpty() || left == QStringList{u"audiência.mp4"_s});
    }
};

QTEST_GUILESS_MAIN(TestKeptOriginals)
#include "testkeptoriginals.moc"
