// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_SHELL_EMOJI_EMOJI_PICKER_VIEW_H_
#define CUTEFISH_SHELL_EMOJI_EMOJI_PICKER_VIEW_H_

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "base/timer.h"
#include "shell/emoji/emoji_model.h"
#include "ui/search_field.h"
#include "ui/view.h"

namespace cutefish::ui {
class Label;
} // namespace cutefish::ui

namespace cutefish::shell {

class EmojiPickerView;

// The picker's keys go to onKey before the field edits with them.
class EmojiSearchField : public ui::SearchField
{
public:
    explicit EmojiSearchField(std::string placeholder = {});
    std::function<bool(const ui::KeyEvent &event)> onKey;

protected:
    bool keyPress(const ui::KeyEvent &event) override;
};

class EmojiPickerView : public ui::View
{
public:
    static constexpr int kWidth = 380;
    static constexpr int kHeight = 420;
    static constexpr int kPadding = 12;
    static constexpr double kCardRadius = 18;
    static constexpr int kColumns = 8;
    static constexpr int kCell = 40;
    static constexpr int kGridPadding = 4;
    static constexpr int kPageRows = 5;

    explicit EmojiPickerView(EmojiModel &model);
    ~EmojiPickerView() override;

    // As the picker opens: clears the search, hides the tones and shows the
    // first tab with something in it.
    void reset();

    EmojiSearchField *searchField() const { return m_search; }
    EmojiModel &model() const { return m_model; }
    int currentIndex() const { return m_currentIndex; }
    // Clamped to the items, and scrolled into sight.
    void select(int index);
    bool tonesVisible() const { return m_tonesVisible; }
    void setTonesVisible(bool visible);
    void activateCurrent(bool keepOpen);

    ui::Label *emptyLabel() const { return m_empty; }

    std::function<void(const std::string &glyph, bool keepOpen)> onCommit;
    std::function<void()> onCloseRequested;
    // Before each paint, so the window's glass follows the theme.
    std::function<void()> onPainted;
    std::function<void()> onToneChanged;

    // For the grid and the tabs.
    void tabClicked(int tab);
    void toneChosen(int tone);
    void gridPressed(int index);
    void gridReleased(int index);
    double scrollY() const;
    double scrollHeight() const;

protected:
    void layout() override;
    void paint(ui::Painter &painter) override;

private:
    class Tabs;
    class ToneBar;
    class Grid;
    class Scroll;

    bool handleKey(const ui::KeyEvent &event);
    void modelChanged();
    void retranslate();
    void updateEmpty();
    void updateToneBar();
    void updateGrid();
    void scrollToTop();
    double contentWidth() const;

    EmojiModel &m_model;
    EmojiSearchField *m_search = nullptr;
    Tabs *m_tabs = nullptr;
    ToneBar *m_toneBar = nullptr;
    Scroll *m_scroll = nullptr;
    Grid *m_grid = nullptr;
    ui::Label *m_empty = nullptr;
    int m_currentIndex = 0;
    bool m_tonesVisible = false;
    int m_pressedIndex = -1;
    bool m_longPress = false;
    base::Timer m_pressTimer;
    std::vector<base::Subscription> m_subscriptions;
};

} // namespace cutefish::shell

#endif // CUTEFISH_SHELL_EMOJI_EMOJI_PICKER_VIEW_H_
