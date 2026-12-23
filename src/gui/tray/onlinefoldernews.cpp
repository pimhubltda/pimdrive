/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "onlinefoldernews.h"

#include "account.h"
#include "networkjobs.h"
#include "recentfiles.h"

#include <QDateTime>
#include <QLoggingCategory>

#include <algorithm>
#include <chrono>
#include <memory>

using namespace std::chrono_literals;

namespace OCC
{

Q_LOGGING_CATEGORY(lcOnlineFolderNews, "nextcloud.gui.onlinefoldernews", QtInfoMsg)

namespace
{

constexpr auto defaultDelay = 3000ms;
constexpr auto maximumRequests = 40;
constexpr auto maximumDepth = 2;
constexpr auto maximumFilesOfFolder = 30;

}

OnlineFolderNews::OnlineFolderNews(RecentFiles *recentFiles, QObject *parent)
    : QObject(parent)
    , _recentFiles(recentFiles)
{
    _timer.setSingleShot(true);
    _timer.setInterval(defaultDelay);
    connect(&_timer, &QTimer::timeout, this, &OnlineFolderNews::next);
}

void OnlineFolderNews::setDelay(const int delay)
{
    _timer.setInterval(delay);
}

void OnlineFolderNews::look(const AccountPtr &account, const QString &root, const QString &remoteRoot, const QString &folder)
{
    enqueue({account, root, remoteRoot, folder});
    if (!_isListing) {
        // Documents often arrive one after the other.
        _timer.start();
    }
}

void OnlineFolderNews::enqueue(const Request &request)
{
    const auto isWaiting = std::any_of(_requests.cbegin(), _requests.cend(), [&request](const Request &other) {
        return other.root == request.root && other.folder == request.folder;
    });
    if (!isWaiting && _requests.size() < maximumRequests) {
        _requests.append(request);
    }
}

void OnlineFolderNews::next()
{
    if (!_isListing && !_requests.isEmpty() && _recentFiles) {
        list(_requests.takeFirst());
    }
}

void OnlineFolderNews::list(const Request &request)
{
    struct Listing
    {
        bool isFirst = true;
        QList<RecentFile> files;
    };
    const auto listing = std::make_shared<Listing>();
    _isListing = true;

    const auto job = new LsColJob(request.account, QString{request.remoteRoot + request.folder});
    job->setProperties({"resourcetype", "getetag", "http://nextcloud.org/ns:upload_time"});
    connect(job, &LsColJob::directoryListingIterated, this, [this, listing, request](const QString &path, const QMap<QString, QString> &properties) {
        if (listing->isFirst) {
            // The folder itself.
            listing->isFirst = false;
            return;
        }
        const auto relativePath = QString{request.folder + QLatin1Char('/') + path.section(QLatin1Char('/'), -1)};
        if (properties.value(QStringLiteral("resourcetype")).contains(QLatin1String("collection"))) {
            const auto version = properties.value(QStringLiteral("getetag")).toUtf8();
            if (request.depth < maximumDepth && _innerFolders.value(request.root + relativePath) != version) {
                _innerFolders.insert(request.root + relativePath, version);
                enqueue({request.account, request.root, request.remoteRoot, relativePath, request.depth + 1});
            }
            return;
        }
        // When the file arrived at the server, or changed there. Its own date can be much older.
        auto ok = false;
        const auto seconds = properties.value(QStringLiteral("upload_time")).toLongLong(&ok);
        if (ok && seconds > 0) {
            listing->files.append({request.root, relativePath, RecentFile::Kind::Received, QDateTime::fromSecsSinceEpoch(seconds)});
        }
    });
    connect(job, &LsColJob::finishedWithoutError, this, [this, listing, request] {
        auto &files = listing->files;
        std::stable_sort(files.begin(), files.end(), [](const RecentFile &left, const RecentFile &right) {
            return left.when > right.when;
        });
        if (files.size() > maximumFilesOfFolder) {
            files.resize(maximumFilesOfFolder);
        }
        if (_recentFiles) {
            _recentFiles->setOnlineFiles(request.root, request.folder, files);
        }
    });
    connect(job, &LsColJob::finishedWithError, this, [request] {
        qCInfo(lcOnlineFolderNews) << "Could not list" << request.folder;
    });
    // However the job ends.
    connect(job, &QObject::destroyed, this, [this] {
        _isListing = false;
        next();
    });
    job->start();
}

}
