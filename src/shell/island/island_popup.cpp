// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "shell/island/island_popup.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "base/event_loop.h"
#include "core/main_loop.h"
#include "shell/island/activity.h"
#include "shell/island/island_art.h"
#include "shell/shell_data.h"
#include "ui/icon.h"
#include "ui/image_view.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/round_image_button.h"
#include "ui/theme.h"

namespace cutefish::shell {

namespace {

constexpr double kPadding = 16;
constexpr double kGap = 12;
constexpr double kRecordingHeight = 40;
constexpr double kPrivacyHeaderHeight = 24;
constexpr double kPrivacyRowHeight = 36;
constexpr double kMediaHeight = 64;
constexpr double kMediaCover = 64;
constexpr double kControlSize = 28;

ui::Color darkText()
{
    return ui::Theme::dark().text;
}

ui::Color darkSecondary()
{
    return ui::Theme::dark().text.withAlpha(0.65);
}

void styleLabel(ui::Label *label, double size, int weight, ui::Color color, bool elide = true)
{
    label->setFontSize(size);
    label->setWeight(weight);
    label->setColor(color);
    label->setElide(elide ? ui::Label::Elide::Right : ui::Label::Elide::None);
}

class TextButton final : public ui::View
{
public:
    explicit TextButton(const ActivityAction &action)
    {
        setName("island-action");
        setTracksHover(true);
        m_label = addChild<ui::Label>(action.label);
        styleLabel(m_label, 12, 600, darkText(), false);
        onClicked = action.invoke;
        setEnabled(action.enabled);
    }

    ui::SizeF sizeHint() const override
    {
        return {std::max(52.0, m_label->sizeHint().width + 24), 28};
    }

    bool acceptsPointer() const override { return true; }

    std::function<void()> onClicked;

protected:
    void layout() override
    {
        const ui::SizeF size = m_label->sizeHint();
        m_label->setGeometry({(geometry().width - size.width) / 2, (geometry().height - size.height) / 2,
                              size.width, size.height});
    }

    void paint(ui::Painter &painter) override
    {
        ui::Color plate = darkText().withAlpha(m_pressed ? 0.24 : m_hovered ? 0.17 : 0.12);
        painter.fillRoundedRect(localRect(), geometry().height / 2, plate);
    }

    void enabledChanged() override { requestPaint(); }
    void pointerEnter() override
    {
        m_hovered = true;
        requestPaint();
    }
    void pointerLeave() override
    {
        m_hovered = false;
        m_pressed = false;
        requestPaint();
    }
    void pointerPress(const ui::PointerEvent &event) override
    {
        if (event.button != ui::MouseButton::Left)
            return;
        m_pressed = true;
        requestPaint();
    }
    void pointerRelease(const ui::PointerEvent &event) override
    {
        if (!m_pressed || event.button != ui::MouseButton::Left)
            return;
        m_pressed = false;
        requestPaint();
        if (localRect().contains(event.position) && onClicked)
            onClicked();
    }

private:
    ui::Label *m_label = nullptr;
    bool m_hovered = false;
    bool m_pressed = false;
};

class AppIcon final : public ui::View
{
public:
    AppIcon(const std::string &name, double size)
    {
        const std::string icon = name.empty() ? "application-x-executable" : name;
        if (!ui::themeIconPath(icon, int(std::lround(size))).empty()) {
            m_theme = addChild<ui::ThemeIcon>(icon, size);
            m_theme->setThemeSize(int(std::lround(size)));
        } else {
            m_image = addChild<ui::ImageView>(shellDataFile("application-missing.svg"));
            m_image->setFillMode(ui::ImageView::FillMode::PreserveAspectFit);
            m_image->setSourceSize({size, size});
        }
    }

protected:
    void layout() override
    {
        for (const auto &child : children())
            child->setGeometry(localRect());
    }

private:
    ui::ThemeIcon *m_theme = nullptr;
    ui::ImageView *m_image = nullptr;
};

ui::Label *addLabel(ui::View *parent, const std::string &text, double size, int weight, ui::Color color)
{
    ui::Label *label = parent->addChild<ui::Label>(text);
    styleLabel(label, size, weight, color);
    return label;
}

const ActivityAction *findAction(const Activity &activity, const std::string &id)
{
    for (const ActivityAction &action : activity.actions) {
        if (action.id == id)
            return &action;
    }
    return nullptr;
}

} // namespace

class IslandPopup::Block : public ui::View
{
public:
    explicit Block(const Activity &activity)
        : m_activity(activity)
    {
    }

