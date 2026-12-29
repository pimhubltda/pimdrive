/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "keptoriginals.h"

#include "common/constants.h"
#include "common/filesystembase.h"

#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QLoggingCategory>
#include <QSet>
#include <QStandardPaths>
#include <QUuid>

#include <algorithm>
#include <chrono>
#include <string>
#include <vector>

#ifdef Q_OS_WIN
#include "common/utility.h"

#include <qt_windows.h>

#include <shlobj.h>
#include <winioctl.h>
#endif

using namespace std::chrono_literals;

namespace OCC
{

Q_LOGGING_CATEGORY(lcKeptOriginals, "nextcloud.gui.keptoriginals", QtInfoMsg)

#ifdef Q_OS_WIN

namespace
{

const wchar_t *raw(const QString &path)
{
    return reinterpret_cast<const wchar_t *>(path.utf16());
}

QString nativePath(const QString &path)
{
    return FileSystem::longWinPath(QDir::toNativeSeparators(path));
}

/** With slashes and without the short names. Empty when Windows does not tell. */
QString finalPath(const HANDLE handle)
{
    auto buffer = std::wstring(32768, L'\0');
    const auto size = GetFinalPathNameByHandleW(handle, buffer.data(), static_cast<DWORD>(buffer.size()), FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    if (size == 0 || size >= buffer.size()) {
        return {};
    }
    auto path = QString::fromWCharArray(buffer.data(), static_cast<qsizetype>(size));
    if (path.startsWith(QLatin1String(R"(\\?\UNC\)"))) {
        path.replace(0, 8, QLatin1String(R"(\\)"));
    } else if (path.startsWith(QLatin1String(R"(\\?\)"))) {
        path.remove(0, 4);
    }
    return QDir::cleanPath(QDir::fromNativeSeparators(path));
}

Utility::UniqueHandle openForAttributes(const QString &path, const DWORD access = FILE_READ_ATTRIBUTES)
{
    Utility::UniqueHandle handle;
    handle.reset(CreateFileW(raw(nativePath(path)),
                             access,
                             FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                             nullptr,
                             OPEN_EXISTING,
                             FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT,
                             nullptr));
    return handle;
}

bool isValid(const Utility::UniqueHandle &handle)
{
    return handle && handle.get() != INVALID_HANDLE_VALUE;
}

QString finalPathOf(const QString &path)
{
    const auto handle = openForAttributes(path);
    return isValid(handle) ? finalPath(handle.get()) : QString{};
}

bool isIn(const QString &path, const QString &folder)
{
    return !folder.isEmpty() && path.startsWith(folder, Qt::CaseInsensitive)
        && (path.size() == folder.size() || folder.endsWith(QLatin1Char{'/'}) || path.at(folder.size()) == QLatin1Char{'/'});
}

bool exists(const QString &path)
{
    return GetFileAttributesW(raw(nativePath(path))) != INVALID_FILE_ATTRIBUTES;
}

/** The moved file kept the dates that the user knows, and a copy has the date of now. */
void copyDatesAndAttributes(const QString &from, const QString &to)
{
    const auto source = openForAttributes(from);
    auto created = FILETIME{};
    auto written = FILETIME{};
    if (isValid(source) && GetFileTime(source.get(), &created, nullptr, &written)) {
        const auto target = openForAttributes(to, FILE_WRITE_ATTRIBUTES);
        if (isValid(target)) {
            SetFileTime(target.get(), &created, nullptr, &written);
        }
    }
    // Not the ones of the cloud.
    constexpr auto ofTheUser = DWORD{FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_ARCHIVE};
    const auto attributes = GetFileAttributesW(raw(nativePath(from)));
    if (attributes != INVALID_FILE_ATTRIBUTES) {
        SetFileAttributesW(raw(nativePath(to)), (attributes & ofTheUser) ? attributes & ofTheUser : FILE_ATTRIBUTE_NORMAL);
    }
}

bool copyFile(const QString &from, const QString &to, BOOL &isStopped)
{
    constexpr auto attempts = 10;
    for (auto attempt = 1;; ++attempt) {
        if (CopyFileExW(raw(nativePath(from)), raw(nativePath(to)), nullptr, nullptr, &isStopped, COPY_FILE_FAIL_IF_EXISTS)) {
            return true;
        }
        const auto error = GetLastError();
        // An antivirus, or the synchronization itself, which just found the file.
        if ((error != ERROR_SHARING_VIOLATION && error != ERROR_LOCK_VIOLATION) || attempt == attempts || isStopped) {
            qCWarning(lcKeptOriginals) << "Could not copy" << from << Utility::formatWinError(error);
            return false;
        }
        Sleep(300);
    }
}

bool copyItem(const QString &from, const QString &to, BOOL &isStopped)
{
    const auto attributes = GetFileAttributesW(raw(nativePath(from)));
    if (attributes == INVALID_FILE_ATTRIBUTES || isStopped) {
        return false;
    }
    if (!(attributes & FILE_ATTRIBUTE_DIRECTORY)) {
        if (!copyFile(from, to, isStopped)) {
            return false;
        }
        copyDatesAndAttributes(from, to);
        return true;
    }
    if (!CreateDirectoryW(raw(nativePath(to)), nullptr)) {
        qCWarning(lcKeptOriginals) << "Could not create" << to << Utility::formatWinError(GetLastError());
        return false;
    }
    const auto entries = QDir{from}.entryInfoList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
    for (const auto &entry : entries) {
        // What a link shows is somewhere else.
        if (entry.isSymLink() || entry.isJunction()) {
            continue;
        }
        if (!copyItem(entry.absoluteFilePath(), to + QLatin1Char{'/'} + entry.fileName(), isStopped)) {
            return false;
        }
    }
    copyDatesAndAttributes(from, to);
    return true;
}

void removeItem(const QString &path)
{
    if (QFileInfo{path}.isDir()) {
        QDir{path}.removeRecursively();
    } else {
        SetFileAttributesW(raw(nativePath(path)), FILE_ATTRIBUTE_NORMAL);
        DeleteFileW(raw(nativePath(path)));
    }
}

/** The user sees the file or the folder only when it is complete. */
bool giveBack(const QString &from, const QString &original, BOOL &isStopped)
{
    const auto folder = QFileInfo{original}.path();
    const auto unfinished = QString{folder + QLatin1String("/~$") + QUuid::createUuid().toString(QUuid::Id128) + QLatin1String(".tmp")};
    if (copyItem(from, unfinished, isStopped) && MoveFileW(raw(nativePath(unfinished)), raw(nativePath(original)))) {
        const auto isFolder = QFileInfo{original}.isDir();
        SHChangeNotify(isFolder ? SHCNE_MKDIR : SHCNE_CREATE, SHCNF_PATHW, raw(QDir::toNativeSeparators(original)), nullptr);
        return true;
    }
    removeItem(unfinished);
    return false;
}

/**
 * An open window puts what comes back at the end of the list, away from the place that the order gives it. Reading the folder again puts it
 * there, and keeps what is selected and the part that the user sees.
 */
void readAgainInExplorer(const QSet<QString> &folders)
{
    for (const auto &folder : folders) {
        SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_PATHW, raw(QDir::toNativeSeparators(folder)), nullptr);
    }
}

}

/** The change journal of the disk of the synchronization folder. */
class KeptOriginals::Journal
{
public:
    struct Moved {
        /** Where it is now, in the synchronization folder. */
        QString path;
        QString original;
    };

