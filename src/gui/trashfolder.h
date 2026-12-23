/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include "accountfwd.h"
#include "common/constants.h"

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QTimer>

#include <functional>

namespace OCC
{

/**
 * @brief Restores the deleted files that the server keeps in the folder "Lixeira", or deletes them for good.
 *
 * The synchronization never deletes from that folder: the server refuses it, and what disappears from there on the
 * computer is brought back. Only a request of the user, confirmed, deletes a file for good. This is the request, made
 * from the context menu of Explorer or by deleting a file in the folder.
 * @ingroup gui
 */
class TrashFolder : public QObject
{
    Q_OBJECT

public:
    enum class Action {
        Restore,
        DeleteForGood,
    };

    /** @brief The folder with the deleted files, at the top of the synchronization folder. */
    static constexpr auto folderName = Constants::trashFolderName;

    /** @brief The shortcut to the page with the deleted files that the version 1.0.19 put in the folder. */
    static constexpr auto oldShortcutName = "Lixeira.url";

    /**
     * @param localPath Absolute path of the synchronization folder, with a trailing slash.
     * @param remotePath The folder of the server it shows, with a trailing slash.
     */
    TrashFolder(const AccountPtr &account, const QString &localPath, const QString &remotePath, QObject *parent = nullptr);

    /** @brief Whether the path, relative to the synchronization folder, is the folder with the deleted files or below it. */
    [[nodiscard]] static bool contains(const QString &relativePath);

    /** @brief The name of a deleted file, or an empty string when the path is not a file of the folder. */
    [[nodiscard]] static QString fileName(const QString &relativePath);

    /** @brief The question before the files are deleted for good. */
    [[nodiscard]] static QString question(const QStringList &names);

    /** @brief Removes the shortcut of the version 1.0.19, and nothing else with its name. */
    static void removeOldShortcut(const QString &localPath);

    void restore(const QStringList &names);

    /** @brief Without asking: the user has already confirmed. */
    void deleteForGood(const QStringList &names);

    /**
     * @brief Notes how the system identifies each file of the folder, to recognize one that the user moves.
     *
     * The file ID in the journal is not enough: it lacks the part that Windows asks for to find the file again.
     */
    void rememberFiles();

    /**
     * @brief A file was removed from the folder on the computer, while the program was looking.
     *
     * The user may have deleted it, or dragged it to another folder. The files that were deleted together are asked for
     * together.
     * @param inode Its file ID in the journal. 0 when it is not known.
     */
    void noteRemoved(const QString &name, quint64 inode);

    /** @brief How long to wait for more files. */
    void setDelay(int milliseconds);

    /** @brief Exchanges the check for a file that was moved, instead of deleted. For the tests. */
    void setMovedCheck(const std::function<bool(quint64)> &wasMoved);

Q_SIGNALS:
    /** @brief The user deleted these files in the folder: @p deleteForGood after the user confirms it. */
    void confirmationNeeded(const QStringList &names);

    /** @brief The server answered. The synchronization shows the result. */
    void finished(OCC::TrashFolder::Action action, bool success, const QString &message);

private:
    struct Removed
    {
        QString name;
        quint64 inode = 0;
    };

    void askForRemoved();
    void send(Action action, const QStringList &names);
    void post(Action action, const QStringList &ids);
    [[nodiscard]] bool wasMoved(const Removed &removed) const;

    AccountPtr _account;
    QString _localPath;
    QString _remotePath;
    QList<Removed> _removed;
    QHash<QString, quint64> _fileIds;
    QTimer _timer;
    std::function<bool(quint64)> _movedCheck;
};

}