    virtual double preferredHeight() const = 0;

protected:
    double defaultHeight = 0;
    const Activity m_activity;
};

class IslandPopup::RecordingBlock final : public IslandPopup::Block
{
public:
    explicit RecordingBlock(const Activity &activity)
        : Block(activity)
    {
        setName("island-recording");
        m_title = addLabel(this, activity.text, 13, 600, darkText());
        m_detail = addLabel(this, activity.detail, 11, 400, darkSecondary());
        const ActivityAction *stop = findAction(activity, "stop");
        if (!stop && !activity.actions.empty())
            stop = &activity.actions.front();
        if (stop)
            m_stop = addChild<TextButton>(*stop);
    }

    double preferredHeight() const override { return kRecordingHeight; }

protected:
    void layout() override
    {
        const double height = geometry().height;
        const double right = m_stop ? geometry().width - m_stop->sizeHint().width : geometry().width;
        const double textWidth = std::max(0.0, right - 24);
        const ui::SizeF title = m_title->sizeHint();
        const ui::SizeF detail = m_detail->sizeHint();
        const double spacing = 2;
        const double total = title.height + spacing + detail.height;
        const double top = std::max(0.0, (height - total) / 2);
        m_title->setGeometry({16 + 8, top, textWidth, title.height});
        m_detail->setGeometry({16 + 8, top + title.height + spacing, textWidth, detail.height});
        if (m_stop) {
            const ui::SizeF button = m_stop->sizeHint();
            m_stop->setGeometry({geometry().width - button.width, (height - button.height) / 2, button.width,
                                 button.height});
        }
    }

    void paint(ui::Painter &painter) override
    {
        const double size = 8;
        const double height = geometry().height;
        painter.fillEllipse({0, (height - size) / 2, size, size}, ui::accent::red);
    }

private:
    ui::Label *m_title = nullptr;
    ui::Label *m_detail = nullptr;
    TextButton *m_stop = nullptr;
};

class IslandPopup::PrivacyBlock final : public IslandPopup::Block
{
public:
    explicit PrivacyBlock(const Activity &activity)
        : Block(activity)
    {
        setName("island-privacy");
        m_title = addLabel(this, activity.text, 12, 600, darkText());
        for (const ActivityRow &row : activity.rows) {
            Row widgets;
            widgets.icon = addChild<AppIcon>(row.icon, 20);
            widgets.title = addLabel(this, row.title, 12, 500, darkText());
            widgets.detail = addLabel(this, row.detail, 11, 400, darkSecondary());
            m_rows.push_back(widgets);
        }
    }

    double preferredHeight() const override
    {
        return kPrivacyHeaderHeight + double(m_rows.size()) * kPrivacyRowHeight;
    }

protected:
    void layout() override
    {
        m_title->setGeometry({22, (kPrivacyHeaderHeight - m_title->sizeHint().height) / 2,
                              std::max(0.0, geometry().width - 22), m_title->sizeHint().height});
        double y = kPrivacyHeaderHeight;
        for (Row &row : m_rows) {
            const double icon = 20;
            row.icon->setGeometry({0, y + (kPrivacyRowHeight - icon) / 2, icon, icon});
            const ui::SizeF title = row.title->sizeHint();
            const ui::SizeF detail = row.detail->sizeHint();
            const double spacing = 1;
            const double total = title.height + spacing + detail.height;
            const double top = y + std::max(0.0, (kPrivacyRowHeight - total) / 2);
            const double width = std::max(0.0, geometry().width - 28);
            row.title->setGeometry({28, top, width, title.height});
            row.detail->setGeometry({28, top + title.height + spacing, width, detail.height});
            y += kPrivacyRowHeight;
        }
    }

    void paint(ui::Painter &painter) override
    {
        const double glyph = 16;
        painter.drawSvg(islandGlyphFile(m_activity.icon), {0, (kPrivacyHeaderHeight - glyph) / 2, glyph, glyph},
                        islandGlyphColor(m_activity.icon));
    }

private:
    struct Row
    {
        AppIcon *icon = nullptr;
        ui::Label *title = nullptr;
        ui::Label *detail = nullptr;
    };