    Journal(const QString &localPath, const QStringList &ignoredFolders)
        : _localPath(localPath)
        , _ignoredFolders(ignoredFolders)
    {
    }

    void open()
    {
        _localPath = finalPathOf(_localPath);
        for (auto &folder : _ignoredFolders) {
            folder = finalPathOf(folder);
        }
        auto mountPoint = std::wstring(MAX_PATH + 1, L'\0');
        auto fileSystem = std::wstring(MAX_PATH + 1, L'\0');
        if (_localPath.isEmpty() || !GetVolumePathNameW(raw(nativePath(_localPath)), mountPoint.data(), MAX_PATH)
            || !GetVolumeInformationW(mountPoint.c_str(), nullptr, 0, nullptr, nullptr, nullptr, fileSystem.data(), MAX_PATH)) {
            qCWarning(lcKeptOriginals) << "What the user moves stays moved: no disk for" << _localPath << Utility::formatWinError(GetLastError());
            return;
        }
        _ignoredFolders.append(QDir::cleanPath(QDir::fromNativeSeparators(QString::fromWCharArray(mountPoint.c_str())) + QLatin1String("/$RECYCLE.BIN")));

        auto name = std::wstring(MAX_PATH + 1, L'\0');
        if (GetVolumeNameForVolumeMountPointW(mountPoint.c_str(), name.data(), MAX_PATH)) {
            // Without the last backslash it is the disk, and not its first folder.
            auto device = QString::fromWCharArray(name.c_str());
            device.chop(1);
            _volume.reset(CreateFileW(raw(device), FILE_TRAVERSE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr));
        }
        if (!isValid(_volume) || !goToTheEnd()) {
            qCWarning(lcKeptOriginals) << "What the user moves stays moved: no journal in" << QString::fromWCharArray(fileSystem.c_str())
                                       << Utility::formatWinError(GetLastError());
            _volume.reset();
            return;
        }
        _afterIdle = _position;
        qCInfo(lcKeptOriginals) << "What the user moves into" << _localPath << "also stays where it was";
    }

