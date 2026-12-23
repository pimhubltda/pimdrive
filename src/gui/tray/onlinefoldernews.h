/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include "accountfwd.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QTimer>

namespace OCC
{

class RecentFiles;

/**
 * @brief Finds the names of the files that arrived in folders whose content is only online, for the tray panel.
 *
 * The synchronization knows that such a folder changed, but does not look inside. This asks the server, one folder at a
 * time and a moment after the last change, and never touches the folder on the computer.
 * @ingroup gui
 */
class OnlineFolderNews : public QObject
{
    Q_OBJECT

public:
    explicit OnlineFolderNews(RecentFiles *recentFiles, QObject *parent = nullptr);

    /**
     * @brief Looks for new files in the folder.
     * @param root Absolute path of the synchronization folder.
     * @param remoteRoot The folder of the server that is synchronized with it, with a slash at the end.
     * @param folder Path below both.
     */
    void look(const AccountPtr &account, const QString &root, const QString &remoteRoot, const QString &folder);

    /** @brief How long to wait for further changes, in milliseconds. */
    void setDelay(int delay);

private:
    struct Request
    {
        AccountPtr account;
        QString root;
        QString remoteRoot;
        QString folder;
        int depth = 0;
    };

    void enqueue(const Request &request);
    void next();
    void list(const Request &request);

    QPointer<RecentFiles> _recentFiles;
    QList<Request> _requests;
    QHash<QString, QByteArray> _innerFolders; //!< The version of each inner folder that was already listed.
    QTimer _timer;
    bool _isListing = false;
};

}
