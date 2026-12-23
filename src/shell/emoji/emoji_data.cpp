// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "shell/emoji/emoji_data.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

#include <fontconfig/fontconfig.h>

#include "base/strings.h"

namespace cutefish::shell {

namespace {

std::vector<std::string> split(std::string_view line, char separator)
{
    std::vector<std::string> fields;
    size_t start = 0;
    while (start <= line.size()) {
        const size_t end = line.find(separator, start);
        fields.emplace_back(line.substr(start, end == std::string_view::npos ? end - start : end - start));
        if (end == std::string_view::npos)
            break;
        start = end + 1;
    }
    return fields;
}

std::vector<std::string> splitTones(std::string_view value)
{
    std::vector<std::string> tones;
    if (value.empty())
        return tones;
    size_t start = 0;
    while (start <= value.size()) {
        const size_t end = value.find('|', start);
        tones.emplace_back(value.substr(start, end == std::string_view::npos ? end - start : end - start));
        if (end == std::string_view::npos)
            break;
        start = end + 1;
    }
    return tones;
}

int clampAxis(int value, int low, int high)
{
    if (high < low)
        return low;
    return std::clamp(value, low, high);
}

} // namespace

EmojiData EmojiData::parse(std::string_view text)
{
    EmojiData data;
    size_t start = 0;
    while (start < text.size()) {
        const size_t end = text.find('\n', start);
        std::string_view line = text.substr(start, end == std::string_view::npos ? text.size() - start : end - start);
        start = end == std::string_view::npos ? text.size() : end + 1;
        if (!line.empty() && line.back() == '\r')
            line.remove_suffix(1);
        if (line.empty() || line.front() == '#')
            continue;
        const std::vector<std::string> fields = split(line, '\t');
        if (fields.size() >= 4 && fields[0] == "G") {
            EmojiGroup group;
            try {
                group.index = std::stoi(fields[1]);
            } catch (...) {
                continue;
            }
            group.name = fields[2];
            group.glyph = fields[3];
            data.m_groups.push_back(std::move(group));
        } else if (fields.size() >= 4 && fields[0] == "E") {
            EmojiEntry entry;
            try {
                entry.category = std::stoi(fields[1]);
            } catch (...) {
                continue;
            }
            if (entry.category < 0)
                continue;
            entry.name = fields[2];
            entry.glyph = fields[3];
            if (fields.size() >= 5)
                entry.tones = splitTones(fields[4]);
            if (fields.size() >= 6)
                entry.keywords = fields[5];
            if (entry.glyph.empty())
                continue;
            data.m_entries.push_back(std::move(entry));
        }
    }
    return data;
}

EmojiData EmojiData::loadFile(const std::string &path)
{
    std::ifstream source(path, std::ios::binary);
    if (!source)
        return {};
    std::ostringstream contents;
    contents << source.rdbuf();
    return parse(contents.str());
}

void EmojiData::filterByInstalledFonts()
{
    if (m_entries.empty())
        return;
    if (!FcInit())
        return;

    FcPattern *pattern = FcPatternCreate();
    FcObjectSet *objectSet = FcObjectSetBuild(FC_CHARSET, static_cast<char *>(nullptr));
    FcFontSet *fonts = pattern && objectSet ? FcFontList(nullptr, pattern, objectSet) : nullptr;
    if (objectSet)
        FcObjectSetDestroy(objectSet);
    if (pattern)
        FcPatternDestroy(pattern);
    if (!fonts)
        return;

    FcCharSet *covered = FcCharSetCreate();
    for (int i = 0; i < fonts->nfont; ++i) {
        FcCharSet *charset = nullptr;
        if (FcPatternGetCharSet(fonts->fonts[i], FC_CHARSET, 0, &charset) == FcResultMatch && charset)
            FcCharSetMerge(covered, charset, nullptr);
    }
    FcFontSetDestroy(fonts);

    std::erase_if(m_entries, [covered](const EmojiEntry &entry) {
        const std::u32string codepoints = base::strings::utf8ToUtf32(entry.glyph);
        for (char32_t codepoint : codepoints) {
            // Variation selectors and the zero-width joiner do not take a glyph
            // of their own; a font draws the sequence from its other code points.
            if (codepoint == 0xFE0E || codepoint == 0xFE0F || codepoint == 0x200D)
                continue;
            if (!FcCharSetHasChar(covered, uint32_t(codepoint)))
                return true;
        }
        return false;
    });
    FcCharSetDestroy(covered);
}

base::Rect emojiPanelPlacement(const base::Rect &workArea, const base::PointF &pointer,
                               const base::Size &size)
{
    constexpr int kMargin = 12;
    const int width = std::min(size.width(), std::max(0, workArea.width() - 2 * kMargin));
    const int height = std::min(size.height(), std::max(0, workArea.height() - 2 * kMargin));

    const double pointerX = std::clamp(pointer.x(), double(workArea.x()), double(workArea.right()));
    const double pointerY = std::clamp(pointer.y(), double(workArea.y()), double(workArea.bottom()));

    int x = int(std::lround(pointerX)) + kMargin;
    if (x + width > workArea.right() - kMargin)
        x = int(std::lround(pointerX)) - kMargin - width;
    int y = int(std::lround(pointerY)) + kMargin;
    if (y + height > workArea.bottom() - kMargin)
        y = int(std::lround(pointerY)) - kMargin - height;

    x = clampAxis(x, workArea.x() + kMargin, workArea.right() - kMargin - width);
    y = clampAxis(y, workArea.y() + kMargin, workArea.bottom() - kMargin - height);
    return base::Rect(x, y, width, height);
}

} // namespace cutefish::shell
