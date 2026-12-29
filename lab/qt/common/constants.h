/*
 * SPDX-FileCopyrightText: 2021 Nextcloud GmbH and Nextcloud contributors
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QLatin1String>
#include <QStringView>
#include <QtGlobal>

namespace OCC {
namespace Constants {
    constexpr qint32 e2EeTagSize = 16;

    /** PIMHub LTDA: the folder at the top of the server with the deleted files, from which nothing is ever synchronized away. */
    constexpr auto trashFolderName = "Lixeira";

    /** PIMHub LTDA: whether the path, relative to the synchronization folder, is the folder with the deleted files or below it. */
    inline bool isInTrashFolder(const QStringView path)
    {
        const auto name = QLatin1String{trashFolderName};
        return path.startsWith(name, Qt::CaseInsensitive) && (path.size() == name.size() || path.at(name.size()) == QLatin1Char{'/'});
    }
}
}
