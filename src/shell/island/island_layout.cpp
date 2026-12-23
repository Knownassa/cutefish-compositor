// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "shell/island/island_layout.h"

#include <algorithm>

#include "shell/island/activity.h"

namespace cutefish::shell {

IslandLayout islandLayout(double barWidth, double barHeight, double gapStart, double gapEnd, double pillWidth,
                          double iconSize)
{
    IslandLayout result;
    if (barWidth <= 0 || barHeight <= 0 || pillWidth <= 0)
        return result;
    const double start = std::max(0.0, gapStart);
    const double end = std::min(barWidth, gapEnd);
    const double gap = end - start;
    if (gap <= 0)
        return result;

    const auto place = [&](double width) {
        const double centred = (barWidth - width) / 2;
        return std::clamp(centred, start, end - width);
    };

    if (pillWidth <= gap) {
        result.rect = {place(pillWidth), 0, pillWidth, barHeight};
        return result;
    }
    if (iconSize > 0 && iconSize <= gap) {
        result.rect = {place(iconSize), 0, iconSize, barHeight};
        result.iconOnly = true;
        return result;
    }
    result.rect = {};
    return result;
}

bool stopItemVisible(bool recording, const IslandLayout &layout)
{
    return recording && !layout.visible();
}

bool needsElapsedTimer(const Activity *activity)
{
    return activity && activity->priority == ActivityPriority::Recording;
}

} // namespace cutefish::shell
