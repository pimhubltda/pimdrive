/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "onlinefolderopener.h"

#include <QDir>
#include <QLoggingCategory>
#include <QProcess>
#include <QTimer>

#include <chrono>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

using namespace std::chrono_literals;

namespace OCC
{

Q_LOGGING_CATEGORY(lcOnlineFolderOpener, "nextcloud.gui.onlinefolderopener", QtInfoMsg)

namespace
{

// The server lists the folder in the meantime. The synchronization waits no longer than this.
constexpr auto timeout = 60s;

}

OnlineFolderOpener::OnlineFolderOpener(QObject *parent)
    : QObject(parent)
{
}

bool OnlineFolderOpener::isBusy() const
{
    return !_folders.isEmpty();
}

void OnlineFolderOpener::open(const QStringList &folderPaths)
{
#ifdef Q_OS_WIN
    if (folderPaths.isEmpty() || _folders.contains(folderPaths.last())) {
        return;
    }
    const auto folderPath = folderPaths.last();
    _folders.insert(folderPath);
    qCInfo(lcOnlineFolderOpener) << "Something new in a folder that is only online, opening it" << folderPath;

    auto arguments = QStringLiteral("/d /c dir /a /b");
    for (const auto &path : folderPaths) {
        arguments += QStringLiteral(" \"%1\"").arg(QDir::toNativeSeparators(path));
    }

    const auto lister = new QProcess(this);
    lister->setProgram(QDir(qEnvironmentVariable("SystemRoot", QStringLiteral("C:\\Windows"))).filePath(QStringLiteral("System32/cmd.exe")));
    lister->setNativeArguments(arguments);
    lister->setStandardOutputFile(QProcess::nullDevice());
    lister->setStandardErrorFile(QProcess::nullDevice());
    lister->setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *process) {
        process->flags |= CREATE_NO_WINDOW;
    });
    connect(lister, &QProcess::finished, this, [this, lister, folderPath] {
        lister->deleteLater();
        done(folderPath);
    });
    connect(lister, &QProcess::errorOccurred, this, [this, lister, folderPath](const QProcess::ProcessError error) {
        // Every other error also finishes the process.
        if (error == QProcess::FailedToStart) {
            qCWarning(lcOnlineFolderOpener) << "Could not open" << folderPath << lister->errorString();
            lister->deleteLater();
            done(folderPath);
        }
    });
    QTimer::singleShot(timeout, lister, &QProcess::kill);
    lister->start();
#else
    Q_UNUSED(folderPaths)
#endif
}

void OnlineFolderOpener::done(const QString &folderPath)
{
    if (_folders.remove(folderPath) && _folders.isEmpty()) {
        Q_EMIT finished();
    }
}

}
