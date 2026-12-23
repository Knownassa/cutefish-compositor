// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_SHELL_EMOJI_EMOJI_MODEL_H_
#define CUTEFISH_SHELL_EMOJI_EMOJI_MODEL_H_

#include <string>
#include <vector>

#include "base/signal.h"
#include "shell/emoji/emoji_data.h"

namespace cutefish::shell {

class EmojiModel
{
public:
    static constexpr int kRecents = -1;
    static constexpr int kRecentLimit = 32;
    static constexpr int kToneCount = 5;

    void setData(EmojiData data);
    bool empty() const { return m_data.empty(); }

    int categoryCount() const { return int(m_data.groups().size()); }
    int tabCount() const { return categoryCount() + 1; }
    // Tab 0 is recents; the rest are the data's groups in order.
    int categoryIdAt(int tab) const;
    int tabForCategory(int category) const;
    int selectedCategory() const { return m_category; }
    int selectedTab() const { return tabForCategory(m_category); }
    void setCategory(int category);
    void setCategoryTab(int tab);
    // Empty for recents.
    std::string categoryName(int category) const;
    std::string categoryGlyph(int category) const;

    void setSearch(const std::string &text);
    const std::string &search() const { return m_search; }

    // -1 for the plain emoji, 0..4 for a skin tone.
    void setTone(int tone);
    int tone() const { return m_tone; }

    int count() const;
    const EmojiEntry &entry(int index) const;
    std::string glyphAt(int index) const;
    std::string textAt(int index) const;
    bool hasTones(int index) const;

    void recordRecent(const std::string &glyph);
    const std::vector<std::string> &recents() const { return m_recents; }

    void setStateFromJson(const std::string &json);
    std::string stateToJson() const;

    base::Signal<> changed;

private:
    bool showingRecents() const { return m_search.empty() && m_category == kRecents; }
    void rebuild();

    EmojiData m_data;
    std::string m_search;
    int m_category = kRecents;
    int m_tone = -1;
    std::vector<std::string> m_recents;
    std::vector<int> m_results;
    std::vector<EmojiEntry> m_recentEntries;
};

} // namespace cutefish::shell

#endif // CUTEFISH_SHELL_EMOJI_EMOJI_MODEL_H_
