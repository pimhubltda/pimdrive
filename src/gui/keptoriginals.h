/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QThreadPool>
#include <QTimer>

#include <memory>

namespace OCC
{

/**
 * @brief Gives back to its folder what the user moved from there into the synchronization folder.
 *
 * What the user puts in the synchronization folder is a copy, but Explorer moves what comes from the same disk. The desktop.ini of CopyOnDrop
 * asks it for a copy, and Windows 11 26H2 does not read that. Windows does not tell either: the cloud files API is silent about a file that
 * was not in the cloud, and the notifications of the shell come without names when there are many files.
 *
 * The change journal of the disk has the folder that each file came from, also for a user who is not an administrator. This reads it when
 * something changes in the synchronization folder, and copies the file or the folder back. Nothing in the synchronization folder changes,
 * and nothing that is already in the other folder is replaced.
 * @ingroup gui
 */
class KeptOriginals : public QObject
{
    Q_OBJECT

public:
    /**
     * @param localPath Absolute path of the synchronization folder.
     * @param ignoredFolders What comes from there stays moved. The programs keep in them the files that they are still making.
     */
    explicit KeptOriginals(const QString &localPath, const QStringList &ignoredFolders = foldersOfPrograms(), QObject *parent = nullptr);
    ~KeptOriginals() override;

    /** @brief Something changed in the synchronization folder. */
    void check();

    [[nodiscard]] static QStringList foldersOfPrograms();

Q_SIGNALS:
    void kept(const QString &original);
    void failed(const QString &original);

private:
    class Journal;

    void read();

    QTimer _soon;
    QTimer _whenIdle;
    /** One thread: the journal is only for it. */
    QThreadPool _pool;
    std::unique_ptr<Journal> _journal;
};

}
