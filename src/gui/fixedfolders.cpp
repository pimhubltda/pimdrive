/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "fixedfolders.h"

#include "common/syncjournaldb.h"
#include "common/vfs.h"
#include "filesystem.h"

#include <QFileInfo>
#include <QLoggingCategory>

namespace OCC
{

Q_LOGGING_CATEGORY(lcFixedFolders, "nextcloud.gui.fixedfolders", QtInfoMsg)

namespace
{

FileSystem::FolderPermissions currentPermissions([[maybe_unused]] const QString &path)
{
#ifdef Q_OS_WIN
    return FileSystem::aclPermission(path);
#else
    return FileSystem::FolderPermissions::ReadWrite;
#endif
}

void setPermissions([[maybe_unused]] const QString &path, [[maybe_unused]] const FileSystem::FolderPermissions permissions)
{
#ifdef Q_OS_WIN
    // Only the ACL: a change of the attributes would be news for the synchronization.
    if (!FileSystem::setAclPermission(path, permissions)) {
        qCWarning(lcFixedFolders) << "Could not set the permissions of" << path;
    }
#endif
}

}

FixedFolders::FixedFolders(const QString &localPath, SyncJournalDb *journal, const Vfs *vfs)
    : _localPath(localPath)
    , _journal(journal)
    , _vfs(vfs)
{
}

void FixedFolders::lockAll()
{
    setPermissions(_localPath, FileSystem::FolderPermissions::Fixed);
    lockBelow({});
    qCInfo(lcFixedFolders) << _locked.size() << "folder(s) and file(s) that only the server changes";
}

void FixedFolders::lockBelow(const QString &relativePath)
{
    for (const auto &item : itemsIn(relativePath)) {
        lockItem(item);
        // Below a folder of the user there is only what the user puts there.
        if (item.isDirectory() && _locked.contains(item.path())) {
            lockBelow(item.path());
        }
    }
}

void FixedFolders::lockItemsIn(const QString &relativePath)
{
    if (!isFixedFolder(relativePath)) {
        return;
    }
    for (const auto &item : itemsIn(relativePath)) {
        lockItem(item);
    }
}

void FixedFolders::lock(const QString &relativePath)
{
    auto record = SyncJournalFileRecord{};
    if (!_journal->getFileRecord(relativePath, &record) || !record.isValid()) {
        _locked.remove(relativePath);
        return;
    }
    // In a folder of the user, Windows deletes a file because of the folder.
    if (record.isDirectory() || isFixedFolder(relativePath.left(qMax(relativePath.lastIndexOf(QLatin1Char('/')), 0)))) {
        lockItem(record);
    }
}

bool FixedFolders::isFixedFolder(const QString &relativePath) const
{
    if (relativePath.isEmpty()) {
        return true;
    }
    auto record = SyncJournalFileRecord{};
    return _journal->getFileRecord(relativePath, &record) && record.isValid() && record.isDirectory()
        && FileSystem::folderPermissionsFor(record._remotePerm, relativePath) != FileSystem::FolderPermissions::ReadWrite;
}

void FixedFolders::lockItem(const SyncJournalFileRecord &record)
{
    const auto relativePath = record.path();
    const auto path = QString{_localPath + relativePath};
    const auto wasLocked = _locked.contains(relativePath);
    if (!record.isDirectory()) {
        if (!FileSystem::fileExists(path)) {
            _locked.remove(relativePath);
            return;
        }
        const auto current = currentPermissions(path);
        if (!FileSystem::isFixedFile(record._remotePerm)) {
            // An attempt to delete a read-only file can clear its attribute, and then the synchronization takes it for writable.
            const auto isWritable = record._remotePerm.hasPermission(RemotePermissions::CanWrite) && !record._lockstate._locked;
            if (current == FileSystem::FolderPermissions::Fixed || (current == FileSystem::FolderPermissions::ReadOnly && isWritable)) {
                setPermissions(path, FileSystem::FolderPermissions::ReadWrite);
            }
            _locked.remove(relativePath);
            return;
        }
        // The synchronization makes the files that it downloads read-only, and that denies more.
        if (current != FileSystem::FolderPermissions::ReadOnly && (!wasLocked || current != FileSystem::FolderPermissions::Fixed)) {
            setPermissions(path, FileSystem::FolderPermissions::Fixed);
        }
        _locked.insert(relativePath);
        return;
    }
    const auto wanted = FileSystem::folderPermissionsFor(record._remotePerm, relativePath);
    if (wanted == FileSystem::FolderPermissions::ReadWrite || !QFileInfo{path}.isDir()) {
        _locked.remove(relativePath);
        return;
    }
    if (!wasLocked || currentPermissions(path) != wanted) {
        setPermissions(path, wanted);
        _locked.insert(relativePath);
    }
}

void FixedFolders::unlockAll()
{
    setPermissions(_localPath, FileSystem::FolderPermissions::ReadWrite);
    unlockBelow({});
    _locked.clear();
}

void FixedFolders::unlockBelow(const QString &relativePath)
{
    for (const auto &item : itemsIn(relativePath)) {
        const auto path = QString{_localPath + item.path()};
        if (!item.isDirectory()) {
            if (FileSystem::isFixedFile(item._remotePerm) && FileSystem::fileExists(path) && currentPermissions(path) == FileSystem::FolderPermissions::Fixed) {
                setPermissions(path, FileSystem::FolderPermissions::ReadWrite);
            }
        } else if (currentPermissions(path) != FileSystem::FolderPermissions::ReadWrite) {
            setPermissions(path, FileSystem::FolderPermissions::ReadWrite);
            unlockBelow(item.path());
        }
    }
}

QList<SyncJournalFileRecord> FixedFolders::itemsIn(const QString &relativePath) const
{
    // To look into a folder that is only online makes Windows ask this program for its content.
    if (_vfs && _vfs->isFolderOnlyOnline(_localPath + relativePath)) {
        return {};
    }
    auto items = QList<SyncJournalFileRecord>{};
    const auto listed = _journal->listFilesInPath(relativePath.toUtf8(), [&items](const SyncJournalFileRecord &record) {
        if (record.isDirectory() || FileSystem::isFixedFile(record._remotePerm)) {
            items.append(record);
        }
    });
    if (!listed) {
        qCWarning(lcFixedFolders) << "Could not read what is in" << relativePath;
    }
    return items;
}

}
