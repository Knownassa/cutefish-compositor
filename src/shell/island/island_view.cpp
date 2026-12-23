// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "shell/island/island_view.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>

#include "base/event_loop.h"
#include "compositor/surface.h"
#include "core/look.h"
#include "core/main_loop.h"
#include "shell/glass_presence.h"
#include "shell/island/island_art.h"
#include "shell/island/island_layout.h"
#include "shell/island/island_popup.h"
#include "shell/shell.h"
#include "shell/shell_data.h"
#include "shell/shell_host.h"
#include "shell/shell_style.h"
#include "shell/shell_window.h"
#include "ui/embedded_window.h"
#include "ui/icon.h"
#include "ui/image_view.h"
#include "ui/keys.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/theme.h"
#include "ui/window.h"

namespace cutefish::shell {

namespace {

constexpr double kBarHeight = 32;
constexpr double kPillHeight = 26;
constexpr double kPillY = 3;
constexpr double kPillRadius = 13;
constexpr double kPad = 9;
constexpr double kDot = 8;
constexpr double kGap = 6;
constexpr double kGlyph = 16;
constexpr double kAppIcon = 18;
constexpr double kSmallGap = 4;
constexpr double kCover = 20;
constexpr double kBars = 16;
constexpr double kSecondary = 20;
constexpr double kSecondaryGap = 4;
constexpr double kPopupRadius = 16;
constexpr auto kAutoCollapseDelay = std::chrono::seconds(3);

ui::Color darkText()
{
    return ui::Theme::dark().text;
}

ui::Color pillFill()
{
    return ui::Theme::dark().background;
}

const PresenceStyle &islandPresenceStyle()
{
    if (const std::optional<PresenceStyle> &presence = shellStyle().controlCenter.presence)
        return *presence;
    static const PresenceStyle fallback = [] {
        PresenceStyle style;
        style.open = {26, 260};
        style.close = {30, 200};
        style.tint = 1.15;
        style.swell = 0.04;
        style.rise = 6;
        return style;
    }();
    return fallback;
}

ui::PopupPlacement placementAt(const ui::RectF &anchor)
{
    ui::PopupPlacement placement;
    placement.anchorRect = anchor;
    placement.anchor = ui::PopupAnchor::Bottom;
    placement.gravity = ui::PopupAnchor::Bottom;
    placement.offset = {0, 6};
    placement.flipX = false;
    placement.flipY = false;
    placement.slide = false;
    return placement;
}

bool isRecordingActivity(const Activity &activity)
{
    return activity.priority == ActivityPriority::Recording;
}

bool isPrivacyActivity(const Activity &activity)
{
    return activity.priority == ActivityPriority::Privacy;
}

} // namespace

IslandView::IslandView(Shell *shell, ActivityModel &model)
    : m_shell(shell)
    , m_model(model)
{
    setName("island");
    m_elapsed = addChild<ui::Label>();
    m_elapsed->setName("island-elapsed");
    m_elapsed->setFontSize(12);
    m_elapsed->setWeight(600);
    m_elapsed->setColor(darkText());
    m_elapsed->setFontFeatures({{"tnum", 1}});
    m_elapsed->setElide(ui::Label::Elide::None);
    m_elapsed->setVisible(false);

    m_appIcon = addChild<ui::ThemeIcon>("application-x-executable", kAppIcon);
    m_appIcon->setName("island-app-icon");
    m_appIcon->setThemeSize(int(std::lround(kAppIcon)));
    m_appIcon->setVisible(false);

    m_cover = addChild<ui::ImageView>();
    m_cover->setName("island-cover");
    m_cover->setFillMode(ui::ImageView::FillMode::PreserveAspectCrop);
    m_cover->setSourceSize({kCover, kCover});
    m_cover->setCornerRadius(6);
    m_cover->setVisible(false);

    m_secondaryCover = addChild<ui::ImageView>();
    m_secondaryCover->setName("island-secondary");
    m_secondaryCover->setFillMode(ui::ImageView::FillMode::PreserveAspectCrop);
    m_secondaryCover->setSourceSize({kSecondary, kSecondary});
    m_secondaryCover->setCornerRadius(kSecondary / 2);
    m_secondaryCover->setVisible(false);

    m_elapsedTimer.setInterval(std::chrono::seconds(1));
    m_elapsedTimer.setSingleShot(false);
    m_elapsedTimer.onTimeout = [this, alive = m_alive] {
        if (*alive)
            updateElapsed();
    };

    m_autoCollapse.setSingleShot(true);
    m_autoCollapse.onTimeout = [this, alive = m_alive] {
        if (*alive && m_expanded && !m_pinned)
            collapse();
    };

    m_changed = m_model.changed.connect([this] { refresh(); });
    refresh();
}

IslandView::~IslandView()
{
    *m_alive = false;
    m_changed.reset();
    m_elapsedTimer.stop();
    m_autoCollapse.stop();
    m_presence.reset();
    if (m_popup) {
        m_popup->onCloseRequested = nullptr;
        m_popup->hide();
        m_popup.reset();
    }
    m_popupContent = nullptr;
}

double IslandView::primaryPillWidth() const
{
    if (!m_hasPrimary)
        return 0;
    if (isRecordingActivity(m_primary)) {
        const double label = m_elapsed ? m_elapsed->sizeHint().width : 0;
        return kPad * 2 + kDot + kGap + label;
    }
    if (isPrivacyActivity(m_primary))
        return kPad * 2 + kGlyph + kSmallGap + kAppIcon;
    return kPad * 2 + kCover + kGap + kBars;
}

double IslandView::desiredWidth() const
{
    if (!m_hasPrimary)
        return 0;
    double width = primaryPillWidth();
    if (m_secondary)
        width += kSecondaryGap + kSecondary;
    return width;
}

ui::RectF IslandView::pillRect() const
{
    const double width = m_hasPrimary ? (m_iconOnly ? geometry().width : primaryPillWidth()) : 0;
    return {0, kPillY, width, kPillHeight};
}

ui::RectF IslandView::anchorRect() const
{
    const ui::RectF pill = pillRect();
    const ui::PointF origin = mapToWindow({pill.x, pill.y});
    return {origin.x, origin.y, pill.width, pill.height};
}

void IslandView::setIconOnly(bool iconOnly)
{
    if (m_iconOnly == iconOnly)
        return;
    m_iconOnly = iconOnly;
    refresh();
}

void IslandView::refresh()
{
    const std::vector<Activity> activities = m_model.ordered();
    m_hasPrimary = !activities.empty();
    if (m_hasPrimary) {
        m_primary = activities.front();
        if (activities.size() > 1)
            m_secondary = activities[1];
        else
            m_secondary.reset();
    } else {
        m_primary = Activity {};
        m_secondary.reset();
    }

    const bool recording = m_hasPrimary && isRecordingActivity(m_primary);
    const bool privacy = m_hasPrimary && isPrivacyActivity(m_primary);
    const bool media = m_hasPrimary && !recording && !privacy;

    if (m_elapsed) {
        m_elapsed->setVisible(recording && !m_iconOnly);
        if (recording && !m_iconOnly)
            updateElapsed();
    }
    if (m_appIcon) {
        m_appIcon->setVisible(privacy && !m_iconOnly);
        if (privacy) {
            const std::string icon = !m_primary.rows.empty() && !m_primary.rows.front().icon.empty()
                    ? m_primary.rows.front().icon
                    : "application-x-executable";
            m_appIcon->setIconName(icon);
        }
    }
    if (m_cover) {
        m_cover->setVisible(media);
        if (media) {
            const std::string source = islandMediaFile(m_primary.icon);
            if (m_cover->source() != source)
                m_cover->setSource(source);
        }
    }
    if (m_secondaryCover) {
        const bool showSecondary = m_secondary && !m_iconOnly;
        m_secondaryCover->setVisible(showSecondary);
        if (showSecondary) {
            std::string source;
            if (m_secondary->priority == ActivityPriority::Media) {
                source = islandMediaFile(m_secondary->icon);
            } else if (!m_secondary->rows.empty() && !m_secondary->rows.front().icon.empty()) {
                source = ui::themeIconPath(m_secondary->rows.front().icon, int(std::lround(kSecondary)));
            }
            if (source.empty())
                source = islandGlyphFile(m_secondary->icon);
            if (m_secondaryCover->source() != source)
                m_secondaryCover->setSource(source);
        }
    }

    const double width = desiredWidth();
    if (width != m_lastDesired) {
        m_lastDesired = width;
        if (onLayoutChanged)
            onLayoutChanged();
    }

    if (recording && !m_hadRecording) {
        m_hadRecording = true;
        autoExpand();
    } else if (!recording && m_hadRecording) {
        m_hadRecording = false;
        m_autoCollapse.stop();
        if (m_expanded)
            collapse();
    } else if (!m_hasPrimary && m_expanded) {
        collapse();
    }

    requestLayout();
    requestPaint();
}

void IslandView::updateElapsed()
{
    if (!m_hasPrimary || !isRecordingActivity(m_primary) || !m_elapsed)
        return;
    const auto now = std::chrono::system_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - m_primary.start);
    if (elapsed.count() < 0)
        elapsed = std::chrono::seconds(0);
    const std::string text = formatElapsed(elapsed);
    if (m_elapsed->text() != text) {
        m_elapsed->setText(text);
        requestLayout();
        updatePillWidth();
    }
}

