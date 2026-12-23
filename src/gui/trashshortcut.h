/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QByteArray>
#include <QString>
#include <QUrl>

/**
 * @brief The shortcut in the synchronization folder that opens the page of the deleted files.
 *
 * A shortcut and not a folder: what Explorer does to a folder would be done to the deleted files too.
 */
namespace OCC::TrashShortcut
{

/** @brief The content of the shortcut to this page. */
[[nodiscard]] QByteArray content(const QUrl &page);

/** @brief Creates the shortcut in the folder, or corrects it. Returns whether it is there with the right content. */
bool write(const QString &folderPath, const QUrl &page);

}
