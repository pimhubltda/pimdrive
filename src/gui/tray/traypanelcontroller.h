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
     * @brief What to remember about a folder with its content only online, or nothing for any other item.
     *
     * The synchronization knows that something changed inside such a folder, but not which files.
     */
    [[nodiscard]] static std::optional<RecentFile::Kind> kindOfOnlineFolder(const SyncFileItem &item);

    /** @brief The page of the site with the files deleted in the last days. */
    [[nodiscard]] static QUrl trashUrl(const QUrl &server);

private:
    TrayPanelController(Systray *systray, const QRect &iconRect, Systray::WindowPosition position);

    static void recordItem(const QString &folderAlias, const SyncFileItemPtr &item);
    static void recordOnlineFolder(const QString &folderAlias, const SyncFileItemPtr &item);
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
