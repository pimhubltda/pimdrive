/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QString>
#include <QTimer>

namespace OCC
{

/** @brief A synchronized file shown in the tray panel. */
struct RecentFile
{
    /** @brief What the synchronization did with the file. */
    enum class Kind {
        Sent,
        Received,
        Updated,
        Renamed,
    };

    /** @brief The folder named next to a file, which opens when its name is clicked. */
    struct Place
    {
        QString name;
        QString path;
    };

    QString root; //!< Absolute path of the synchronization folder.
    QString relativePath; //!< Path below the synchronization folder, with forward slashes.
    Kind kind = Kind::Received;
    QDateTime when;

    [[nodiscard]] QString path() const;
    [[nodiscard]] QString fileName() const;

    /** @brief Describes the synchronization as a prefix for the place, such as "Enviado para". */
    [[nodiscard]] QString verb() const;

    /**
     * @brief The client folder of a file below "Processos", otherwise the folder that contains the file.
     *
     * A file at the top of the synchronization folder has the synchronization folder itself as its place.
     */
    [[nodiscard]] Place place() const;

    /** @brief How long ago @p when was, as a short text. */
    [[nodiscard]] static QString elapsedText(const QDateTime &when, const QDateTime &now);
};

/**
 * @brief Remembers the last synchronized files, also across restarts.
 * @ingroup gui
 */
class RecentFiles : public QObject
{
    Q_OBJECT

public:
    /** @brief More than the panel shows, so that it stays filled when files are deleted. */
    static constexpr auto maximumStoredFiles = 30;

    /** @param storagePath The JSON file that keeps the list, or an empty string to keep it in memory only. */
    explicit RecentFiles(const QString &storagePath, QObject *parent = nullptr);
    ~RecentFiles() override;

    void add(const RecentFile &file);

    /** @brief Forgets the file, or every file below the folder, with this path. */
    void remove(const QString &root, const QString &relativePath);

    /** @brief Exchanges the list for these files, given newest first. */
    void replaceAll(const QList<RecentFile> &files);

    [[nodiscard]] bool isEmpty() const;

    /** @brief The most recent files that still exist, newest first. */
    [[nodiscard]] QList<RecentFile> existingFiles(int limit) const;

    void save();

Q_SIGNALS:
    void changed();

private:
    void load();
    bool forget(const QString &root, const QString &relativePath);
    void scheduleSave();

    QString _storagePath;
    QList<RecentFile> _files;
    QTimer _saveTimer;
};

}
