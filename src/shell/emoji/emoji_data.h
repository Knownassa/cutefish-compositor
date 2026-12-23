// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_SHELL_EMOJI_EMOJI_DATA_H_
#define CUTEFISH_SHELL_EMOJI_EMOJI_DATA_H_

#include <string>
#include <string_view>
#include <vector>

#include "base/geometry.h"

namespace cutefish::shell {

struct EmojiEntry {
    std::string glyph;
    std::string name;
    std::string keywords;
    int category = 0;
    // The five skin-tone variants, light to dark; empty where a variant does not exist.
    std::vector<std::string> tones;
};

struct EmojiGroup {
    int index = 0;
    std::string name;
    std::string glyph;
};

class EmojiData
{
public:
    static EmojiData parse(std::string_view text);
    static EmojiData loadFile(const std::string &path);

    // Keeps only the entries the installed fonts can draw.
    void filterByInstalledFonts();

    bool empty() const { return m_entries.empty(); }
    const std::vector<EmojiGroup> &groups() const { return m_groups; }
    const std::vector<EmojiEntry> &entries() const { return m_entries; }

private:
    std::vector<EmojiGroup> m_groups;
    std::vector<EmojiEntry> m_entries;
};

// Where a panel of `size` opens near `pointer`, kept inside `workArea`.
base::Rect emojiPanelPlacement(const base::Rect &workArea, const base::PointF &pointer,
                               const base::Size &size);

} // namespace cutefish::shell

#endif // CUTEFISH_SHELL_EMOJI_EMOJI_DATA_H_
