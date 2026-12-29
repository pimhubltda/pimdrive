/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "copyondrop.h"

#include "common/constants.h"
#include "common/filesystembase.h"
#include "common/pinstate.h"
#include "common/syncjournaldb.h"
#include "common/syncjournalfilerecord.h"
#include "common/vfs.h"

#include <QDir>
#include <QLoggingCategory>

#ifdef Q_OS_WIN
#include "common/utility.h"

#include <qt_windows.h>

#include <ole2.h>
#endif

namespace OCC
{

Q_LOGGING_CATEGORY(lcCopyOnDrop, "nextcloud.gui.copyondrop", QtInfoMsg)

namespace
{

#ifdef Q_OS_WIN
const wchar_t *raw(const QString &path)
{
    return reinterpret_cast<const wchar_t *>(path.utf16());
}

enum class DesktopIni {
    None, /** The folder does not take the file: it is read-only, or it is gone. */
    Existing,
    New,
};

DesktopIni writeDesktopIni(const QString &path)
{
    constexpr auto section = L".ShellClassInfo";
    constexpr auto key = L"DefaultDropEffect";
    static_assert(DROPEFFECT_COPY == 1);
    constexpr char content[] = "[.ShellClassInfo]\r\nDefaultDropEffect=1\r\n";

    Utility::UniqueHandle file;
    file.reset(CreateFileW(raw(path), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM, nullptr));
    if (file.get() != INVALID_HANDLE_VALUE) {
        auto written = DWORD{0};
        return WriteFile(file.get(), content, sizeof(content) - 1, &written, nullptr) ? DesktopIni::New : DesktopIni::None;
    }
    // The synchronization folder has one with its icon, and the user can have given an icon to another folder.
    return GetLastError() == ERROR_FILE_EXISTS
            && (GetPrivateProfileIntW(section, key, 0, raw(path)) == DROPEFFECT_COPY || WritePrivateProfileStringW(section, key, L"1", raw(path)))
        ? DesktopIni::Existing
        : DesktopIni::None;
}
#endif

/** @return whether the folder got a new desktop.ini. */
bool copyWhatIsDroppedOn([[maybe_unused]] const QString &folder)
{
#ifdef Q_OS_WIN
    const auto path = FileSystem::longWinPath(QDir::toNativeSeparators(QDir::cleanPath(folder)));
    const auto attributes = GetFileAttributesW(raw(path));
    if (attributes == INVALID_FILE_ATTRIBUTES || !(attributes & FILE_ATTRIBUTE_DIRECTORY)) {
        return false;
    }
    // The date of the folder stays the one that the user knows.
    Utility::UniqueHandle directory;
    directory.reset(CreateFileW(raw(path),
                                FILE_READ_ATTRIBUTES | FILE_WRITE_ATTRIBUTES,
                                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                nullptr,
                                OPEN_EXISTING,
                                FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT,
                                nullptr));
    auto changed = FILETIME{};
    if (directory.get() == INVALID_HANDLE_VALUE || !GetFileTime(directory.get(), nullptr, nullptr, &changed)) {
        return false;
    }
    const auto desktopIni = writeDesktopIni(path + QLatin1String("\\desktop.ini"));
    if (desktopIni == DesktopIni::None) {
        return false;
    }
    if (!(attributes & FILE_ATTRIBUTE_SYSTEM) && !SetFileAttributesW(raw(path), attributes | FILE_ATTRIBUTE_SYSTEM)) {
        qCWarning(lcCopyOnDrop) << "Could not set the attribute of" << folder << Utility::formatWinError(GetLastError());
    }
    auto now = FILETIME{};
    if (GetFileTime(directory.get(), nullptr, nullptr, &now) && CompareFileTime(&now, &changed) != 0) {
        SetFileTime(directory.get(), nullptr, nullptr, &changed);
    }
    return desktopIni == DesktopIni::New;
#else
    return false;
#endif
}

}

CopyOnDrop::CopyOnDrop(const QString &localPath, SyncJournalDb *journal, Vfs *vfs)
    : _localPath(localPath)
    , _journal(journal)
    , _vfs(vfs)
{
}

void CopyOnDrop::prepareAll()
{
    prepareFolder({});
    prepareBelow({});
}

void CopyOnDrop::prepareBelow(const QString &relativePath)
{
    for (const auto &folder : prepareFoldersIn(relativePath)) {
        prepareBelow(folder);
    }
}

void CopyOnDrop::prepare(const QString &relativePath)
{
    auto record = SyncJournalFileRecord{};
    if (_journal->getFileRecord(relativePath, &record) && record.isValid() && record.isDirectory() && !isOnlyOnline(relativePath)) {
        prepareFolder(relativePath);
    }
}

void CopyOnDrop::prepareWithFoldersIn(const QString &relativePath)
{
    prepareFolder(relativePath);
    prepareFoldersIn(relativePath);
}

QStringList CopyOnDrop::prepareFoldersIn(const QString &relativePath)
{
    if (Constants::isInTrashFolder(relativePath)) {
        return {};
    }
    auto folders = QStringList{};
    auto onlineFolders = QStringList{};
    const auto listed = _journal->listFilesInPath(relativePath.toUtf8(), [this, &folders, &onlineFolders](const SyncJournalFileRecord &record) {
        if (record.isDirectory()) {
            (isOnlyOnline(record.path()) ? onlineFolders : folders).append(record.path());
        }
    });
    if (!listed) {
        qCWarning(lcCopyOnDrop) << "Could not read what is in" << relativePath;
    }
    for (const auto &folder : std::as_const(folders)) {
        prepareFolder(folder);
    }
    if (onlineFolders.size() <= MaxOnlineFolders) {
        for (const auto &folder : std::as_const(onlineFolders)) {
            prepareFolder(folder);
        }
    }
    return folders;
}

void CopyOnDrop::prepareFolder(const QString &relativePath)
{
    if (Constants::isInTrashFolder(relativePath) || !copyWhatIsDroppedOn(_localPath + relativePath) || !_vfs) {
        return;
    }
    const auto desktopIni = relativePath.isEmpty() ? QStringLiteral("desktop.ini") : QString{relativePath + QLatin1String("/desktop.ini")};
    if (!_vfs->setPinState(desktopIni, PinState::Excluded)) {
        qCWarning(lcCopyOnDrop) << "Could not set the pin state of" << desktopIni;
    }
}

bool CopyOnDrop::isOnlyOnline(const QString &relativePath) const
{
    return _vfs && _vfs->isFolderOnlyOnline(_localPath + relativePath);
}

}