void IslandView::updatePillWidth()
{
    const double width = desiredWidth();
    if (width == m_lastDesired)
        return;
    m_lastDesired = width;
    if (onLayoutChanged)
        onLayoutChanged();
}

void IslandView::updateTimer()
{
    const bool ticking = m_hasPrimary && !m_iconOnly && needsElapsedTimer(&m_primary) && isVisible()
            && geometry().width > 0;
    if (!ticking) {
        m_elapsedTimer.stop();
        return;
    }
    if (!m_elapsedTimer.isActive())
        m_elapsedTimer.start();
}

void IslandView::pointerPress(const ui::PointerEvent &event)
{
    if (event.button != ui::MouseButton::Left)
        return;
    m_pressed = true;
    m_pressPosition = event.position;
    requestPaint();
}

void IslandView::pointerRelease(const ui::PointerEvent &event)
{
    if (!m_pressed || event.button != ui::MouseButton::Left)
        return;
    m_pressed = false;
    const bool inside = localRect().contains(event.position);
    requestPaint();
    if (inside)
        toggle();
}

void IslandView::toggle()
{
    if (!m_hasPrimary)
        return;
    if (m_expanded) {
        if (!m_pinned) {
            m_pinned = true;
            m_autoCollapse.stop();
        } else {
            collapse();
        }
        return;
    }
    m_pinned = true;
    open();
}

