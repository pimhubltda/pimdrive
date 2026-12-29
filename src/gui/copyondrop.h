/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QString>
#include <QStringList>

namespace OCC
{

class SyncJournalDb;
class Vfs;

/**
 * @brief Has Explorer copy, and not move, what is dropped on the folders below the synchronization folder.
 *
 * On the same disk, Explorer moves, and the file of the user leaves the place where it was. A hidden desktop.ini with
 * DefaultDropEffect=1 in the folder changes that. The synchronization ignores the file (csync_exclude.cpp), and Windows has it
 * as excluded: a file that is not in the cloud makes Explorer show the folder, and the ones above it, as not synchronized.
 *
 * Explorer reads the desktop.ini when it shows a folder that has the system attribute, and that opens a folder that is only
 * online. So these get it only where there are few of them (MaxOnlineFolders). In the folder with the deleted files,
 * to drop is to delete: it stays as Windows has it.
 * @ingroup gui
 */
class CopyOnDrop
{
public:
    static constexpr auto MaxOnlineFolders = 20;

    /** @param localPath Absolute path of the synchronization folder, with a trailing slash. */
    CopyOnDrop(const QString &localPath, SyncJournalDb *journal, Vfs *vfs);

    /** @brief Every folder that the journal knows. */
    void prepareAll();

    /** @brief The items that changed. Nothing happens with those that are not folders. */
    void prepare(const QStringList &relativePaths);

    /** @brief A folder that Windows filled when the user opened it, and the folders directly in it. */
    void prepareWithFoldersIn(const QString &relativePath);

private:
    void prepareBelow(const QString &relativePath);
    void prepareFolder(const QString &relativePath);
    /** Prepares the folders directly in @p relativePath and returns the ones that are on the computer. */
    QStringList prepareFoldersIn(const QString &relativePath);
    [[nodiscard]] bool isOnlyOnline(const QString &relativePath) const;
    void tellExplorer();

    QString _localPath;
    SyncJournalDb *_journal;
    Vfs *_vfs;
    bool _isNewForExplorer = false;
};

}
