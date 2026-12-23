// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_SHELL_ISLAND_ISLAND_ART_H_
#define CUTEFISH_SHELL_ISLAND_ISLAND_ART_H_

#include <string>

#include "base/url.h"
#include "shell/shell_data.h"
#include "ui/theme.h"

namespace cutefish::shell {

// The built-in dark glyph for an activity's icon name.
inline std::string islandGlyphFile(const std::string &icon)
{
    if (icon == "camera")
        return shellDataFile("controlcenter/dark/camera.svg");
    if (icon == "microphone")
        return shellDataFile("controlcenter/dark/microphone.svg");
    if (icon == "system-audio")
        return shellDataFile("controlcenter/dark/audio-volume-high-symbolic.svg");
    if (icon == "media-previous")
        return shellDataFile("controlcenter/dark/media-skip-backward-symbolic.svg");
    if (icon == "media-play")
        return shellDataFile("controlcenter/dark/media-playback-start-symbolic.svg");
    if (icon == "media-pause")
        return shellDataFile("controlcenter/dark/media-playback-pause-symbolic.svg");
    if (icon == "media-next")
        return shellDataFile("controlcenter/dark/media-skip-forward-symbolic.svg");
    if (icon == "stop")
        return shellDataFile("menubar/recording-stop.svg");
    return shellDataFile("controlcenter/dark/media-cover.svg");
}

// Media artwork from an MPRIS URL or path, with the built-in cover fallback.
inline std::string islandMediaFile(const std::string &url)
{
    std::string path;
    if (base::url::isLocalFile(url))
        path = base::url::toLocalFile(url).value_or(std::string());
    else if (url.starts_with('/'))
        path = url;
    if (path.empty())
        return shellDataFile("controlcenter/dark/media-cover.svg");
    return path;
}

inline ui::Color islandGlyphColor(const std::string &icon)
{
    if (icon == "camera")
        return ui::accent::green;
    if (icon == "microphone")
        return ui::accent::orange;
    if (icon == "system-audio")
        return ui::accent::purple;
    if (icon == "recording")
        return ui::accent::red;
    return ui::Theme::dark().text;
}

} // namespace cutefish::shell

#endif // CUTEFISH_SHELL_ISLAND_ISLAND_ART_H_