void IslandView::autoExpand()
{
    if (m_expanded || m_pinned || !m_hasPrimary)
        return;
    open();
    if (m_expanded && !m_pinned) {
        m_autoCollapse.start(kAutoCollapseDelay);
    }
}

void IslandView::collapse()
{
    m_autoCollapse.stop();
    m_expanded = false;
    m_pinned = false;
    if (!m_popup)
        return;
    if (ShellWindow *window = popupShellWindow())
        window->setAcceptsInput(false);
    if (!m_presence || m_popup->isHidden()) {
        finishClose();
        return;
    }
    const PresenceStyle &style = islandPresenceStyle();
    m_presence->hide(m_popup.get(), style.close, [this, alive = m_alive] {
        if (*alive)
            finishClose();
    });
}

void IslandView::open()
{
    if (!m_hasPrimary || !window())
        return;
    if (m_popup) {
        if (m_popup->isHidden()) {
            finishClose();
        } else {
            m_expanded = true;
            if (ShellWindow *shellWindow = popupShellWindow())
                shellWindow->setAcceptsInput(true);
            updatePopupPlacement();
            resizePopup();
            if (m_presence)
                m_presence->show(m_popup.get(), islandPresenceStyle().open);
            return;
        }
    }

    ui::Window *parent = window();
    m_lastAnchor = anchorRect();
    m_popup = ui::Window::createPopup(parent, placementAt(m_lastAnchor), true);
    m_popup->setScale(parent->scale());

    auto content = std::make_unique<IslandPopup>(m_model);
    m_popupContent = content.get();
    m_popupContent->onHeightChanged = [this, alive = m_alive] {
        if (*alive)
            resizePopup();
    };
    m_popup->setContentView(std::move(content));
    m_popup->addShortcut(ui::NoModifier, ui::key::Escape, [this, alive = m_alive] {
        if (*alive)
            collapse();
    });
    m_popup->onCloseRequested = [this, alive = m_alive] {
        if (*alive)
            collapse();
    };

    m_presence = std::make_unique<GlassPresenceAnimator>([this, alive = m_alive] {
        if (*alive)
            applyPopupPresence();
    });
    m_presence->setNone();

    m_popupHeight = m_popupContent->contentHeight();
    if (m_popupHeight <= 0) {
        finishClose();
        return;
    }
    m_popup->resize({IslandPopup::kWidth, m_popupHeight});
    m_popup->show();
    if (ShellWindow *shellWindow = popupShellWindow()) {
        shellWindow->onDismissed = [this, alive = m_alive] {
            const std::shared_ptr<bool> guard = alive;
            core::mainLoop()->post([this, guard] {
                if (*guard)
                    collapse();
            });
        };
        shellWindow->setAcceptsInput(true);
    }
    m_expanded = true;
    applyPopupPresence();
    m_presence->show(m_popup.get(), islandPresenceStyle().open);
}

