// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_SHELL_ISLAND_ISLAND_VIEW_H_
#define CUTEFISH_SHELL_ISLAND_ISLAND_VIEW_H_

#include <memory>
#include <optional>

#include "base/timer.h"
#include "shell/island/activity.h"
#include "ui/view.h"

namespace cutefish::ui {
class ImageView;
class Label;
class ThemeIcon;
class Transform;
class Window;
} // namespace cutefish::ui

namespace cutefish::shell {

class GlassPresenceAnimator;
class IslandPopup;
class Shell;
class ShellWindow;

// The compact pill in the menu bar, and the popup it opens.
class IslandView final : public ui::View
{
public:
    static constexpr double kIconSize = 24;

    IslandView(Shell *shell, ActivityModel &model);
    ~IslandView() override;

    // The width the island would like, secondary circle included.
    double desiredWidth() const;
    bool hasActivities() const { return m_hasPrimary; }
    bool recording() const { return m_hasPrimary && m_primary.id == "recording"; }

    void setIconOnly(bool iconOnly);
    bool iconOnly() const { return m_iconOnly; }
    // Called after the bar positions the island and changes its visibility.
    void updateTimer();

    bool isExpanded() const { return m_expanded; }
    bool isPinned() const { return m_pinned; }
    void collapse();
    void toggle();

    void updateLook();

    std::function<void()> onLayoutChanged;

protected:
    void layout() override;
    void paint(ui::Painter &painter) override;
    bool acceptsPointer() const override { return m_hasPrimary; }
    void pointerPress(const ui::PointerEvent &event) override;
    void pointerRelease(const ui::PointerEvent &event) override;

private:
    void refresh();
    void open();
    void autoExpand();
    void updateElapsed();
    void updatePillWidth();
    void updatePopupPlacement();
    void applyPopupPresence();
    void resizePopup();
    void finishClose();
    ShellWindow *popupShellWindow() const;
    double primaryPillWidth() const;
    ui::RectF pillRect() const;
    ui::RectF anchorRect() const;

    Shell *m_shell;
    ActivityModel &m_model;
    Activity m_primary;
    std::optional<Activity> m_secondary;
    bool m_hasPrimary = false;
    bool m_hadRecording = false;
    bool m_iconOnly = false;
    bool m_pressed = false;
    ui::PointF m_pressPosition;
    double m_lastDesired = 0;

    ui::Label *m_elapsed = nullptr;
    ui::ThemeIcon *m_appIcon = nullptr;
    ui::ImageView *m_cover = nullptr;
    ui::ImageView *m_secondaryCover = nullptr;

    bool m_expanded = false;
    bool m_pinned = false;
    std::unique_ptr<ui::Window> m_popup;
    std::unique_ptr<GlassPresenceAnimator> m_presence;
    IslandPopup *m_popupContent = nullptr;
    double m_popupHeight = 0;
    ui::RectF m_lastAnchor;

    base::Timer m_elapsedTimer;
    base::Timer m_autoCollapse;
    base::Subscription m_changed;
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
};

} // namespace cutefish::shell

#endif // CUTEFISH_SHELL_ISLAND_ISLAND_VIEW_H_
