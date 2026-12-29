/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTimer>

namespace OCC
{

class SyncFileItem;

/**
 * @brief Has Explorer show the new state of what the synchronization finished.
 *
 * Explorer reads the state of a file when the file enters the list of the window. When the synchronization makes a placeholder of it, Explorer does
 * not read it again: what the user dropped in the folder kept the arrows of a pending file until the window was opened again. The same goes for
 * the folders above, whose state Windows makes from what is in them. Explorer sees the other changes by itself, such as the contents that come
 * from the server when the file is opened, and the space that is freed.
 *
 * Only what is shown in each line is read again. What is selected, the part of the list that the user sees and a name that the user is
 * typing stay.
 * @ingroup gui
 */
class ExplorerStatus : public QObject
{
    Q_OBJECT

public:
    /** @param localPath Absolute path of the synchronization folder. */
    explicit ExplorerStatus(const QString &localPath, QObject *parent = nullptr);

    /** @brief The state of this item, also after an error, is the one that stays. */
    void itemCompleted(const SyncFileItem &item);

    /** @brief The folders get their state at the end. */
    void syncFinished();

Q_SIGNALS:
    /**
     * @param paths Absolute paths of the files and folders that Explorer reads again.
     * @param wholeFolders Absolute paths of the folders with too many changes for one notice each.
     */
    void refreshed(const QStringList &paths, const QStringList &wholeFolders);

private:
    void add(const QString &path);
    void refresh();

    QString _localPath;
    /** Relative to the synchronization folder, which is the empty path. */
    QSet<QString> _changed;
    QSet<QString> _folders;
    QTimer _soon;
};

}