    ui::Label *m_title = nullptr;
    std::vector<Row> m_rows;
};

class IslandPopup::MediaBlock final : public IslandPopup::Block
{
public:
    explicit MediaBlock(const Activity &activity)
        : Block(activity)
    {
        setName("island-media");
        m_cover = addChild<ui::ImageView>(islandMediaFile(activity.icon));
        m_cover->setFillMode(ui::ImageView::FillMode::PreserveAspectCrop);
        m_cover->setSourceSize({kMediaCover, kMediaCover});
        m_cover->setCornerRadius(10);
        m_title = addLabel(this, activity.text, 13, 600, darkText());
        m_artist = addLabel(this, activity.detail, 11, 400, darkSecondary());
        if (m_artist->text().empty())
            m_artist->setVisible(false);
        for (const ActivityAction &action : activity.actions) {
            auto *button = addChild<ui::RoundImageButton>(std::string(), kControlSize);
            button->setButtonSize(kControlSize);
            button->setIconSize(18);
            button->setSource(islandGlyphFile(action.icon));
            button->setIconColor(darkText());
            button->setHoveredColor(darkText().withAlpha(0.12));
            button->setPressedColor(darkText().withAlpha(0.2));
            button->setEnabled(action.enabled);
            if (action.invoke)
                button->onClicked = [invoke = action.invoke] { invoke(); };
            m_buttons.push_back(button);
        }
    }

    double preferredHeight() const override { return kMediaHeight; }

protected:
    void layout() override
    {
        const double height = geometry().height;
        m_cover->setGeometry({0, (height - kMediaCover) / 2, kMediaCover, kMediaCover});
        const double controlsWidth = double(m_buttons.size()) * kControlSize;
        const double controlsX = geometry().width - controlsWidth;
        const double textX = kMediaCover + 12;
        const double textWidth = std::max(0.0, controlsX - textX - 8);
        const double spacing = 2;
        const ui::SizeF title = m_title->sizeHint();
        const bool hasArtist = m_artist->isVisible();
        const double artistHeight = hasArtist ? m_artist->sizeHint().height : 0;
        const double total = title.height + (hasArtist ? spacing + artistHeight : 0);
        const double top = std::max(0.0, (height - total) / 2);
        m_title->setGeometry({textX, top, textWidth, title.height});
        if (hasArtist)
            m_artist->setGeometry({textX, top + title.height + spacing, textWidth, artistHeight});
        double x = controlsX;
        for (ui::RoundImageButton *button : m_buttons) {
            button->setGeometry({x, (height - kControlSize) / 2, kControlSize, kControlSize});
            x += kControlSize;
        }
    }

private:
    ui::ImageView *m_cover = nullptr;
    ui::Label *m_title = nullptr;
    ui::Label *m_artist = nullptr;
    std::vector<ui::RoundImageButton *> m_buttons;
};

IslandPopup::IslandPopup(ActivityModel &model)
    : m_model(model)
{
    setName("island-popup");
    m_changed = m_model.changed.connect([this] { scheduleRefresh(); });
    refresh();
}

IslandPopup::~IslandPopup()
{
    *m_alive = false;
}

void IslandPopup::scheduleRefresh()
{
    if (m_refreshScheduled)
        return;
    m_refreshScheduled = true;
    const std::shared_ptr<bool> alive = m_alive;
    core::mainLoop()->post([this, alive] {
        if (!*alive)
            return;
        m_refreshScheduled = false;
        refresh();
    });
}

void IslandPopup::refresh()
{
    while (!children().empty()) {
        std::unique_ptr<ui::View> old = takeChild(children().back().get());
    }
    m_blocks.clear();

    const std::vector<Activity> activities = m_model.ordered();
    for (const Activity &activity : activities) {
        Block *block = nullptr;
        if (activity.priority == ActivityPriority::Recording)
            block = addChild<RecordingBlock>(activity);
        else if (activity.priority == ActivityPriority::Privacy)
            block = addChild<PrivacyBlock>(activity);
        else
            block = addChild<MediaBlock>(activity);
        m_blocks.push_back(block);
    }

    double height = 0;
    if (!m_blocks.empty()) {
        height = kPadding * 2;
        for (Block *block : m_blocks)
            height += block->preferredHeight();
        height += kGap * double(m_blocks.size() - 1);
    }
    if (height != m_contentHeight) {
        m_contentHeight = height;
        if (onHeightChanged)
            onHeightChanged();
    }
    requestLayout();
    requestPaint();
}

void IslandPopup::layout()
{
    const double width = std::max(0.0, geometry().width - kPadding * 2);
    double y = kPadding;
    for (Block *block : m_blocks) {
        const double height = block->preferredHeight();
        block->setGeometry({kPadding, y, width, height});
        y += height + kGap;
    }
}

void IslandPopup::paint(ui::Painter &painter)
{
    double y = kPadding;
    for (size_t i = 0; i < m_blocks.size(); ++i) {
        y += m_blocks[i]->preferredHeight();
        if (i + 1 < m_blocks.size()) {
            const double lineY = y + kGap / 2;
            painter.drawHorizontalLine(kPadding, lineY, geometry().width - kPadding * 2,
                                       darkText().withAlpha(0.12));
            y += kGap;
        }
    }
}

} // namespace cutefish::shell
