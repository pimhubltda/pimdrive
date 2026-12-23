/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: CC0-1.0
 *
 * This software is in the public domain, furnished "as is", without technical
 * support, and with no warranty, express or implied, as to its usefulness for
 * any purpose.
 */

#include "tray/traypanel.h"

#include <QAbstractButton>
#include <QSignalSpy>
#include <QTest>

#include <memory>

using namespace OCC;

class TestTrayPanel : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<TrayPanel> _panel;

    static TrayPanelState stateWithFiles(const int count)
    {
        auto state = TrayPanelState{};
        state.statusText = QStringLiteral("Tudo sincronizado");
        state.hasLocalFolder = true;
        state.syncControl = TrayPanelState::SyncControl::Pause;
        for (auto i = 0; i < count; ++i) {
            state.files.append({QStringLiteral("/PIMDrive"), QStringLiteral("Processos/Cliente/%1.pdf").arg(i),
                RecentFile::Kind::Received, QDateTime::currentDateTime()});
        }
        return state;
    }

    [[nodiscard]] QAbstractButton *button(const QString &textStart) const
    {
        const auto buttons = _panel->findChildren<QAbstractButton *>();
        for (const auto candidate : buttons) {
            if (candidate->isVisibleTo(_panel.get()) && candidate->text().startsWith(textStart)) {
                return candidate;
            }
        }
        return nullptr;
    }

    void show(const TrayPanelState &state)
    {
        _panel->setState(state);
        _panel->show();
        QVERIFY(QTest::qWaitForWindowExposed(_panel.get()));
    }

