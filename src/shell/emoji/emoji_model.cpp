// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "shell/emoji/emoji_model.h"

#include <algorithm>
#include <cctype>

#include "base/json.h"

namespace cutefish::shell {

namespace {

std::string lowered(std::string_view text)
{
    std::string result(text);
    for (char &c : result)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return result;
}

std::vector<std::string> searchTokens(std::string_view text)
{
    std::vector<std::string> tokens;
    std::string current;
    for (char c : text) {
        if (std::isspace(static_cast<unsigned char>(c))) {
            if (!current.empty()) {
                tokens.push_back(std::move(current));
                current.clear();
            }
        } else {
            current.push_back(char(std::tolower(static_cast<unsigned char>(c))));
        }
    }
    if (!current.empty())
        tokens.push_back(std::move(current));
    return tokens;
}

} // namespace

int EmojiModel::categoryIdAt(int tab) const
{
    if (tab <= 0)
        return kRecents;
    return std::min(tab - 1, categoryCount() - 1);
}

int EmojiModel::tabForCategory(int category) const
{
    if (category < 0)
        return 0;
    return std::min(category + 1, categoryCount());
}

void EmojiModel::setCategory(int category)
{
    if (category != kRecents)
        category = std::clamp(category, 0, std::max(0, categoryCount() - 1));
    if (m_category == category)
        return;
    m_category = category;
    rebuild();
    changed();
}

void EmojiModel::setCategoryTab(int tab)
{
    setCategory(categoryIdAt(tab));
}

std::string EmojiModel::categoryName(int category) const
{
    if (category < 0 || category >= categoryCount())
        return {};
    return m_data.groups()[size_t(category)].name;
}

std::string EmojiModel::categoryGlyph(int category) const
{
    if (category < 0 || category >= categoryCount())
        return {};
    return m_data.groups()[size_t(category)].glyph;
}

void EmojiModel::setData(EmojiData data)
{
    m_data = std::move(data);
    if (m_category != kRecents && m_category >= categoryCount())
        m_category = kRecents;
    if (m_search.empty() && m_category == kRecents && m_recents.empty() && categoryCount() > 0)
        m_category = 0;
    rebuild();
    changed();
}

void EmojiModel::setSearch(const std::string &text)
{
    if (m_search == text)
        return;
    m_search = text;
    rebuild();
    changed();
}

void EmojiModel::setTone(int tone)
{
    if (tone < -1 || tone >= kToneCount)
        tone = -1;
    if (m_tone == tone)
        return;
    m_tone = tone;
    changed();
}

void EmojiModel::rebuild()
{
    m_results.clear();
    m_recentEntries.clear();
    if (!m_search.empty()) {
        const std::vector<std::string> tokens = searchTokens(m_search);
        if (tokens.empty())
            return;
        const std::vector<EmojiEntry> &entries = m_data.entries();
        for (size_t i = 0; i < entries.size(); ++i) {
            const EmojiEntry &entry = entries[i];
            const std::string haystack = lowered(entry.name + " " + entry.keywords);
            const bool matches = std::all_of(tokens.begin(), tokens.end(), [&haystack](const std::string &token) {
                return haystack.find(token) != std::string::npos;
            });
            if (matches)
                m_results.push_back(int(i));
        }
        if (!showingRecents() && m_category >= 0 && m_category < categoryCount()) {
            // Search spans every category, so the results ignore the selected tab.
        }
        return;
    }
    if (m_category == kRecents) {
        for (const std::string &glyph : m_recents) {
            EmojiEntry entry;
            entry.glyph = glyph;
            entry.category = kRecents;
            for (const EmojiEntry &base : m_data.entries()) {
                bool same = base.glyph == glyph;
                for (const std::string &tone : base.tones) {
                    if (!tone.empty() && tone == glyph)
                        same = true;
                }
                if (same) {
                    entry.name = base.name;
                    break;
                }
            }
            if (entry.name.empty())
                entry.name = glyph;
            m_recentEntries.push_back(std::move(entry));
        }
        return;
    }
    const std::vector<EmojiEntry> &entries = m_data.entries();
    for (size_t i = 0; i < entries.size(); ++i) {
        if (entries[i].category == m_category)
            m_results.push_back(int(i));
    }
}

int EmojiModel::count() const
{
    if (showingRecents())
        return int(m_recents.size());
    return int(m_results.size());
}

const EmojiEntry &EmojiModel::entry(int index) const
{
    if (showingRecents())
        return m_recentEntries[size_t(index)];
    return m_data.entries()[size_t(m_results[size_t(index)])];
}

std::string EmojiModel::glyphAt(int index) const
{
    const EmojiEntry &item = entry(index);
    if (showingRecents())
        return item.glyph;
    if (m_tone >= 0 && m_tone < int(item.tones.size()) && !item.tones[size_t(m_tone)].empty())
        return item.tones[size_t(m_tone)];
    return item.glyph;
}

std::string EmojiModel::textAt(int index) const
{
    return entry(index).name;
}

bool EmojiModel::hasTones(int index) const
{
    if (showingRecents())
        return false;
    const EmojiEntry &item = entry(index);
    return std::any_of(item.tones.begin(), item.tones.end(), [](const std::string &tone) { return !tone.empty(); });
}

void EmojiModel::recordRecent(const std::string &glyph)
{
    if (glyph.empty())
        return;
    std::erase(m_recents, glyph);
    m_recents.insert(m_recents.begin(), glyph);
    if (int(m_recents.size()) > kRecentLimit)
        m_recents.resize(size_t(kRecentLimit));
    rebuild();
    changed();
}

void EmojiModel::setStateFromJson(const std::string &json)
{
    const std::optional<base::json::Value> value = base::json::Value::parse(json);
    if (!value || !value->isObject())
        return;
    int tone = -1;
    if (value->operator[]("tone").isNumber()) {
        const int64_t parsed = value->operator[]("tone").toInt(-1);
        if (parsed >= 0 && parsed < kToneCount)
            tone = int(parsed);
    }
    m_tone = tone;

    std::vector<std::string> recents;
    const base::json::Value &stored = value->operator[]("recents");
    if (stored.isArray()) {
        for (const base::json::Value &item : stored.toArray()) {
            if (!item.isString())
                continue;
            const std::string glyph = item.toString();
            if (glyph.empty() || std::find(recents.begin(), recents.end(), glyph) != recents.end())
                continue;
            recents.push_back(glyph);
            if (int(recents.size()) >= kRecentLimit)
                break;
        }
    }
    m_recents = std::move(recents);
    rebuild();
    changed();
}

std::string EmojiModel::stateToJson() const
{
    base::json::Value::Array recents;
    for (const std::string &glyph : m_recents)
        recents.emplace_back(glyph);
    base::json::Value object = base::json::Value::object();
    object.insert("tone", m_tone);
    object.insert("recents", std::move(recents));
    return object.serialize();
}

} // namespace cutefish::shell
