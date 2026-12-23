/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include "recentfiles.h"

#include <QElapsedTimer>
#include <QIcon>
#include <QList>
#include <QString>
#include <QWidget>

class QScrollArea;

namespace OCC
{

/** @brief Everything the tray panel shows. */
struct TrayPanelState
{
    enum class Status {
        Ok,
        Syncing,
        Attention,
        Error,
        Inactive,
    };

    /** @brief The action of the synchronization button. */
    enum class SyncControl {
        Unavailable,
        Pause,
        Resume,
    };

    QString statusText;
    Status status = Status::Ok;
    QString alertText; //!< A problem that needs the person, or empty.
    QString reconnectText; //!< Label of the button that connects the account again, or empty.
    SyncControl syncControl = SyncControl::Unavailable;
    bool hasLocalFolder = false;
    QList<RecentFile> files;
};

/**
 * @brief The panel that opens next to the tray icon: the state, the last files and the main actions.
 *
 * The panel only displays a state and reports clicks. It closes by itself when it loses the focus.
 * @ingroup gui
 */
class TrayPanel : public QWidget
{
    Q_OBJECT

public:
    /** @brief How many files fit in the panel. */
    static constexpr auto maximumFiles = 50;

    explicit TrayPanel(const QString &title, const QIcon &logo, QWidget *parent = nullptr);

    void setState(const TrayPanelState &state);

Q_SIGNALS:
    void openFolderRequested();
    void openServerRequested();
    void openTrashRequested();
    void pauseRequested(bool pause);
    void openSettingsRequested();
    void reconnectRequested();
    void openAlertRequested();
    void openFileRequested(const QString &path);
    void openPlaceRequested(const QString &path);

    /** @brief The panel was closed, by the person or by the program. */
    void closed();

protected:
    bool event(QEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    class TextLine;
    class ActionButton;
    class FileRow;

    void setFiles(const QList<RecentFile> &files);
    void fitContents();

    TextLine *_status = nullptr;
    TextLine *_noFiles = nullptr;
    ActionButton *_reconnect = nullptr;
    ActionButton *_alert = nullptr;
    ActionButton *_openFolder = nullptr;
    ActionButton *_syncControl = nullptr;
    QScrollArea *_list = nullptr;
    QList<FileRow *> _rows;
    TrayPanelState::SyncControl _syncControlAction = TrayPanelState::SyncControl::Unavailable;
    QElapsedTimer _shown;
};

}