void IslandView::updatePopupPlacement()
{
    if (!m_popup)
        return;
    const ui::RectF anchor = anchorRect();
    if (anchor == m_lastAnchor)
        return;
    m_lastAnchor = anchor;
    m_popup->setPopupPlacement(placementAt(m_lastAnchor));
}

ShellWindow *IslandView::popupShellWindow() const
{
    if (!m_popup || !m_shell || !m_shell->host())
        return nullptr;
    return m_shell->host()->windowFor(static_cast<ui::EmbeddedWindow *>(m_popup.get()));
}

void IslandView::applyPopupPresence()
{
    if (!m_popup)
        return;
    const PresenceStyle &style = islandPresenceStyle();
    const GlassPresence state = m_presence ? m_presence->state() : GlassPresence {};
    if (ui::View *content = m_popup->contentView()) {
        content->setLayered(!state.isWhole());
        content->setOpacity(state.contentOpacity());
        content->setTransform(state.contentTransform(style));
    }
    ShellWindow *window = popupShellWindow();
    if (!window)
        return;
    render::GlassParams glass = componentGlass(ShellComponent::ControlCenter,
                                                popupGlass(0.17, 0.17, 0.19, 0.6), true);
    if (m_presence)
        glass = presentSurface(glass, kPopupRadius, style, state);
    window->surface()->setShadowOpacity(float(state.shadowOpacity()));
    window->setBackgroundBlur(base::Rect(0, 0, int(std::lround(IslandPopup::kWidth)),
                                         int(std::lround(m_popupHeight))),
                              int(std::lround(kPopupRadius)), glass);
}

void IslandView::resizePopup()
{
    if (!m_popup || !m_popupContent)
        return;
    const double height = m_popupContent->contentHeight();
    if (height <= 0) {
        collapse();
        return;
    }
    if (height == m_popupHeight)
        return;
    m_popupHeight = height;
    m_popup->resize({IslandPopup::kWidth, m_popupHeight});
    applyPopupPresence();
}