    /** What is older than the call before this one was read, or nothing in the synchronization folder changed with it. */
    void skip()
    {
        if (!isValid(_volume)) {
            return;
        }
        const auto position = std::max(_position, _afterIdle);
        if (goToTheEnd()) {
            _afterIdle = _position;
            _position = position;
            _cameFrom.clear();
        }
    }

    [[nodiscard]] QList<Moved> read()
    {
        auto moved = QList<Moved>{};
        if (!isValid(_volume)) {
            return moved;
        }
        auto buffer = std::vector<BYTE>(1 << 16);
        while (!_isStopped) {
            auto request = READ_USN_JOURNAL_DATA_V0{};
            request.StartUsn = _position;
            request.ReasonMask = USN_REASON_RENAME_OLD_NAME | USN_REASON_RENAME_NEW_NAME;
            request.UsnJournalID = _id;
            auto size = DWORD{0};
            if (!DeviceIoControl(_volume.get(),
                                 FSCTL_READ_UNPRIVILEGED_USN_JOURNAL,
                                 &request,
                                 sizeof(request),
                                 buffer.data(),
                                 static_cast<DWORD>(buffer.size()),
                                 &size,
                                 nullptr)) {
                // The journal is new, or what this had to read is not in it any more.
                qCWarning(lcKeptOriginals) << "Could not read the journal:" << Utility::formatWinError(GetLastError());
                goToTheEnd();
                break;
            }
            if (size < sizeof(USN)) {
                break;
            }
            auto next = USN{0};
            memcpy(&next, buffer.data(), sizeof(next));
            for (auto offset = DWORD{sizeof(USN)}; offset + sizeof(USN_RECORD_V2) <= size;) {
                const auto record = reinterpret_cast<const USN_RECORD_V2 *>(buffer.data() + offset);
                if (record->RecordLength == 0) {
                    break;
                }
                offset += record->RecordLength;
                if (record->MajorVersion != 2) {
                    continue;
                }
                const auto file = record->FileReferenceNumber;
                if (record->Reason & USN_REASON_RENAME_OLD_NAME) {
                    _cameFrom.insert(file, record->ParentFileReferenceNumber);
                } else if (_cameFrom.contains(file)) {
                    const auto folder = _cameFrom.take(file);
                    if (folder != record->ParentFileReferenceNumber) {
                        addIfItCameFromOutside(moved, file, folder);
                    }
                }
            }
            if (next <= _position || size == sizeof(USN)) {
                _position = std::max(_position, next);
                break;
            }
            _position = next;
        }
        return moved;
    }

    void stop()
    {
        _isStopped = TRUE;
    }

    BOOL &isStopped()
    {
        return _isStopped;
    }

private:
    bool goToTheEnd()
    {
        auto data = USN_JOURNAL_DATA_V0{};
        auto size = DWORD{0};
        if (!DeviceIoControl(_volume.get(), FSCTL_QUERY_USN_JOURNAL, nullptr, 0, &data, sizeof(data), &size, nullptr)) {
            return false;
        }
        _id = data.UsnJournalID;
        _position = data.NextUsn;
        return true;
    }

    [[nodiscard]] QString pathOf(const DWORDLONG id) const
    {
        auto descriptor = FILE_ID_DESCRIPTOR{};
        descriptor.dwSize = sizeof(descriptor);
        descriptor.Type = FileIdType;
        descriptor.FileId.QuadPart = static_cast<LONGLONG>(id);
        Utility::UniqueHandle handle;
        handle.reset(OpenFileById(_volume.get(),
                                  &descriptor,
                                  FILE_READ_ATTRIBUTES,
                                  FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                  nullptr,
                                  FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT));
        return isValid(handle) ? finalPath(handle.get()) : QString{};
    }

