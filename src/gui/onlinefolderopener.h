/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>

namespace OCC
{

/**
 * @brief Has the system fetch what is in a folder whose content is only online.
 *
 * The synchronization does not look into such a folder. A file that the user drops on it, without opening it before,
 * would stay unnoticed there, and one that was moved would count as deleted where it was. The system fetches the content
 * when another program lists the folder: this program cannot ask for it, because it is the one that answers.
 * @ingroup gui
 */
class OnlineFolderOpener : public QObject
{
    Q_OBJECT

public:
    explicit OnlineFolderOpener(QObject *parent = nullptr);

    /**
     * @brief Opens the folders one after the other: the outer ones first.
     *
     * Does nothing when the last one is already being opened.
     */
    void open(const QStringList &folderPaths);

    [[nodiscard]] bool isBusy() const;

Q_SIGNALS:
    /** @brief No folder is being opened any more. */
    void finished();

private:
    void done(const QString &folderPath);

    QSet<QString> _folders;
};

}
