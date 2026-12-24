/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QSet>
#include <QString>

namespace OCC
{

class SyncJournalDb;
class Vfs;

/**
 * @brief Has Windows refuse to delete, rename or move the folders that only the server may change.
 *
 * The synchronization restores such a folder, but Explorer deletes the files in it first, and each of them reaches the
 * server. With this, Explorer says no before it touches anything.
 *
 * Which ones they are comes from the permissions that the server gives (FileSystem::folderPermissionsFor()). The
 * synchronization applies them when a folder changes. This is for the others: the ones that Windows creates when the user
 * opens a folder, and all of them when the program starts, because the lock ends with the session of the user in Windows
 * (FileSystem::FolderPermissions::Fixed).
 * @ingroup gui
 */
class FixedFolders
{
public:
    /** @param localPath Absolute path of the synchronization folder, with a trailing slash. */
    FixedFolders(const QString &localPath, SyncJournalDb *journal, const Vfs *vfs);

    /** @brief The synchronization folder and everything below it that the journal knows. */
    void lockAll();

    /** @brief One folder, by its path relative to the synchronization folder. */
    void lock(const QString &relativePath);

    /** @brief The folders directly in @p relativePath. */
    void lockFoldersIn(const QString &relativePath);

    /** @brief The user disconnects the folder, and can do with it what they want. */
    void unlockAll();

private:
    [[nodiscard]] QStringList foldersIn(const QString &relativePath) const;
    void lockBelow(const QString &relativePath);
    void unlockBelow(const QString &relativePath);

    QString _localPath;
    SyncJournalDb *_journal;
    const Vfs *_vfs;
    /** Locked since the program started: an older lock may be from another session of the user in Windows. */
    QSet<QString> _locked;
};

}
