/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "traypanelcontroller.h"

#include "account.h"
#include "accountmanager.h"
#include "accountstate.h"
#include "activity/syncstatussummary.h"
#include "common/syncjournaldb.h"
#include "common/syncjournalfilerecord.h"
#include "common/utility.h"
#include "configfile.h"
#include "folderman.h"
#include "guiutility.h"
#include "onlinefoldernews.h"
#include "openfilemanager.h"
#include "progressdispatcher.h"
#include "theme.h"
#include "trashfolder.h"
#include "trayaccountmenupolicy.h"
#include "traypanel.h"
#include "usermodel.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QProcess>
#include <QUrl>
#include <QUrlQuery>

#include <algorithm>
#include <chrono>

using namespace std::chrono_literals;

namespace OCC
{

namespace
{

constexpr auto refreshDelay = 200ms;
constexpr auto clockInterval = 30s;
constexpr auto justClosedPeriod = 400ms;

QPointer<TrayPanelController> s_controller;
QPointer<RecentFiles> s_recentFiles;
QElapsedTimer s_closed;

void openFile(const QString &path)
{
#ifdef Q_OS_WIN
    // Explorer opens the file with the program the person chose for it. Asked directly by an
    // app that runs from an MSIX package, the shell can fail to find that program.
    auto explorer = QProcess{};
    explorer.setProgram(QDir(qEnvironmentVariable("SystemRoot", QStringLiteral("C:\\Windows"))).filePath(QStringLiteral("explorer.exe")));
    explorer.setNativeArguments(QStringLiteral("\"%1\"").arg(QDir::toNativeSeparators(path)));
    explorer.startDetached();
#else
    QDesktopServices::openUrl(QUrl::fromLocalFile(path));
#endif
}

}

void TrayPanelController::startRecording()
{
    if (s_recentFiles) {
        return;
    }

    const auto storagePath = QDir(ConfigFile().configPath()).filePath(QStringLiteral("arquivos-recentes.json"));
    s_recentFiles = new RecentFiles(storagePath, QCoreApplication::instance());
    connect(ProgressDispatcher::instance(), &ProgressDispatcher::itemCompleted, s_recentFiles.data(), &TrayPanelController::recordItem);
    const auto news = new OnlineFolderNews(s_recentFiles.data(), s_recentFiles.data());
    connect(ProgressDispatcher::instance(), &ProgressDispatcher::onlineFoldersChanged, news, [news](const QString &folderAlias, const QStringList &paths) {
        const auto folder = FolderMan::instance()->folder(folderAlias);
        if (!folder || !folder->accountState()) {
            return;
        }
        for (const auto &path : paths) {
            news->look(folder->accountState()->account(), folder->path(), folder->remotePathTrailingSlash(), path);
        }
    });
    connect(AccountManager::instance(), &AccountManager::accountRemoved, s_recentFiles.data(), [] {
        s_recentFiles->clear();
    });
}

std::optional<RecentFile::Kind> TrayPanelController::kindOf(const SyncFileItem &item)
{
    if (item._status != SyncFileItem::NoStatus && item._status != SyncFileItem::Success) {
        return {};
    }
    if (item._instruction == CSYNC_INSTRUCTION_REMOVE) {
        return RecentFile::Kind::Deleted;
    }
    if (item.isDirectory()) {
        return {};
    }
    // Only makes the content available on the computer, or frees its space.
    if (item._type == ItemTypeVirtualFileDownload || item._type == ItemTypeVirtualFileDehydration) {
        return {};
    }

    const auto sent = item._direction == SyncFileItem::Up;
    switch (item._instruction) {
    case CSYNC_INSTRUCTION_NEW:
    case CSYNC_INSTRUCTION_TYPE_CHANGE:
        return sent ? RecentFile::Kind::Sent : RecentFile::Kind::Received;
    case CSYNC_INSTRUCTION_SYNC:
    case CSYNC_INSTRUCTION_CONFLICT:
        return sent ? RecentFile::Kind::Sent : RecentFile::Kind::Updated;
    case CSYNC_INSTRUCTION_RENAME:
        return RecentFile::Kind::Renamed;
    default:
        return {};
    }
}

std::optional<std::pair<QString, RecentFile::Kind>> TrayPanelController::recentFileOf(const SyncFileItem &item)
{
    auto kind = kindOf(item);
    if (!kind) {
        return {};
    }
    const auto isMoved = item._instruction == CSYNC_INSTRUCTION_RENAME;
    const auto wasDeleted = isMoved && TrashFolder::contains(item._originalFile);
    if (TrashFolder::contains(item.destination())) {
        // The file was deleted from its folder. What happens inside the folder with the deleted files is no news.
        return isMoved && !wasDeleted ? std::make_optional(std::make_pair(item._originalFile, RecentFile::Kind::Deleted)) : std::nullopt;
    }
    if (wasDeleted) {
        kind = RecentFile::Kind::Received;
    }
    return std::make_pair(item.destination(), *kind);
}

QUrl TrayPanelController::hubUrl(const QUrl &server)
{
    return Utility::concatUrlPath(server, QStringLiteral("/painel/"));
}

QUrl TrayPanelController::trashUrl(const QUrl &server)
{
    return Utility::concatUrlPath(server, QStringLiteral("/painel/pimdrive/"), QUrlQuery{QStringLiteral("pasta=lixeira")});
}

QString TrayPanelController::trashPath(const QStringList &syncFolders)
{
    for (const auto &syncFolder : syncFolders) {
        const auto path = QString{syncFolder + QLatin1String(TrashFolder::folderName)};
        if (QFileInfo(path).isDir()) {
            return path;
        }
    }
    return {};
}

void TrayPanelController::recordItem(const QString &folderAlias, const SyncFileItemPtr &item)
{
    const auto folder = FolderMan::instance()->folder(folderAlias);
    if (!s_recentFiles || !folder || !item) {
        return;
    }

    if (item->_instruction == CSYNC_INSTRUCTION_REMOVE || item->_instruction == CSYNC_INSTRUCTION_RENAME) {
        s_recentFiles->remove(folder->path(), item->_originalFile);
    }
    if (const auto file = recentFileOf(*item)) {
        s_recentFiles->add({folder->path(), file->first, file->second, QDateTime::currentDateTime()});
    }
}

void TrayPanelController::fillFromJournals()
{
    auto files = QList<RecentFile>{};
    const auto folders = FolderMan::instance()->map();
    for (const auto folder : folders) {
        const auto root = folder->path();
        auto onlineFolders = QStringList{};
        auto known = QList<RecentFile>{};
        const auto collected = folder->journalDb()->getFilesBelowPath({}, [&](const SyncJournalFileRecord &record) {
            if (TrashFolder::contains(QString::fromUtf8(record._path))) {
                return;
            }
            if (record.isValid() && record._type == ItemTypeVirtualDirectory) {
                onlineFolders.append(QString::fromUtf8(record._path) + QLatin1Char('/'));
            } else if (record.isValid() && !record.isDirectory()) {
                known.append({root, QString::fromUtf8(record._path), RecentFile::Kind::Updated, record.modDateTime()});
            }
        });
        if (!collected) {
            return;
        }
        // Whether a file of such a folder exists must not be asked from here, see RecentFile::isInOnlineFolder.
        known.removeIf([&onlineFolders](const RecentFile &file) {
            return std::any_of(onlineFolders.cbegin(), onlineFolders.cend(), [&file](const QString &onlineFolder) {
                return file.relativePath.startsWith(onlineFolder);
            });
        });
        files.append(known);
    }

    const auto kept = std::min(files.size(), qsizetype{RecentFiles::maximumStoredFiles});
    std::partial_sort(files.begin(), files.begin() + kept, files.end(), [](const RecentFile &left, const RecentFile &right) {
        return left.when > right.when;
    });
    files.resize(kept);
    s_recentFiles->complete(files);
}

void TrayPanelController::open(Systray *systray, const QRect &iconRect, const Systray::WindowPosition position)
{
    close();
    startRecording();
    if (s_recentFiles->latest(TrayPanel::maximumFiles).size() < TrayPanel::maximumFiles) {
        fillFromJournals();
    }
    s_controller = new TrayPanelController(systray, iconRect, position);
}

void TrayPanelController::close()
{
    if (s_controller) {
        s_controller->_panel->close();
    }
}

bool TrayPanelController::wasJustClosed()
{
    return s_closed.isValid() && s_closed.elapsed() < std::chrono::milliseconds{justClosedPeriod}.count();
}

TrayPanelController::TrayPanelController(Systray *systray, const QRect &iconRect, const Systray::WindowPosition position)
    : _systray(systray)
    , _user(UserModel::instance()->currentUser())
    , _panel(new TrayPanel(Theme::instance()->appNameGUI(), Theme::instance()->applicationIcon()))
    , _summary(new SyncStatusSummary(this))
    , _iconRect(iconRect)
    , _position(position)
{
    _refreshTimer.setSingleShot(true);
    _refreshTimer.setInterval(refreshDelay);
    connect(&_refreshTimer, &QTimer::timeout, this, &TrayPanelController::refresh);
    // The times of the files grow old while the panel stays open.
    connect(&_clockTimer, &QTimer::timeout, this, &TrayPanelController::refresh);
    _clockTimer.start(clockInterval);

    const auto scheduleRefresh = [this] {
        if (!_refreshTimer.isActive()) {
            _refreshTimer.start();
        }
    };
    connect(s_recentFiles.data(), &RecentFiles::changed, this, scheduleRefresh);
    connect(_summary, &SyncStatusSummary::syncStatusStringChanged, this, scheduleRefresh);
    connect(_summary, &SyncStatusSummary::syncStatusDetailStringChanged, this, scheduleRefresh);
    connect(_summary, &SyncStatusSummary::syncIconChanged, this, scheduleRefresh);
    connect(FolderMan::instance(), &FolderMan::folderSyncStateChange, this, scheduleRefresh);
    if (_user) {
        connect(_user.data(), &User::accountAlertChanged, this, scheduleRefresh);
        connect(_user.data(), &User::accountStateChanged, this, scheduleRefresh);
        _summary->loadForAccount(_user->accountState());
    }

    connectPanel();
    refresh();
    _panel->show();
    _panel->raise();
    _panel->activateWindow();
}

void TrayPanelController::connectPanel()
{
    connect(_panel, &TrayPanel::closed, this, [this] {
        s_controller = nullptr;
        s_closed.start();
        if (_systray) {
            _systray->setIsOpen(false);
        }
        _panel->deleteLater();
        deleteLater();
    });

    connect(_panel, &TrayPanel::openFolderRequested, this, [this] {
        _panel->close();
        if (_user) {
            _user->openLocalFolder();
        }
    });
    connect(_panel, &TrayPanel::openServerRequested, this, [this] {
        _panel->close();
        if (_user) {
            // The address of the server alone is the public page of the site.
            Utility::openBrowser(hubUrl(_user->accountState()->account()->url()));
        }
    });
    connect(_panel, &TrayPanel::openTrashRequested, this, [this] {
        _panel->close();
        if (!_user) {
            return;
        }
        auto syncFolders = QStringList{};
        const auto folders = FolderMan::instance()->map();
        for (const auto folder : folders) {
            if (folder->accountState() == _user->accountState().data()) {
                syncFolders.append(folder->path());
            }
        }
        if (const auto path = trashPath(syncFolders); !path.isEmpty()) {
            showInFileManager(path);
        } else {
            // Before the first synchronization the folder is not on the computer: the same files are on the site.
            Utility::openBrowser(trashUrl(_user->accountState()->account()->url()));
        }
    });
    connect(_panel, &TrayPanel::openSettingsRequested, this, [this] {
        _panel->close();
        if (_systray) {
            Q_EMIT _systray->openSettings();
        }
    });
    connect(_panel, &TrayPanel::openAlertRequested, this, [this] {
        _panel->close();
        if (_systray) {
            _systray->showActivitiesWindow();
        }
    });
    connect(_panel, &TrayPanel::reconnectRequested, this, [this] {
        _panel->close();
        if (_user) {
            _user->login();
        }
    });
    connect(_panel, &TrayPanel::pauseRequested, this, [this](const bool pause) {
        if (_systray) {
            _systray->setSyncIsPaused(pause);
        }
        refresh();
    });
    connect(_panel, &TrayPanel::openFileRequested, this, [this](const QString &path) {
        _panel->close();
        openFile(path);
    });
    connect(_panel, &TrayPanel::openPlaceRequested, this, [this](const QString &path) {
        _panel->close();
        // The folder can be gone too, together with the files that were deleted from it.
        auto place = path;
        while (!QFileInfo::exists(place) && QFileInfo(place).path() != place) {
            place = QFileInfo(place).path();
        }
        showInFileManager(place);
    });
}

void TrayPanelController::refresh()
{
    _panel->setState(state());
    place();
}

void TrayPanelController::place()
{
    _panel->move(trayPopupPosition(_panel->size(), _iconRect, _position));
}

TrayPanelState TrayPanelController::state() const
{
    auto state = TrayPanelState{};
    state.files = s_recentFiles->latest(TrayPanel::maximumFiles);

    if (_systray) {
        switch (_systray->syncControlState()) {
        case Systray::SyncControlState::Unavailable:
            state.syncControl = TrayPanelState::SyncControl::Unavailable;
            break;
        case Systray::SyncControlState::Pause:
            state.syncControl = TrayPanelState::SyncControl::Pause;
            break;
        case Systray::SyncControlState::Resume:
        case Systray::SyncControlState::PauseAndResume:
            state.syncControl = TrayPanelState::SyncControl::Resume;
            break;
        }
    }

    const auto theme = Theme::instance();
    const auto icon = _summary->syncIcon();
    state.statusText = _summary->syncStatusString();
    if (_summary->syncing()) {
        state.status = TrayPanelState::Status::Syncing;
        if (const auto detail = _summary->syncStatusDetailString(); !detail.isEmpty()) {
            state.statusText = QStringLiteral("%1, %2").arg(state.statusText, detail);
        }
    } else if (icon == theme->error()) {
        state.status = TrayPanelState::Status::Error;
    } else if (icon == theme->warning()) {
        state.status = TrayPanelState::Status::Attention;
    } else if (icon == theme->pause() || icon == theme->offline() || icon == theme->folderOffline()) {
        state.status = TrayPanelState::Status::Inactive;
    } else {
        state.statusText = QStringLiteral("Tudo sincronizado");
    }

    if (!_user) {
        return state;
    }

    state.hasLocalFolder = _user->hasLocalFolder();
    const auto accountState = _user->accountState();
    switch (TrayAccountMenuPolicy::reconnectMode(_user->isConnected(), accountState->isSignedOut(), _user->canLogout())) {
    case TrayAccountMenuPolicy::ReconnectMode::None:
        break;
    case TrayAccountMenuPolicy::ReconnectMode::SignIn:
        state.reconnectText = QStringLiteral("Entrar");
        break;
    case TrayAccountMenuPolicy::ReconnectMode::RetryConnection:
        state.reconnectText = QStringLiteral("Reconectar");
        break;
    }

    state.alertText = _user->accountAlert().value(QStringLiteral("title")).toString();
    if (!state.alertText.isEmpty() && !_summary->syncing()) {
        // The alert below already says what happened.
        state.statusText = QStringLiteral("Precisa da sua atenção");
        if (state.status == TrayPanelState::Status::Ok) {
            state.status = TrayPanelState::Status::Attention;
        }
    }
    return state;
}

}
