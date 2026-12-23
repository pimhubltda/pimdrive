/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "recentfiles.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStringList>

#include <algorithm>
#include <chrono>

using namespace std::chrono_literals;

namespace OCC
{

namespace
{

constexpr auto saveDelay = 3s;
constexpr auto secondsPerMinute = 60;
constexpr auto secondsPerHour = 60 * secondsPerMinute;
const auto processesFolder = QStringLiteral("Processos");

QString kindKey(const RecentFile::Kind kind)
{
    switch (kind) {
    case RecentFile::Kind::Sent:
        return QStringLiteral("sent");
    case RecentFile::Kind::Received:
        return QStringLiteral("received");
    case RecentFile::Kind::Updated:
        return QStringLiteral("updated");
    case RecentFile::Kind::Renamed:
        return QStringLiteral("renamed");
    }
    return {};
}

RecentFile::Kind kindFromKey(const QString &key)
{
    for (const auto kind : {RecentFile::Kind::Sent, RecentFile::Kind::Updated, RecentFile::Kind::Renamed}) {
        if (kindKey(kind) == key) {
            return kind;
        }
    }
    return RecentFile::Kind::Received;
}

}

QString RecentFile::path() const
{
    return QDir(root).filePath(relativePath);
}

QString RecentFile::fileName() const
{
    return relativePath.section(QLatin1Char('/'), -1);
}

QString RecentFile::verb() const
{
    switch (kind) {
    case Kind::Sent:
        return QStringLiteral("Enviado para");
    case Kind::Received:
        return QStringLiteral("Recebido em");
    case Kind::Updated:
        return QStringLiteral("Atualizado em");
    case Kind::Renamed:
        return QStringLiteral("Renomeado em");
    }
    return {};
}

RecentFile::Place RecentFile::place() const
{
    auto folders = relativePath.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    if (!folders.isEmpty()) {
        folders.removeLast();
    }
    if (folders.isEmpty()) {
        return {QDir(root).dirName(), QDir::cleanPath(root)};
    }
    if (folders.size() > 1 && folders.constFirst() == processesFolder) {
        folders = folders.first(2);
    }
    return {folders.constLast(), QDir(root).filePath(folders.join(QLatin1Char('/')))};
}

QString RecentFile::elapsedText(const QDateTime &when, const QDateTime &now)
{
    const auto seconds = when.secsTo(now);
    if (seconds < secondsPerMinute) {
        return QStringLiteral("agora");
    }
    if (seconds < secondsPerHour) {
        const auto minutes = seconds / secondsPerMinute;
        return minutes == 1 ? QStringLiteral("há 1 minuto") : QStringLiteral("há %1 minutos").arg(minutes);
    }

    const auto days = when.date().daysTo(now.date());
    if (days == 0 || seconds < 12 * secondsPerHour) {
        const auto hours = seconds / secondsPerHour;
        return hours == 1 ? QStringLiteral("há 1 hora") : QStringLiteral("há %1 horas").arg(hours);
    }
    if (days == 1) {
        return QStringLiteral("ontem, %1").arg(when.toString(QStringLiteral("HH:mm")));
    }
    return when.toString(when.date().year() == now.date().year() ? QStringLiteral("dd/MM, HH:mm") : QStringLiteral("dd/MM/yyyy"));
}

RecentFiles::RecentFiles(const QString &storagePath, QObject *parent)
    : QObject(parent)
    , _storagePath(storagePath)
{
    _saveTimer.setSingleShot(true);
    _saveTimer.setInterval(saveDelay);
    connect(&_saveTimer, &QTimer::timeout, this, &RecentFiles::save);
    load();
}

RecentFiles::~RecentFiles()
{
    if (_saveTimer.isActive()) {
        save();
    }
}

void RecentFiles::add(const RecentFile &file)
{
    if (file.relativePath.isEmpty()) {
        return;
    }
    forget(file.root, file.relativePath);
    _files.prepend(file);
    if (_files.size() > maximumStoredFiles) {
        _files.resize(maximumStoredFiles);
    }
    scheduleSave();
    Q_EMIT changed();
}

void RecentFiles::remove(const QString &root, const QString &relativePath)
{
    if (forget(root, relativePath)) {
        scheduleSave();
        Q_EMIT changed();
    }
}

void RecentFiles::replaceAll(const QList<RecentFile> &files)
{
    _files = files.first(qMin(files.size(), qsizetype{maximumStoredFiles}));
    scheduleSave();
    Q_EMIT changed();
}

bool RecentFiles::isEmpty() const
{
    return _files.isEmpty();
}

QList<RecentFile> RecentFiles::existingFiles(const int limit) const
{
    auto files = QList<RecentFile>{};
    for (const auto &file : _files) {
        if (files.size() >= limit) {
            break;
        }
        if (QFileInfo::exists(file.path())) {
            files.append(file);
        }
    }
    return files;
}

bool RecentFiles::forget(const QString &root, const QString &relativePath)
{
    const auto folderPrefix = QString{relativePath + QLatin1Char('/')};
    return _files.removeIf([&](const RecentFile &file) {
        return file.root == root && (file.relativePath == relativePath || file.relativePath.startsWith(folderPrefix));
    }) > 0;
}

void RecentFiles::scheduleSave()
{
    // Not restarted while it runs: a long synchronization must not postpone saving forever.
    if (!_storagePath.isEmpty() && !_saveTimer.isActive()) {
        _saveTimer.start();
    }
}

void RecentFiles::save()
{
    _saveTimer.stop();
    if (_storagePath.isEmpty()) {
        return;
    }

    auto entries = QJsonArray{};
    for (const auto &file : std::as_const(_files)) {
        entries.append(QJsonObject{
            {QStringLiteral("root"), file.root},
            {QStringLiteral("path"), file.relativePath},
            {QStringLiteral("kind"), kindKey(file.kind)},
            {QStringLiteral("when"), file.when.toUTC().toString(Qt::ISODate)},
        });
    }

    auto storage = QSaveFile{_storagePath};
    if (storage.open(QIODevice::WriteOnly)) {
        storage.write(QJsonDocument{entries}.toJson(QJsonDocument::Compact));
        storage.commit();
    }
}

void RecentFiles::load()
{
    auto storage = QFile{_storagePath};
    if (_storagePath.isEmpty() || !storage.open(QIODevice::ReadOnly)) {
        return;
    }

    const auto entries = QJsonDocument::fromJson(storage.readAll()).array();
    for (const auto &value : entries) {
        const auto entry = value.toObject();
        const auto file = RecentFile{
            entry.value(QStringLiteral("root")).toString(),
            entry.value(QStringLiteral("path")).toString(),
            kindFromKey(entry.value(QStringLiteral("kind")).toString()),
            QDateTime::fromString(entry.value(QStringLiteral("when")).toString(), Qt::ISODate).toLocalTime(),
        };
        if (!file.root.isEmpty() && !file.relativePath.isEmpty() && file.when.isValid() && _files.size() < maximumStoredFiles) {
            _files.append(file);
        }
    }
}

}
