/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include "trashfolder.h"

/** @brief What the user sees of the folder with the deleted files: the question before a file is gone, and the answers. */
namespace OCC::TrashQuestion
{

/** @brief Asks, without blocking, and deletes the files for good when the user confirms. Files join a question still open. */
void ask(TrashFolder *trash, const QStringList &names);

/** @brief Says that the files are back, or why something did not work. */
void showResult(TrashFolder::Action action, bool success, const QString &message);

}