private Q_SLOTS:
    void init()
    {
        _panel = std::make_unique<TrayPanel>(QStringLiteral("PIMDrive"), QIcon{});
    }

    void showsAsManyFilesAsFit()
    {
        show(stateWithFiles(TrayPanel::maximumFiles + 2));
        QVERIFY(button(QStringLiteral("%1.pdf").arg(TrayPanel::maximumFiles - 1)));
        QVERIFY(!button(QStringLiteral("%1.pdf").arg(TrayPanel::maximumFiles)));
        const auto fullSize = _panel->size();

        _panel->setState(stateWithFiles(1));
        QVERIFY(!button(QStringLiteral("1.pdf")));
        QCOMPARE(_panel->width(), fullSize.width());
        QVERIFY(_panel->height() < fullSize.height());
    }

    void theNameOpensTheFileAndTheClientOpensTheFolder()
    {
        show(stateWithFiles(1));
        auto fileOpened = QSignalSpy{_panel.get(), &TrayPanel::openFileRequested};
        auto placeOpened = QSignalSpy{_panel.get(), &TrayPanel::openPlaceRequested};
        const auto row = button(QStringLiteral("0.pdf"));
        QVERIFY(row);

        QTest::mouseClick(row, Qt::LeftButton, {}, QPoint{80, 20});
        QCOMPARE(fileOpened.count(), 1);
        QCOMPARE(fileOpened.constFirst().constFirst().toString(), QStringLiteral("/PIMDrive/Processos/Cliente/0.pdf"));
        QCOMPARE(placeOpened.count(), 0);

        const auto verbWidth = QFontMetrics{[row] { auto font = row->font(); font.setPixelSize(12); return font; }()}
            .horizontalAdvance(QStringLiteral("Recebido em "));
        QTest::mouseClick(row, Qt::LeftButton, {}, QPoint{16 + 38 + 14 + verbWidth + 5, 39});
        QCOMPARE(placeOpened.count(), 1);
        QCOMPARE(placeOpened.constFirst().constFirst().toString(), QStringLiteral("/PIMDrive/Processos/Cliente"));
        QCOMPARE(fileOpened.count(), 1);
    }

    void aFolderOpensToo()
    {
        auto state = stateWithFiles(0);
        state.files.append({QStringLiteral("/PIMDrive"), QStringLiteral("Processos/Cliente/Processo 1"), RecentFile::Kind::Updated, QDateTime::currentDateTime(), 1, true});
        show(state);
        auto opened = QSignalSpy{_panel.get(), &TrayPanel::openFileRequested};
        const auto row = button(QStringLiteral("Processo 1, Atualizado em Cliente"));
        QVERIFY(row);
        QTest::mouseClick(row, Qt::LeftButton, {}, QPoint{80, 20});
        QCOMPARE(opened.count(), 1);
        QCOMPARE(opened.constFirst().constFirst().toString(), QStringLiteral("/PIMDrive/Processos/Cliente/Processo 1"));
    }

    void theFileUnderAPressedButtonStays()
    {
        show(stateWithFiles(2));
        const auto row = button(QStringLiteral("0.pdf"));
        QVERIFY(row);
        QTest::mousePress(row, Qt::LeftButton, {}, QPoint{80, 20});
        auto changed = stateWithFiles(2);
        changed.files.swapItemsAt(0, 1);
        _panel->setState(changed);
        QVERIFY(row->text().startsWith(QStringLiteral("0.pdf")));
        QTest::mouseRelease(row, Qt::LeftButton, {}, QPoint{80, 20});
        _panel->setState(changed);
        QVERIFY(row->text().startsWith(QStringLiteral("1.pdf")));
    }

    void theTrashButtonAsksForTheTrash()
    {
        show(stateWithFiles(0));
        auto requested = QSignalSpy{_panel.get(), &TrayPanel::openTrashRequested};
        QTest::mouseClick(button(QStringLiteral("Lixeira")), Qt::LeftButton);
        QCOMPARE(requested.count(), 1);
    }

    void pausesAndResumes()
    {
        auto state = stateWithFiles(0);
        show(state);
        auto requested = QSignalSpy{_panel.get(), &TrayPanel::pauseRequested};
        QTest::mouseClick(button(QStringLiteral("Pausar")), Qt::LeftButton);
        QCOMPARE(requested.takeFirst().constFirst().toBool(), true);

        state.syncControl = TrayPanelState::SyncControl::Resume;
        _panel->setState(state);
        QTest::mouseClick(button(QStringLiteral("Retomar")), Qt::LeftButton);
        QCOMPARE(requested.takeFirst().constFirst().toBool(), false);

        state.syncControl = TrayPanelState::SyncControl::Unavailable;
        _panel->setState(state);
        QTest::mouseClick(button(QStringLiteral("Pausar")), Qt::LeftButton);
        QCOMPARE(requested.count(), 0);
    }

    void alertAndReconnectAppearOnlyWhenNeeded()
    {
        auto state = stateWithFiles(0);
        show(state);
        QVERIFY(!button(QStringLiteral("Conflitos")));
        QVERIFY(!button(QStringLiteral("Entrar")));

        const auto width = _panel->width();
        state.alertText = QStringLiteral("Conflitos de sincronização em arquivos com um aviso comprido demais para uma linha só");
        state.reconnectText = QStringLiteral("Entrar");
        _panel->setState(state);
        auto alert = QSignalSpy{_panel.get(), &TrayPanel::openAlertRequested};
        auto reconnect = QSignalSpy{_panel.get(), &TrayPanel::reconnectRequested};
        QTest::mouseClick(button(QStringLiteral("Conflitos")), Qt::LeftButton);
        QTest::mouseClick(button(QStringLiteral("Entrar")), Qt::LeftButton);
        QCOMPARE(alert.count(), 1);
        QCOMPARE(reconnect.count(), 1);
        QCOMPARE(_panel->width(), width);
    }

    void escapeCloses()
    {
        show(stateWithFiles(0));
        auto closed = QSignalSpy{_panel.get(), &TrayPanel::closed};
        QTest::keyClick(_panel.get(), Qt::Key_Escape);
        QCOMPARE(closed.count(), 1);
        QVERIFY(!_panel->isVisible());
    }
};

QTEST_MAIN(TestTrayPanel)
#include "testtraypanel.moc"
