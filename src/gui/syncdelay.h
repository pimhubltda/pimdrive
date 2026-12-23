/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QtGlobal>

#include <chrono>
#include <cmath>

namespace OCC
{

/**
 * @brief How long the program waits before it synchronizes a change: the shortest time that is still safe
 *
 * A file that was just written may not be complete, so it has to be left alone for a moment. A deleted file has nothing
 * to wait for. Many changes in a row are synchronized together, but not only after the last of them.
 */
class SyncDelay
{
public:
    /** For a written file: a bit more than SyncEngine::minimumFileAgeForUpload, which skips the younger ones. */
    static constexpr auto afterWritten = std::chrono::milliseconds{1100};
    /** For a deleted one, counted from the last of the group. */
    static constexpr auto afterRemoved = std::chrono::milliseconds{300};
    /** For the second look at the files before a deletion goes to the server (SyncEngine::shouldRestartSync). */
    static constexpr auto beforeSecondLook = std::chrono::milliseconds{600};
    /** While files keep being written, one after the other, they are synchronized at least this often. */
    static constexpr auto longestWait = std::chrono::milliseconds{3000};
    /** The synchronizations that take up to this long can follow each other without a pause. */
    static constexpr auto shortSync = std::chrono::milliseconds{2000};

    /**
     * @param pending what is left of the delay that is running, or a negative time without one
     * @param sinceFirst how long ago the first change of the group was
     */
    [[nodiscard]] static std::chrono::milliseconds next(const bool wasRemoved, const std::chrono::milliseconds pending, const std::chrono::milliseconds sinceFirst)
    {
        if (wasRemoved) {
            return qMax(afterRemoved, pending);
        }
        return pending.count() < 0 ? afterWritten : qMin(afterWritten, qMax(std::chrono::milliseconds{0}, longestWait - sinceFirst));
    }

    /** The pause after a synchronization, by how long it took. */
    [[nodiscard]] static std::chrono::milliseconds pauseAfter(const std::chrono::milliseconds lastDuration)
    {
        if (lastDuration <= shortSync) {
            return std::chrono::milliseconds{0};
        }
        // 10s   -> 5s pause
        //  1min -> 12s pause
        //  1h   -> 90s pause
        return std::chrono::milliseconds{static_cast<qint64>(std::sqrt(static_cast<double>(lastDuration.count())) / 20.0 * 1000.0)};
    }
};

}
