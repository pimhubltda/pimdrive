/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "trashshortcut.h"

#include "csync_exclude.h"
#include "filesystem.h"

#include <QDir>
#include <QFile>
#include <QLoggingCategory>

namespace OCC::TrashShortcut
{

Q_LOGGING_CATEGORY(lcTrashShortcut, "nextcloud.gui.trashshortcut", QtInfoMsg)

namespace
{

// The recycle bin in the icons of Windows.
constexpr auto iconLibrary = "System32\\shell32.dll";
constexpr auto iconIndex = 31;

}

QByteArray content(const QUrl &page)
{
    const auto icon = QDir::toNativeSeparators(QDir(qEnvironmentVariable("SystemRoot", QStringLiteral("C:\\Windows"))).absolutePath()) + QLatin1Char('\\') + QLatin1String(iconLibrary);
    return "[InternetShortcut]\r\nURL=" + page.toEncoded() + "\r\nIconFile=" + icon.toLocal8Bit() + "\r\nIconIndex=" + QByteArray::number(iconIndex) + "\r\n";
}

bool write(const QString &folderPath, const QUrl &page)
{
    const auto path = QDir(folderPath).filePath(QLatin1String(trashShortcutFileName));
    const auto wanted = content(page);
    if (auto existing = QFile{path}; existing.open(QIODevice::ReadOnly) && existing.readAll() == wanted) {
        return true;
    }
    if (!QDir(folderPath).exists()) {
        return false;
    }

#ifdef Q_OS_WIN
    const auto writable = FileSystem::FilePermissionsRestore{folderPath, FileSystem::FolderPermissions::ReadWrite};
#endif
    // Written directly: a temporary file next to it would be synchronized.
    auto shortcut = QFile{path};
    if (!shortcut.open(QIODevice::WriteOnly | QIODevice::Truncate) || shortcut.write(wanted) != wanted.size() || !shortcut.flush()) {
        qCWarning(lcTrashShortcut) << "Could not create the shortcut" << path << shortcut.errorString();
        return false;
    }
    return true;
}

}
