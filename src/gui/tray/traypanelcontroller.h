/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include "accountfwd.h"
#include "recentfiles.h"
#include "syncfileitem.h"
#include "systray.h"

#include <QObject>
#include <QPointer>
#include <QRect>
#include <QTimer>
#include <QUrl>

#include <optional>
#include <utility>

namespace OCC
{

class SyncStatusSummary;
class TrayPanel;
class User;
struct TrayPanelState;

/**
 * @brief Feeds the tray panel with the state of the synchronization and carries out its actions.
 *
 * One controller exists while a panel is open.
 * @ingroup gui
 */
class TrayPanelController : public QObject
{
    Q_OBJECT

public:
    /** @brief Starts to remember the synchronized files. Must run before the first synchronization. */
    static void startRecording();

    /** @brief Opens the panel next to the tray icon. */
    static void open(Systray *systray, const QRect &iconRect, Systray::WindowPosition position);

    static void close();

    /**
     * @brief Whether the panel closed a moment ago.
     *
     * Clicking the tray icon takes the focus from an open panel, which closes it before the click arrives.
     */
    [[nodiscard]] static bool wasJustClosed();

    /** @brief What to remember about a completed item, or nothing when it does not belong in the panel. */
    [[nodiscard]] static std::optional<RecentFile::Kind> kindOf(const SyncFileItem &item);

    /**
     * @brief The same with the path to show.
     *
     * A file that goes to the folder with the deleted files counts as deleted from the folder where it was, and one that
     * comes from there as received. The files in that folder itself are never shown.
     */
    [[nodiscard]] static std::optional<std::pair<QString, RecentFile::Kind>> recentFileOf(const SyncFileItem &item);

    /** @brief The first page of the site for who is signed in. */
    [[nodiscard]] static QUrl hubUrl(const QUrl &server);

    /** @brief The page of the site with the files deleted in the last days. */
    [[nodiscard]] static QUrl trashUrl(const QUrl &server);

    /**
     * @brief The folder with the deleted files on this computer.
     * @param syncFolders Absolute paths of the synchronization folders of the account, with a trailing slash.
     * @return An empty string while the folder is not on the computer.
     */
    [[nodiscard]] static QString trashPath(const QStringList &syncFolders);

private:
    TrayPanelController(Systray *systray, const QRect &iconRect, Systray::WindowPosition position);

    static void recordItem(const QString &folderAlias, const SyncFileItemPtr &item);
    static void fillFromJournals();

    void connectPanel();
    void refresh();
    void place();
    [[nodiscard]] TrayPanelState state() const;

    QPointer<Systray> _systray;
    QPointer<User> _user;
    TrayPanel *_panel;
    SyncStatusSummary *_summary;
    QTimer _refreshTimer;
    QTimer _clockTimer;
    QRect _iconRect;
    Systray::WindowPosition _position;
};

}
