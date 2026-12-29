/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "explorerstatus.h"

#include "syncfileitem.h"

#include <QDir>
#include <QHash>
#include <QLoggingCategory>

#include <chrono>
#include <utility>

#ifdef Q_OS_WIN
#include <shlobj.h>
#endif

using namespace std::chrono_literals;

namespace OCC
{

Q_LOGGING_CATEGORY(lcExplorerStatus, "nextcloud.gui.explorerstatus", QtInfoMsg)

namespace
{

/** Files often finish one after the other. */
constexpr auto delay = 150ms;
constexpr auto maximumNoticesOfFolder = 100;

QString parentFolder(const QString &path)
{
    return path.left(qMax(path.lastIndexOf(QLatin1Char{'/'}), qsizetype{0}));
}

void notify([[maybe_unused]] const QStringList &paths, [[maybe_unused]] const bool areWholeFolders)
{
#ifdef Q_OS_WIN
    for (const auto &path : paths) {
        const auto nativePath = QDir::toNativeSeparators(path);
        SHChangeNotify(areWholeFolders ? SHCNE_UPDATEDIR : SHCNE_UPDATEITEM, SHCNF_PATHW, reinterpret_cast<const wchar_t *>(nativePath.utf16()), nullptr);
    }
#endif
}

}

ExplorerStatus::ExplorerStatus(const QString &localPath, QObject *parent)
    : QObject{parent}
    , _localPath{QDir::cleanPath(localPath)}
{
    _soon.setSingleShot(true);
    _soon.setInterval(delay);
    connect(&_soon, &QTimer::timeout, this, &ExplorerStatus::refresh);
}

void ExplorerStatus::itemCompleted(const SyncFileItem &item)
{
    for (const auto &path : {item._file, item.destination()}) {
        for (auto folder = parentFolder(path); !_folders.contains(folder); folder = parentFolder(folder)) {
            _folders.insert(folder);
        }
    }
    // Explorer sees by itself what left the folder.
    if (item._instruction == CSYNC_INSTRUCTION_REMOVE) {
        return;
    }
    add(item.destination());
    if (item.isDirectory()) {
        // It gets its state after what is in it.
        _folders.insert(item.destination());
    }
}

void ExplorerStatus::add(const QString &path)
{
    _changed.insert(path);
    // It is not started again: a long synchronization shows each file as it finishes.
    if (!_soon.isActive()) {
        _soon.start();
    }
}

void ExplorerStatus::syncFinished()
{
    const auto folders = std::exchange(_folders, {});
    for (const auto &folder : folders) {
        add(folder);
    }
}

void ExplorerStatus::refresh()
{
    auto changedInFolder = QHash<QString, QStringList>{};
    const auto changed = std::exchange(_changed, {});
    for (const auto &path : changed) {
        changedInFolder[parentFolder(path)].append(path);
    }

    const auto absolutePath = [this](const QString &path) { return path.isEmpty() ? _localPath : QString{_localPath + QLatin1Char{'/'} + path}; };
    auto paths = QStringList{};
    auto wholeFolders = QStringList{};
    for (auto it = changedInFolder.cbegin(); it != changedInFolder.cend(); ++it) {
        if (it.value().size() > maximumNoticesOfFolder) {
            wholeFolders.append(absolutePath(it.key()));
            continue;
        }
        for (const auto &path : it.value()) {
            paths.append(absolutePath(path));
        }
    }

    notify(paths, false);
    notify(wholeFolders, true);
    qCDebug(lcExplorerStatus) << "Explorer reads the state again:" << paths.size() << "items and" << wholeFolders.size() << "folders";
    Q_EMIT refreshed(paths, wholeFolders);
}

}
