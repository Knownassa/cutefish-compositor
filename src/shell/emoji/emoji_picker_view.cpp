// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "shell/emoji/emoji_picker_view.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "base/i18n.h"
#include "shell/emoji/emoji_data.h"
#include "ui/application.h"
#include "ui/color_provider.h"
#include "ui/keys.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/scroll_view.h"
#include "ui/theme.h"

using cutefish::i18n::tr;

namespace cutefish::shell {

namespace {

constexpr int kSearchHeight = 36;
constexpr int kTabsHeight = 32;
constexpr int kToneBarHeight = 36;
constexpr int kGap = 4;
constexpr int kMaxTabs = 16;
constexpr int kToneSlots = 6;
constexpr int kGridPool = 128;
constexpr int kLongPressMs = 350;

const char *const kToneGlyphs[kToneSlots] = {"✋", "✋🏻", "✋🏼", "✋🏽", "✋🏾", "✋🏿"};

ui::Color highlightColor()
{
    return ui::color(ui::ColorId::Highlight);
}

} // namespace

bool EmojiSearchField::keyPress(const ui::KeyEvent &event)
{
    if (onKey && onKey(event))
        return true;
    return ui::SearchField::keyPress(event);
}

EmojiSearchField::EmojiSearchField(std::string placeholder)
    : ui::SearchField(std::move(placeholder))
{
}

class EmojiPickerView::Tabs : public ui::View
{
public:
    explicit Tabs(EmojiPickerView *picker)
        : m_picker(picker)
    {
        for (int i = 0; i < kMaxTabs; ++i) {
            ui::Label *label = addChild<ui::Label>();
            label->setTextAlignment(ui::Label::TextAlignment::Center);
            label->setVerticallyCentered(true);
            label->setFadesWhenDisabled(false);
            label->setFontSize(16);
            m_labels.push_back(label);
        }
    }

    void sync()
    {
        const EmojiModel &model = m_picker->m_model;
        const int tabs = std::clamp(model.tabCount(), 1, int(m_labels.size()));
        const int selected = model.selectedTab();
        const double width = geometry().width;
        const double slot = tabs > 0 ? width / tabs : 0;
        for (int i = 0; i < int(m_labels.size()); ++i) {
            ui::Label *label = m_labels[size_t(i)];
            const bool shown = i < tabs;
            label->setVisible(shown);
            if (!shown)
                continue;
            if (i == 0) {
                label->setText("🕘");
                label->setToolTip(tr("Recents"));
            } else {
                const int category = model.categoryIdAt(i);
                label->setText(model.categoryGlyph(category));
                label->setToolTip(model.categoryName(category));
            }
            label->setColor(i == selected ? ui::ColorId::HighlightedText : ui::ColorId::Text);
            label->setGeometry({i * slot, 0, slot, geometry().height});
        }
        requestPaint();
    }

    bool acceptsPointer() const override { return true; }

protected:
    void layout() override { sync(); }

    void paint(ui::Painter &painter) override
    {
        const EmojiModel &model = m_picker->m_model;
        const int tabs = std::clamp(model.tabCount(), 1, int(m_labels.size()));
        const int selected = model.selectedTab();
        if (selected < 0 || selected >= tabs || tabs <= 0)
            return;
        const double slot = geometry().width / tabs;
        const ui::RectF rect(selected * slot, 0, slot, geometry().height);
        painter.fillRoundedRect(rect, ui::Theme::current().smallRadius, highlightColor());
    }

    void pointerPress(const ui::PointerEvent &event) override
    {
        m_pressed = tabAt(event.position);
    }

    void pointerRelease(const ui::PointerEvent &event) override
    {
        const int pressed = std::exchange(m_pressed, -1);
        const int released = tabAt(event.position);
        if (pressed >= 0 && released == pressed)
            m_picker->tabClicked(released);
    }

private:
    int tabAt(ui::PointF point) const
    {
        const int tabs = std::clamp(m_picker->m_model.tabCount(), 1, int(m_labels.size()));
        if (tabs <= 0 || geometry().width <= 0)
            return -1;
        if (point.x < 0 || point.x >= geometry().width || point.y < 0 || point.y >= geometry().height)
            return -1;
        const int tab = int(point.x / (geometry().width / tabs));
        return tab >= 0 && tab < tabs ? tab : -1;
    }

