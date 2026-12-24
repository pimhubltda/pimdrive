/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "trashfolder.h"

#include "account.h"
#include "common/utility.h"
#include "filesystem.h"
#include "networkjobs.h"

#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QNetworkReply>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <memory>
#include <vector>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

using namespace std::chrono_literals;

namespace OCC
{

Q_LOGGING_CATEGORY(lcTrashFolder, "nextcloud.gui.trashfolder", QtInfoMsg)

namespace
{

constexpr auto defaultDelay = 600ms;
constexpr auto noticeOfSystem = 30s;
constexpr auto endpoint = "/ocs/v2.php/apps/pimdrive/lixeira";
constexpr auto maximumOfRequest = 200;

QString normalized(const QString &name)
{
    return name.normalized(QString::NormalizationForm_C).toCaseFolded();
}

QString withoutTrailingSlash(const QString &path)
{
    return path.endsWith(QLatin1Char('/')) ? path.chopped(1) : path;
}

}

TrashFolder::TrashFolder(const AccountPtr &account, const QString &localPath, const QString &remotePath, QObject *parent)
    : QObject(parent)
    , _account(account)
    , _localPath(withoutTrailingSlash(localPath) + QLatin1Char('/'))
    , _remotePath(withoutTrailingSlash(remotePath) + QLatin1Char('/'))
{
    _timer.setSingleShot(true);
    _timer.setInterval(defaultDelay);
    connect(&_timer, &QTimer::timeout, this, &TrashFolder::askForRemoved);
}

bool TrashFolder::contains(const QString &relativePath)
{
    return Constants::isInTrashFolder(relativePath);
}

QString TrashFolder::fileName(const QString &relativePath)
{
    if (!contains(relativePath)) {
        return {};
    }
    const auto name = relativePath.mid(QLatin1String(folderName).size() + 1);
    return name.contains(QLatin1Char('/')) ? QString{} : name;
}

QString TrashFolder::question(const QStringList &names)
{
    return names.size() == 1 ? QStringLiteral("Excluir \"%1\" de vez?").arg(names.first()) : QStringLiteral("Excluir %1 arquivos de vez?").arg(names.size());
}

void TrashFolder::removeOldShortcut(const QString &localPath)
{
    const auto path = QDir(localPath).filePath(QLatin1String(oldShortcutName));
    auto shortcut = QFile{path};
    if (!shortcut.open(QIODevice::ReadOnly)) {
        return;
    }
    const auto content = shortcut.readAll();
    shortcut.close();
    if (!content.startsWith("[InternetShortcut]") || !content.contains("pasta=lixeira")) {
        return;
    }
#ifdef Q_OS_WIN
    const auto writable = FileSystem::FilePermissionsRestore{localPath, FileSystem::FolderPermissions::ReadWrite};
#endif
    if (!shortcut.remove()) {
        qCWarning(lcTrashFolder) << "Could not remove the old shortcut" << path << shortcut.errorString();
    }
}

void TrashFolder::restore(const QStringList &names)
{
    send(Action::Restore, names);
}

void TrashFolder::deleteForGood(const QStringList &names)
{
    send(Action::DeleteForGood, names);
}

void TrashFolder::setDelay(const int milliseconds)
{
    _timer.setInterval(milliseconds);
}

void TrashFolder::setMovedCheck(const std::function<bool(quint64)> &wasMoved)
{
    _movedCheck = wasMoved;
}

bool TrashFolder::noteRemoved(const QString &name, const quint64 inode)
{
    const auto bySync = _removedBySync.constFind(name);
    if (name.isEmpty() || (bySync != _removedBySync.cend() && !bySync->hasExpired())) {
        return false;
    }
    const auto known = std::find_if(_removed.begin(), _removed.end(), [&name](const Removed &removed) {
        return removed.name == name;
    });
    if (known != _removed.end()) {
        known->cameBack = false;
        _timer.start();
        return true;
    }
    const auto removed = Removed{name, inode, _fileIds.value(name)};
    if (wasMoved(removed)) {
        return false;
    }
    _removed.append(removed);
    _timer.start();
    return true;
}

void TrashFolder::noteSynchronized(const SyncFileItem &item)
{
    if (item._direction != SyncFileItem::Down || !contains(item.destination())) {
        return;
    }
    const auto name = fileName(item.destination());
    // Removed, or renamed: two deleted files with the same name get the date in it.
    if (item._instruction == CSYNC_INSTRUCTION_REMOVE || item.destination() != item._file) {
        _removedBySync.removeIf([](const QHash<QString, QDeadlineTimer>::iterator &entry) {
            return entry.value().hasExpired();
        });
        _removedBySync.insert(fileName(item._file), QDeadlineTimer{noticeOfSystem});
    }
    if (item._instruction == CSYNC_INSTRUCTION_REMOVE) {
        return;
    }
    _removedBySync.remove(name);
    for (auto &removed : _removed) {
        if (removed.name == name) {
            removed.cameBack = true;
        }
    }
}

void TrashFolder::keep()
{
    Q_EMIT nothingToAsk();
}

void TrashFolder::askForRemoved()
{
    const auto removed = std::exchange(_removed, {});
    // The whole folder is gone: the synchronization brings it back.
    if (!QFileInfo(QString{_localPath + QLatin1String(folderName)}).isDir()) {
        Q_EMIT nothingToAsk();
        return;
    }

    auto names = QStringList{};
    for (const auto &file : removed) {
        // It is there again and not because of the synchronization, or the user dragged it out: to another folder of the
        // program, which restores it, or to somewhere else on the computer, which is a copy for the user.
        const auto isThere = FileSystem::fileExists(_localPath + QLatin1String(folderName) + QLatin1Char('/') + file.name);
        if ((isThere && !file.cameBack) || wasMoved(file)) {
            continue;
        }
        names.append(file.name);
    }
    if (names.isEmpty()) {
        Q_EMIT nothingToAsk();
        return;
    }
    qCInfo(lcTrashFolder) << names.size() << "file(s) deleted by the user in the trash folder";
    Q_EMIT confirmationNeeded(names);
}

void TrashFolder::rememberFiles()
{
#ifdef Q_OS_WIN
    const auto path = QDir::toNativeSeparators(QString{_localPath + QLatin1String(folderName)});
    const auto folder = CreateFileW(reinterpret_cast<LPCWSTR>(path.utf16()), FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (folder == INVALID_HANDLE_VALUE) {
        return;
    }
    // What is no longer there stays: the program may not have been told of it yet.
    auto buffer = std::vector<LONGLONG>(8192);
    while (GetFileInformationByHandleEx(folder, FileIdBothDirectoryInfo, buffer.data(), static_cast<DWORD>(buffer.size() * sizeof(LONGLONG)))) {
        for (auto entry = reinterpret_cast<const std::byte *>(buffer.data());;) {
            const auto info = reinterpret_cast<const FILE_ID_BOTH_DIR_INFO *>(entry);
            if (!(info->FileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                const auto name = QString::fromWCharArray(info->FileName, static_cast<qsizetype>(info->FileNameLength / sizeof(wchar_t)));
                _fileIds.insert(name, static_cast<quint64>(info->FileId.QuadPart));
            }
            if (info->NextEntryOffset == 0) {
                break;
            }
            entry += info->NextEntryOffset;
        }
    }
    CloseHandle(folder);
#endif
}

bool TrashFolder::wasMoved(const Removed &removed) const
{
    if (_movedCheck) {
        return removed.inode != 0 && _movedCheck(removed.inode);
    }
#ifdef Q_OS_WIN
    // The journal keeps the 48 bits that number the file (csync_vio_local_stat), without the ones that tell it from the
    // files that had the same number before.
    constexpr auto numberOfFile = Q_UINT64_C(0x0000FFFFFFFFFFFF);
    const auto fileId = removed.fileId;
    if (fileId == 0 || (removed.inode != 0 && (fileId & numberOfFile) != removed.inode)) {
        return false;
    }
    const auto share = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
    const auto flags = FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT;
    const auto volume = CreateFileW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(_localPath).utf16()), FILE_READ_ATTRIBUTES, share, nullptr, OPEN_EXISTING, flags, nullptr);
    if (volume == INVALID_HANDLE_VALUE) {
        return false;
    }
    auto id = FILE_ID_DESCRIPTOR{};
    id.dwSize = sizeof(id);
    id.Type = FileIdType;
    id.FileId.QuadPart = static_cast<LONGLONG>(fileId);
    const auto file = OpenFileById(volume, &id, FILE_READ_ATTRIBUTES, share, nullptr, flags);
    CloseHandle(volume);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    wchar_t buffer[4096] = {};
    const auto length = GetFinalPathNameByHandleW(file, buffer, ARRAYSIZE(buffer), FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    CloseHandle(file);
    const auto path = length > 0 && length < ARRAYSIZE(buffer) ? QString::fromWCharArray(buffer, static_cast<int>(length)) : QString{};
    // The recycle bin of Windows is where a deleted file goes.
    return !path.isEmpty() && !path.contains(QLatin1String("\\$Recycle.Bin\\"), Qt::CaseInsensitive);
#else
    return false;
#endif
}

void TrashFolder::send(const Action action, const QStringList &names)
{
    if (names.isEmpty() || !_account) {
        return;
    }

    // What the names stand for comes from the server, also when the folder was just opened and the synchronization does
    // not know its files yet.
    struct Listing
    {
        QStringList wanted;
        QStringList ids;
    };
    const auto listing = std::make_shared<Listing>();
    for (const auto &name : names) {
        listing->wanted.append(normalized(name));
    }

    const auto job = new LsColJob(_account, QString{_remotePath + QLatin1String(folderName)});
    job->setProperties({"resourcetype", "http://owncloud.org/ns:id"});
    connect(job, &LsColJob::directoryListingIterated, this, [listing](const QString &path, const QMap<QString, QString> &properties) {
        const auto id = properties.value(QStringLiteral("id"));
        const auto isFolder = properties.value(QStringLiteral("resourcetype")).contains(QLatin1String("collection"));
        if (!isFolder && !id.isEmpty() && listing->wanted.contains(normalized(path.section(QLatin1Char('/'), -1)))) {
            listing->ids.append(id);
        }
    });
    connect(job, &LsColJob::finishedWithoutError, this, [this, listing, action] {
        if (listing->ids.isEmpty()) {
            Q_EMIT finished(action, false, QStringLiteral("Estes arquivos não estão mais na Lixeira."));
            return;
        }
        for (auto index = qsizetype{0}; index < listing->ids.size(); index += maximumOfRequest) {
            post(action, listing->ids.mid(index, maximumOfRequest));
        }
    });
    connect(job, &LsColJob::finishedWithError, this, [this, action](QNetworkReply *reply) {
        qCWarning(lcTrashFolder) << "Could not list the deleted files" << (reply ? reply->errorString() : QString{});
        Q_EMIT finished(action, false, QStringLiteral("Sem conexão com o Hub agora. Tente de novo."));
    });
    job->start();
}

void TrashFolder::post(const Action action, const QStringList &ids)
{
    auto body = QByteArray{action == Action::Restore ? "acao=restaurar" : "acao=excluir"};
    for (const auto &id : ids) {
        body += "&id=" + QUrl::toPercentEncoding(id);
    }

    const auto job = new SimpleNetworkJob(_account);
    const auto buffer = new QBuffer(job);
    buffer->setData(body);
    buffer->open(QIODevice::ReadOnly);
    auto request = QNetworkRequest{};
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
    connect(job, &SimpleNetworkJob::finishedSignal, this, [this, action](QNetworkReply *reply) {
        const auto answer = QJsonDocument::fromJson(reply->readAll()).object();
        const auto success = answer.value(QStringLiteral("ok")).toBool();
        auto message = answer.value(QStringLiteral("mensagem")).toString();
        if (message.isEmpty() && !success) {
            message = QStringLiteral("O Hub não respondeu agora. Tente de novo.");
        }
        qCInfo(lcTrashFolder) << (action == Action::Restore ? "Restored:" : "Deleted for good:") << success << answer.value(QStringLiteral("n")).toInt();
        Q_EMIT finished(action, success, message);
    });
    job->startRequest("POST", Utility::concatUrlPath(_account->url(), QLatin1String(endpoint)), request, buffer);
}

}