    void addIfItCameFromOutside(QList<Moved> &moved, const DWORDLONG file, const DWORDLONG folder) const
    {
        const auto path = pathOf(file);
        if (path.size() <= _localPath.size() || !isIn(path, _localPath)
            || Constants::isInTrashFolder(QStringView{path}.mid(_localPath.size() + (_localPath.endsWith(QLatin1Char{'/'}) ? 0 : 1)))) {
            return;
        }
        const auto originalFolder = pathOf(folder);
        if (originalFolder.isEmpty() || isIn(originalFolder, _localPath)) {
            return;
        }
        for (const auto &ignored : _ignoredFolders) {
            if (isIn(originalFolder, ignored)) {
                return;
            }
        }
        // The journal has no names for a user who is not an administrator. Explorer keeps the name.
        const auto original = QString{originalFolder + (originalFolder.endsWith(QLatin1Char{'/'}) ? QLatin1String("") : QLatin1String("/")) + QFileInfo{path}.fileName()};
        if (!exists(original)) {
            moved.append({path, original});
        }
    }

    QString _localPath;
    QStringList _ignoredFolders;
    Utility::UniqueHandle _volume;
    DWORDLONG _id = 0;
    USN _position = 0;
    USN _afterIdle = 0;
    /** The folders of the files with the first of the two records of a move. */
    QHash<DWORDLONG, DWORDLONG> _cameFrom;
    /** CopyFileEx looks at it. */
    BOOL _isStopped = FALSE;
};

KeptOriginals::KeptOriginals(const QString &localPath, const QStringList &ignoredFolders, QObject *parent)
    : QObject(parent)
    , _journal(std::make_unique<Journal>(localPath, ignoredFolders))
{
    _pool.setMaxThreadCount(1);
    _pool.start([this] {
        _journal->open();
    });

    // Explorer moves many files one after the other.
    _soon.setSingleShot(true);
    _soon.setInterval(200ms);
    connect(&_soon, &QTimer::timeout, this, &KeptOriginals::read);

    _whenIdle.setInterval(60s);
    connect(&_whenIdle, &QTimer::timeout, this, [this] {
        // Two of them in a row would skip what changed while a big folder was being copied.
        if (_pool.activeThreadCount() == 0) {
            _pool.start([this] {
                _journal->skip();
            });
        }
    });
    _whenIdle.start();
}

KeptOriginals::~KeptOriginals()
{
    _journal->stop();
    _pool.clear();
    _pool.waitForDone();
}

void KeptOriginals::check()
{
    if (!_soon.isActive()) {
        _soon.start();
    }
}

void KeptOriginals::read()
{
    _pool.start([this] {
        auto folders = QSet<QString>{};
        for (const auto &[path, original] : _journal->read()) {
            if (_journal->isStopped()) {
                return;
            }
            const auto success = giveBack(path, original, _journal->isStopped());
            if (success) {
                qCInfo(lcKeptOriginals) << "Copied" << path << "back to" << original;
                folders.insert(QFileInfo{original}.path());
            }
            QMetaObject::invokeMethod(
                this,
                [this, success, original] {
                    if (success) {
                        Q_EMIT kept(original);
                    } else if (!exists(original)) {
                        Q_EMIT failed(original);
                    }
                },
                Qt::QueuedConnection);
        }
        if (folders.isEmpty()) {
            return;
        }
        readAgainInExplorer(folders);
        // Explorer takes the file that it moved out of the list a moment later, and then the one that came back can go with it.
        QMetaObject::invokeMethod(
            this,
            [this, folders] {
                QTimer::singleShot(700ms, this, [folders] {
                    readAgainInExplorer(folders);
                });
            },
            Qt::QueuedConnection);
    });
}

QStringList KeptOriginals::foldersOfPrograms()
{
    // The parent of Local and Roaming.
    return {QFileInfo{QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)}.path(), QDir::tempPath()};
}

#else

class KeptOriginals::Journal
{
};

KeptOriginals::KeptOriginals(const QString &, const QStringList &, QObject *parent)
    : QObject(parent)
{
}

KeptOriginals::~KeptOriginals() = default;

void KeptOriginals::check()
{
}

void KeptOriginals::read()
{
}

QStringList KeptOriginals::foldersOfPrograms()
{
    return {};
}

#endif

}