void IslandView::finishClose()
{
    m_presence.reset();
    if (!m_popup)
        return;
    std::shared_ptr<ui::Window> doomed(std::move(m_popup));
    doomed->hide();
    m_popupContent = nullptr;
    m_popupHeight = 0;
    core::mainLoop()->post([doomed] {});
}

void IslandView::updateLook()
{
    requestPaint();
    if (m_popup && m_popupContent)
        m_popupContent->scheduleRefresh();
    if (m_presence)
        applyPopupPresence();
}

void IslandView::layout()
{
    const double height = geometry().height;
    const double primaryWidth = m_iconOnly ? geometry().width : primaryPillWidth();
    if (m_cover) {
        const double x = m_iconOnly ? (geometry().width - kCover) / 2 : kPad;
        m_cover->setGeometry({x, (height - kCover) / 2, kCover, kCover});
    }
    if (m_elapsed) {
        const ui::SizeF hint = m_elapsed->sizeHint();
        m_elapsed->setGeometry({kPad + kDot + kGap, (height - hint.height) / 2, hint.width, hint.height});
    }
    if (m_appIcon) {
        m_appIcon->setGeometry({kPad + kGlyph + kSmallGap, (height - kAppIcon) / 2, kAppIcon, kAppIcon});
    }
    if (m_secondaryCover) {
        m_secondaryCover->setGeometry(
                {primaryWidth + kSecondaryGap, (height - kSecondary) / 2, kSecondary, kSecondary});
    }
    if (m_popup && m_expanded)
        updatePopupPlacement();
}

void IslandView::paint(ui::Painter &painter)
{
    if (!m_hasPrimary)
        return;
    const double height = geometry().height;
    const double centreY = height / 2;
    const double primaryWidth = m_iconOnly ? geometry().width : primaryPillWidth();
    const ui::RectF pill = pillRect();
    painter.fillRoundedRect(pill, kPillRadius, pillFill());

    const bool recording = isRecordingActivity(m_primary);
    const bool privacy = isPrivacyActivity(m_primary);
    const bool media = !recording && !privacy;

    if (m_iconOnly) {
        if (recording) {
            const ui::RectF dot {(geometry().width - kDot) / 2, centreY - kDot / 2, kDot, kDot};
            painter.fillEllipse(dot, ui::accent::red);
        } else if (privacy) {
            const double x = (geometry().width - kGlyph) / 2;
            painter.drawSvg(islandGlyphFile(m_primary.icon), {x, centreY - kGlyph / 2, kGlyph, kGlyph},
                            islandGlyphColor(m_primary.icon));
        }
        return;
    }

    if (recording) {
        painter.fillEllipse({kPad, centreY - kDot / 2, kDot, kDot}, ui::accent::red);
    } else if (privacy) {
        painter.drawSvg(islandGlyphFile(m_primary.icon), {kPad, centreY - kGlyph / 2, kGlyph, kGlyph},
                        islandGlyphColor(m_primary.icon));
    } else if (media) {
        const double x = kPad + kCover + kGap;
        const double widths[4] = {3, 3, 3, 3};
        const double heights[4] = {6, 12, 9, 4};
        const double gap = (kBars - 12) / 3;
        const ui::Color barColor = darkText().withAlpha(0.7);
        double barX = x;
        for (int i = 0; i < 4; ++i) {
            const double barHeight = heights[i];
            painter.fillRoundedRect({barX, centreY - barHeight / 2, widths[i], barHeight}, widths[i] / 2, barColor);
            barX += widths[i] + gap;
        }
    }

    if (m_secondary) {
        const ui::RectF circle {primaryWidth + kSecondaryGap, (height - kSecondary) / 2, kSecondary, kSecondary};
        painter.fillRoundedRect(circle, kSecondary / 2, pillFill());
    }
}

} // namespace cutefish::shell
