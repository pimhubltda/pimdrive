/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "trashquestion.h"

#include "systray.h"
#include "theme.h"

#include <QMessageBox>
#include <QPointer>
#include <QPushButton>

namespace OCC::TrashQuestion
{

namespace
{

QPointer<QMessageBox> s_box;
QPointer<TrashFolder> s_trash;
QStringList s_names;

}

void ask(TrashFolder *trash, const QStringList &names)
{
    if (!trash || names.isEmpty()) {
        return;
    }
    if (s_box && s_trash == trash) {
        for (const auto &name : names) {
            if (!s_names.contains(name)) {
                s_names.append(name);
            }
        }
        s_box->setText(TrashFolder::question(s_names));
        s_box->raise();
        s_box->activateWindow();
        return;
    }
    if (s_box) {
        s_box->reject();
    }

    s_trash = trash;
    s_names = names;
    const auto box = new QMessageBox(QMessageBox::Warning, Theme::instance()->appNameGUI(), TrashFolder::question(names));
    s_box = box;
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setWindowModality(Qt::NonModal);
    // The question belongs to what the user just did in Explorer: it must not open behind it.
    box->setWindowFlag(Qt::WindowStaysOnTopHint);
    box->setInformativeText(QStringLiteral("Não dá para recuperar depois."));
    const auto confirm = box->addButton(QStringLiteral("Excluir de vez"), QMessageBox::DestructiveRole);
    const auto cancel = box->addButton(QStringLiteral("Cancelar"), QMessageBox::RejectRole);
    box->setDefaultButton(cancel);
    box->setEscapeButton(cancel);
    QObject::connect(confirm, &QAbstractButton::clicked, box, [] {
        if (s_trash) {
            s_trash->deleteForGood(s_names);
        }
    });
    // Also when the window is closed without an answer.
    QObject::connect(box, &QDialog::finished, trash, [trash, box, confirm] {
        if (box->clickedButton() != confirm) {
            trash->keep();
        }
    });
    box->show();
    box->raise();
    box->activateWindow();
}

void showResult(const TrashFolder::Action action, const bool success, const QString &message)
{
    // A file deleted for good just disappears from the folder.
    if (message.isEmpty() || (success && action == TrashFolder::Action::DeleteForGood)) {
        return;
    }
    if (const auto systray = Systray::instance()) {
        systray->showMessage(success ? QStringLiteral("Restaurado") : QStringLiteral("Lixeira"), message, success ? QSystemTrayIcon::Information : QSystemTrayIcon::Warning);
    }
}

}
