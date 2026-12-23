// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_SHELL_ISLAND_ISLAND_LAYOUT_H_
#define CUTEFISH_SHELL_ISLAND_ISLAND_LAYOUT_H_

#include "ui/geometry.h"

namespace cutefish::shell {

class Activity;

struct IslandLayout {
    // In the bar's coordinates.
    ui::RectF rect;
    bool iconOnly = false;

    bool visible() const { return rect.width > 0 && rect.height > 0; }
};

// Places the compact island in the free gap between the app menus and the
// status icons. It stays centred on the bar when it fits; otherwise it moves
// into the gap, shrinks to its icon, or hides rather than cover a menu.
IslandLayout islandLayout(double barWidth, double barHeight, double gapStart, double gapEnd, double pillWidth,
                          double iconSize);

// The bar's own stop square returns when the island cannot show the recording.
bool stopItemVisible(bool recording, const IslandLayout &layout);

// Only a recording shows ticking time.
bool needsElapsedTimer(const Activity *activity);

} // namespace cutefish::shell

#endif // CUTEFISH_SHELL_ISLAND_ISLAND_LAYOUT_H_