    EmojiPickerView *m_picker;
    std::vector<ui::Label *> m_labels;
    int m_pressed = -1;
};

class EmojiPickerView::ToneBar : public ui::View
{
public:
    explicit ToneBar(EmojiPickerView *picker)
        : m_picker(picker)
    {
        for (int i = 0; i < kToneSlots; ++i) {
            ui::Label *label = addChild<ui::Label>(kToneGlyphs[i]);
            label->setTextAlignment(ui::Label::TextAlignment::Center);
            label->setVerticallyCentered(true);
            label->setFadesWhenDisabled(false);
            label->setFontSize(20);
            m_labels.push_back(label);
        }
    }

    void sync()
    {
        const int selected = m_picker->m_model.tone() + 1;
        const double slot = geometry().width / kToneSlots;
        for (int i = 0; i < kToneSlots; ++i) {
            ui::Label *label = m_labels[size_t(i)];
            label->setColor(i == selected ? ui::ColorId::HighlightedText : ui::ColorId::Text);
            label->setGeometry({i * slot, 0, slot, geometry().height});
        }
        requestPaint();
    }

    bool acceptsPointer() const override { return true; }

protected:
    void layout() override { sync(); }

    void paint(ui::Painter &painter) override
    {
        const int selected = m_picker->m_model.tone() + 1;
        if (selected < 0 || selected >= kToneSlots)
            return;
        const double slot = geometry().width / kToneSlots;
        const ui::RectF rect(selected * slot, 0, slot, geometry().height);
        painter.fillRoundedRect(rect, ui::Theme::current().smallRadius, highlightColor());
    }

    void pointerPress(const ui::PointerEvent &event) override
    {
        m_pressed = slotAt(event.position);
    }

    void pointerRelease(const ui::PointerEvent &event) override
    {
        const int pressed = std::exchange(m_pressed, -1);
        const int released = slotAt(event.position);
        if (pressed >= 0 && released == pressed)
            m_picker->toneChosen(released == 0 ? -1 : released - 1);
    }

private:
    int slotAt(ui::PointF point) const
    {
        if (geometry().width <= 0 || point.x < 0 || point.x >= geometry().width || point.y < 0
            || point.y >= geometry().height)
            return -1;
        return std::clamp(int(point.x / (geometry().width / kToneSlots)), 0, kToneSlots - 1);
    }

    EmojiPickerView *m_picker;
    std::vector<ui::Label *> m_labels;
    int m_pressed = -1;
};

class EmojiPickerView::Grid : public ui::View
{
public:
    explicit Grid(EmojiPickerView *picker)
        : m_picker(picker)
    {
        const ui::Theme &theme = ui::Theme::current();
        for (int i = 0; i < kGridPool; ++i) {
            ui::Label *label = addChild<ui::Label>();
            label->setTextAlignment(ui::Label::TextAlignment::Center);
            label->setVerticallyCentered(true);
            label->setFadesWhenDisabled(false);
            label->setFontSize(std::round(theme.fontSize() * 1.8));
            m_labels.push_back(label);
        }
    }

    void updateFonts()
    {
        const double size = std::round(ui::Theme::current().fontSize() * 1.8);
        for (ui::Label *label : m_labels)
            label->setFontSize(size);
    }

    void sync()
    {
        const int count = m_picker->m_model.count();
        const int columns = EmojiPickerView::kColumns;
        const int cell = EmojiPickerView::kCell;
        const int padding = EmojiPickerView::kGridPadding;
        double width = geometry().width;
        if (width <= 0)
            width = m_picker->contentWidth();
        const double left = std::floor((width - columns * cell) / 2.0);
        const int rows = (count + columns - 1) / columns;
        const double top = m_picker->scrollY();
        const double height = m_picker->scrollHeight();
        int firstRow = std::max(0, int(std::floor((top - padding) / cell)));
        int lastRow = std::min(rows - 1, int(std::ceil((top + height - padding) / cell)));
        const int selected = m_picker->m_currentIndex;
        if (selected >= 0 && selected < count) {
            const int row = selected / columns;
            firstRow = std::min(firstRow, row);
            lastRow = std::max(lastRow, row);
        }
        if (rows <= 0 || firstRow > lastRow) {
            firstRow = 0;
            lastRow = -1;
        }

        size_t slot = 0;
        for (int row = firstRow; row <= lastRow && slot < m_labels.size(); ++row) {
            for (int col = 0; col < columns && slot < m_labels.size(); ++col) {
                const int index = row * columns + col;
                ui::Label *label = m_labels[slot++];
                if (index >= count) {
                    label->setVisible(false);
                    continue;
                }
                label->setVisible(true);
                label->setText(m_picker->m_model.glyphAt(index));
                label->setColor(index == selected ? ui::ColorId::HighlightedText : ui::ColorId::Text);
                label->setGeometry({left + col * cell, double(padding + row * cell), double(cell), double(cell)});
            }
        }
        for (; slot < m_labels.size(); ++slot)
            m_labels[slot]->setVisible(false);
        requestPaint();
    }

