// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_SHELL_ISLAND_ISLAND_POPUP_H_
#define CUTEFISH_SHELL_ISLAND_ISLAND_POPUP_H_

#include <functional>
#include <memory>
#include <vector>

#include "base/signal.h"
#include "ui/view.h"

namespace cutefish::shell {

class ActivityModel;

// The island's expanded content: one block for each live activity.
class IslandPopup final : public ui::View
{
public:
    static constexpr double kWidth = 320;

    explicit IslandPopup(ActivityModel &model);
    ~IslandPopup() override;

    void refresh();
    void scheduleRefresh();

    double contentHeight() const { return m_contentHeight; }
    std::function<void()> onHeightChanged;

protected:
    void layout() override;
    void paint(ui::Painter &painter) override;

private:
    class Block;
    class RecordingBlock;
    class PrivacyBlock;
    class MediaBlock;

    ActivityModel &m_model;
    std::vector<Block *> m_blocks;
    double m_contentHeight = 0;
    bool m_refreshScheduled = false;
    base::Subscription m_changed;
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
};

} // namespace cutefish::shell

#endif // CUTEFISH_SHELL_ISLAND_ISLAND_POPUP_H_
