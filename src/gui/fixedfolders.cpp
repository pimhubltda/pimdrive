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
    qCInfo(lcFixedFolders) << _locked.size() << "folder(s) that only the server changes";
}

void FixedFolders::lockBelow(const QString &relativePath)
{
    for (const auto &folder : foldersIn(relativePath)) {
        lock(folder);
        // Below a folder of the user there are only folders of the user.
        if (_locked.contains(folder)) {
            lockBelow(folder);
        }
    }
}

void FixedFolders::lockFoldersIn(const QString &relativePath)
{
    for (const auto &folder : foldersIn(relativePath)) {
        lock(folder);
    }
}

void FixedFolders::lock(const QString &relativePath)
{
    auto record = SyncJournalFileRecord{};
    if (!_journal->getFileRecord(relativePath, &record) || !record.isValid() || !record.isDirectory()) {
        return;
    }
    const auto wanted = FileSystem::folderPermissionsFor(record._remotePerm, relativePath);
    const auto path = QString{_localPath + relativePath};
    if (wanted == FileSystem::FolderPermissions::ReadWrite || !QFileInfo{path}.isDir()) {
        _locked.remove(relativePath);
        return;
    }
    if (!_locked.contains(relativePath) || currentPermissions(path) != wanted) {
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
    for (const auto &folder : foldersIn(relativePath)) {
        const auto path = QString{_localPath + folder};
        if (currentPermissions(path) != FileSystem::FolderPermissions::ReadWrite) {
            setPermissions(path, FileSystem::FolderPermissions::ReadWrite);
            unlockBelow(folder);
        }
    }
}

QStringList FixedFolders::foldersIn(const QString &relativePath) const
{
    // To look into a folder that is only online makes Windows ask this program for its content.
    if (_vfs && _vfs->isFolderOnlyOnline(_localPath + relativePath)) {
        return {};
    }
    auto folders = QStringList{};
    const auto listed = _journal->listFilesInPath(relativePath.toUtf8(), [&folders](const SyncJournalFileRecord &record) {
        if (record.isDirectory()) {
            folders.append(record.path());
        }
    });
    if (!listed) {
        qCWarning(lcFixedFolders) << "Could not read the folders in" << relativePath;
    }
    return folders;
}

}