    double heightForWidth(double) const override
    {
        const int count = m_picker->m_model.count();
        const int rows = (count + EmojiPickerView::kColumns - 1) / EmojiPickerView::kColumns;
        return double(2 * EmojiPickerView::kGridPadding + rows * EmojiPickerView::kCell);
    }

    bool acceptsPointer() const override { return true; }

protected:
    void layout() override { sync(); }

    void paint(ui::Painter &painter) override
    {
        const int count = m_picker->m_model.count();
        const int selected = m_picker->m_currentIndex;
        if (selected < 0 || selected >= count)
            return;
        double width = geometry().width;
        if (width <= 0)
            width = m_picker->contentWidth();
        const double left = std::floor((width - EmojiPickerView::kColumns * EmojiPickerView::kCell) / 2.0);
        const int row = selected / EmojiPickerView::kColumns;
        const int col = selected % EmojiPickerView::kColumns;
        const ui::RectF rect(left + col * EmojiPickerView::kCell + 1,
                             EmojiPickerView::kGridPadding + row * EmojiPickerView::kCell + 1,
                             EmojiPickerView::kCell - 2, EmojiPickerView::kCell - 2);
        painter.fillRoundedRect(rect, ui::Theme::current().smallRadius, highlightColor());
    }

    void pointerPress(const ui::PointerEvent &event) override
    {
        if (event.button != ui::MouseButton::Left)
            return;
        m_picker->gridPressed(indexAt(event.position));
    }

    void pointerRelease(const ui::PointerEvent &event) override
    {
        if (event.button != ui::MouseButton::Left)
            return;
        m_picker->gridReleased(indexAt(event.position));
    }

private:
    int indexAt(ui::PointF point) const
    {
        const int count = m_picker->m_model.count();
        if (count <= 0)
            return -1;
        double width = geometry().width;
        if (width <= 0)
            width = m_picker->contentWidth();
        if (width <= 0)
            return -1;
        const int cell = EmojiPickerView::kCell;
        const int columns = EmojiPickerView::kColumns;
        const double left = std::floor((width - columns * cell) / 2.0);
        const double localY = point.y - EmojiPickerView::kGridPadding;
        const double localX = point.x - left;
        if (localX < 0 || localY < 0)
            return -1;
        const int col = int(localX / cell);
        const int row = int(localY / cell);
        if (col < 0 || col >= columns)
            return -1;
        const int index = row * columns + col;
        return index >= 0 && index < count ? index : -1;
    }

