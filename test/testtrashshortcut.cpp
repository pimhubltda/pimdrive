/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: CC0-1.0
 *
 * This software is in the public domain, furnished "as is", without technical
 * support, and with no warranty, express or implied, as to its usefulness for
 * any purpose.
 */

#include "trashshortcut.h"

#include "syncenginetestutils.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace OCC;
using namespace Qt::StringLiterals;

class TestTrashShortcut : public QObject
{
    Q_OBJECT

private:
    static QByteArray read(const QString &path)
    {
        auto file = QFile{path};
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
    }

private Q_SLOTS:
    void opensThePage()
    {
        const auto directory = QTemporaryDir{};
        const auto page = QUrl{u"https://pimhub.app.br/painel/pimdrive/?pasta=lixeira"_s};
        QVERIFY(TrashShortcut::write(directory.path(), page));

        const auto content = read(directory.filePath(u"Lixeira.url"_s));
        QVERIFY(content.startsWith("[InternetShortcut]\r\nURL=https://pimhub.app.br/painel/pimdrive/?pasta=lixeira\r\n"));
        QVERIFY(content.contains("shell32.dll\r\nIconIndex=31\r\n"));
    }

    void isCorrectedAndOtherwiseLeftAlone()
    {
        const auto directory = QTemporaryDir{};
        const auto path = directory.filePath(u"Lixeira.url"_s);
        QVERIFY(TrashShortcut::write(directory.path(), QUrl{u"https://old.example/"_s}));
        QVERIFY(TrashShortcut::write(directory.path(), QUrl{u"https://new.example/"_s}));
        QCOMPARE(read(path), TrashShortcut::content(QUrl{u"https://new.example/"_s}));

        // Nothing is written when nothing changes.
        QVERIFY(QFile::setPermissions(path, QFile::ReadOwner));
        QVERIFY(TrashShortcut::write(directory.path(), QUrl{u"https://new.example/"_s}));
        QVERIFY(QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner));

        QVERIFY(!TrashShortcut::write(directory.filePath(u"missing"_s), QUrl{u"https://new.example/"_s}));
        QCOMPARE(QDir(directory.path()).entryList(QDir::Files), QStringList{u"Lixeira.url"_s});
    }

    void staysOnTheComputer()
    {
        auto fakeFolder = FakeFolder{FileInfo{QString{}, {FileInfo{u"Processos"_s}}}};
        QVERIFY(TrashShortcut::write(fakeFolder.localPath(), QUrl{u"https://pimhub.app.br/"_s}));
        fakeFolder.localModifier().insert(u"Processos/Lixeira.url"_s);
        QVERIFY(fakeFolder.syncOnce());
        QVERIFY(!fakeFolder.currentRemoteState().find(u"Lixeira.url"_s));
        QVERIFY(QFile::exists(fakeFolder.localPath() + u"Lixeira.url"_s));
        // The same name inside a folder is a file of the user.
        QVERIFY(fakeFolder.currentRemoteState().find(u"Processos/Lixeira.url"_s));
    }
};

QTEST_GUILESS_MAIN(TestTrashShortcut)
#include "testtrashshortcut.moc"