    EmojiPickerView *m_picker;
    std::vector<ui::Label *> m_labels;
};

class EmojiPickerView::Scroll : public ui::ScrollView
{
public:
    explicit Scroll(EmojiPickerView *picker)
        : m_picker(picker)
    {
        setClipsChildren(true);
        setElastic(false);
        setVerticalBarPolicy(ui::ScrollView::BarPolicy::AlwaysOff);
        setContent<Grid>(picker);
    }

protected:
    void positionChanged() override { m_picker->updateGrid(); }

private:
    EmojiPickerView *m_picker;
};

EmojiPickerView::EmojiPickerView(EmojiModel &model)
    : m_model(model)
{
    const ui::Theme &theme = ui::Theme::current();
    m_search = addChild<EmojiSearchField>(tr("Search Emoji"));
    m_search->setFontSize(std::round(theme.fontSize() * 1.1));
    m_search->onKey = [this](const ui::KeyEvent &event) { return handleKey(event); };
    m_search->onTextChanged = [this] {
        const std::string text = m_search->text();
        if (m_model.search() != text) {
            m_model.setSearch(text);
            m_currentIndex = 0;
            scrollToTop();
            updateGrid();
            updateEmpty();
        }
    };

    m_tabs = addChild<Tabs>(this);
    m_toneBar = addChild<ToneBar>(this);
    m_toneBar->setVisible(false);
    m_scroll = addChild<Scroll>(this);
    m_grid = static_cast<Grid *>(m_scroll->contentView());
    m_empty = addChild<ui::Label>();
    m_empty->setTextAlignment(ui::Label::TextAlignment::Center);
    m_empty->setVerticallyCentered(true);
    m_empty->setFadesWhenDisabled(false);
    m_empty->setFontSize(std::round(theme.fontSize() * 1.2));
    m_empty->setFontFamily(theme.fontFamily);
    m_empty->setColor(ui::ColorId::DisabledText);
    m_empty->setVisible(false);

    m_pressTimer.setSingleShot(true);
    m_pressTimer.setInterval(std::chrono::milliseconds(kLongPressMs));
    m_pressTimer.onTimeout = [this] {
        if (m_pressedIndex < 0 || m_pressedIndex >= m_model.count())
            return;
        if (!m_model.hasTones(m_pressedIndex))
            return;
        m_longPress = true;
        setTonesVisible(true);
    };

    m_subscriptions.push_back(m_model.changed.connect([this] { modelChanged(); }));
    if (ui::Application *application = ui::Application::instance())
        m_subscriptions.push_back(application->languageChanged.connect([this] { retranslate(); }));

    retranslate();
    modelChanged();
}

EmojiPickerView::~EmojiPickerView()
{
    m_pressTimer.stop();
    m_subscriptions.clear();
}

void EmojiPickerView::reset()
{
    const ui::Theme &theme = ui::Theme::current();
    m_search->setFontSize(std::round(theme.fontSize() * 1.1));
    m_empty->setFontSize(std::round(theme.fontSize() * 1.2));
    m_empty->setFontFamily(theme.fontFamily);
    m_empty->setColor(ui::ColorId::DisabledText);
    if (m_grid)
        m_grid->updateFonts();

    m_pressTimer.stop();
    m_pressedIndex = -1;
    m_longPress = false;
    setTonesVisible(false);

    if (!m_search->text().empty())
        m_search->setText({});
    m_model.setSearch({});

    if (!m_model.recents().empty()) {
        m_model.setCategory(EmojiModel::kRecents);
    } else if (m_model.categoryCount() > 0) {
        int chosen = -1;
        for (int category = 0; category < m_model.categoryCount(); ++category) {
            m_model.setCategory(category);
            if (m_model.count() > 0) {
                chosen = category;
                break;
            }
        }
        m_model.setCategory(chosen >= 0 ? chosen : 0);
    }

    m_currentIndex = 0;
    scrollToTop();
    m_tabs->sync();
    updateToneBar();
    updateGrid();
    updateEmpty();
    m_search->setFocus();
    requestLayout();
}

void EmojiPickerView::select(int index)
{
    const int count = m_model.count();
    if (count <= 0) {
        m_currentIndex = 0;
        updateGrid();
        return;
    }
    const int clamped = std::clamp(index, 0, count - 1);
    m_currentIndex = clamped;
    if (m_scroll && m_grid) {
        const int row = clamped / kColumns;
        const double width = std::max(1.0, m_grid->geometry().width);
        m_scroll->ensureVisible(ui::RectF(0, double(kGridPadding + row * kCell), width, double(kCell)));
    }
    updateGrid();
}

void EmojiPickerView::setTonesVisible(bool visible)
{
    if (m_tonesVisible == visible) {
        updateToneBar();
        return;
    }
    m_tonesVisible = visible;
    updateToneBar();
}

void EmojiPickerView::activateCurrent(bool keepOpen)
{
    const int count = m_model.count();
    if (count <= 0)
        return;
    const int index = std::clamp(m_currentIndex, 0, count - 1);
    const std::string glyph = m_model.glyphAt(index);
    if (glyph.empty())
        return;
    m_pressTimer.stop();
    m_pressedIndex = -1;
    m_longPress = false;
    if (onCommit)
        onCommit(glyph, keepOpen);
}

void EmojiPickerView::tabClicked(int tab)
{
    if (!m_search->text().empty())
        m_search->setText({});
    m_model.setSearch({});
    m_model.setCategoryTab(tab);
    m_currentIndex = 0;
    scrollToTop();
    updateGrid();
    updateEmpty();
    requestLayout();
    m_search->setFocus();
}

void EmojiPickerView::toneChosen(int tone)
{
    m_model.setTone(tone);
    if (onToneChanged)
        onToneChanged();
    updateToneBar();
}

void EmojiPickerView::gridPressed(int index)
{
    if (index < 0 || index >= m_model.count())
        return;
    select(index);
    m_pressedIndex = index;
    m_longPress = false;
    m_pressTimer.stop();
    if (m_model.hasTones(index))
        m_pressTimer.start();
    updateGrid();
}

void EmojiPickerView::gridReleased(int index)
{
    m_pressTimer.stop();
    const int pressed = std::exchange(m_pressedIndex, -1);
    const bool longPress = std::exchange(m_longPress, false);
    if (pressed < 0)
        return;
    if (index == pressed && !longPress) {
        select(index);
        activateCurrent(false);
    }
    updateGrid();
}

double EmojiPickerView::scrollY() const
{
    return m_scroll ? m_scroll->scrollPosition().y : 0;
}

double EmojiPickerView::scrollHeight() const
{
    return m_scroll ? m_scroll->geometry().height : 0;
}

double EmojiPickerView::contentWidth() const
{
    if (m_scroll && m_scroll->geometry().width > 0)
        return m_scroll->geometry().width;
    return kWidth - 2 * kPadding;
}

void EmojiPickerView::layout()
{
    const double width = geometry().width;
    const double height = geometry().height;
    const double innerWidth = std::max(0.0, width - 2 * kPadding);
    m_search->setGeometry({double(kPadding), double(kPadding), innerWidth, double(kSearchHeight)});
    const double tabsTop = kPadding + kSearchHeight + kGap;
    m_tabs->setGeometry({double(kPadding), tabsTop, innerWidth, double(kTabsHeight)});
    const double tonesTop = tabsTop + kTabsHeight + kGap;
    if (m_tonesVisible)
        m_toneBar->setGeometry({double(kPadding), tonesTop, innerWidth, double(kToneBarHeight)});
    else
        m_toneBar->setGeometry({0, 0, 0, 0});
    const double scrollTop = m_tonesVisible ? tonesTop + kToneBarHeight + kGap : tonesTop;
    const double scrollHeightValue = std::max(0.0, height - scrollTop - kPadding);
    m_scroll->setGeometry({double(kPadding), scrollTop, innerWidth, scrollHeightValue});
    m_empty->setGeometry({double(kPadding), scrollTop, innerWidth, scrollHeightValue});
}

void EmojiPickerView::paint(ui::Painter &painter)
{
    if (onPainted)
        onPainted();
    const double width = geometry().width;
    const double tabsBottom = kPadding + kSearchHeight + kGap + kTabsHeight;
    painter.drawHorizontalLine(kPadding, tabsBottom, std::max(0.0, width - 2 * kPadding),
                               ui::color(ui::ColorId::Separator));
}

bool EmojiPickerView::handleKey(const ui::KeyEvent &event)
{
    const bool alt = event.modifiers & ui::AltModifier;
    const bool shift = event.modifiers & ui::ShiftModifier;
    switch (event.key) {
    case ui::key::Escape:
        if (onCloseRequested)
            onCloseRequested();
        return true;
    case ui::key::Up:
        select(m_currentIndex - kColumns);
        return true;
    case ui::key::Down:
        if (alt) {
            setTonesVisible(!m_tonesVisible);
            return true;
        }
        select(m_currentIndex + kColumns);
        return true;
    case ui::key::Left:
        select(m_currentIndex - 1);
        return true;
    case ui::key::Right:
        select(m_currentIndex + 1);
        return true;
    case ui::key::PageUp:
        select(m_currentIndex - kColumns * kPageRows);
        return true;
    case ui::key::PageDown:
        select(m_currentIndex + kColumns * kPageRows);
        return true;
    case ui::key::Home:
        select(0);
        return true;
    case ui::key::End:
        select(m_model.count() - 1);
        return true;
    case ui::key::Return:
    case ui::key::KeypadEnter:
        activateCurrent(shift);
        return true;
    default:
        return false;
    }
}

void EmojiPickerView::modelChanged()
{
    const int count = m_model.count();
    if (count <= 0)
        m_currentIndex = 0;
    else
        m_currentIndex = std::clamp(m_currentIndex, 0, count - 1);
    if (m_scroll)
        m_scroll->setScrollPosition({m_scroll->scrollPosition().x, m_scroll->scrollPosition().y});
    m_grid->requestLayout();
    m_scroll->requestLayout();
    m_tabs->sync();
    updateToneBar();
    updateGrid();
    updateEmpty();
    requestLayout();
}

void EmojiPickerView::retranslate()
{
    m_search->setPlaceholder(tr("Search Emoji"));
    if (m_tabs)
        m_tabs->sync();
    if (m_grid)
        m_grid->updateFonts();
    updateEmpty();
    requestPaint();
}

void EmojiPickerView::updateEmpty()
{
    if (!m_empty)
        return;
    const bool empty = m_model.count() == 0;
    m_empty->setVisible(empty);
    if (empty)
        m_empty->setText(!m_model.search().empty() ? tr("No Results") : tr("No Emoji"));
}

void EmojiPickerView::updateToneBar()
{
    if (m_toneBar) {
        m_toneBar->setVisible(m_tonesVisible);
        if (m_tonesVisible)
            m_toneBar->sync();
    }
    requestLayout();
}

void EmojiPickerView::updateGrid()
{
    if (!m_grid)
        return;
    m_grid->sync();
}

void EmojiPickerView::scrollToTop()
{
    if (m_scroll)
        m_scroll->setScrollPosition({0, 0});
    updateGrid();
}

} // namespace cutefish::shell
