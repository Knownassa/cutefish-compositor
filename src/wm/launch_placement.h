// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_WM_LAUNCH_PLACEMENT_H_
#define CUTEFISH_WM_LAUNCH_PLACEMENT_H_

#include <chrono>
#include <cstddef>
#include <deque>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace cutefish::wm {

// xdg-activation tokens and the launch records that point at the same start
// stop being accepted together.
inline constexpr std::chrono::seconds kActivationTokenLifetime(10);

std::string normalizeApplicationId(std::string_view id);

struct LaunchPlacement {
    std::string applicationId;
    std::string activationToken;
    std::string outputName;
    std::chrono::steady_clock::time_point deadline;
};

// Recent app starts from the shell, kept until the first window takes one or
// the token lifetime ends.
class LaunchPlacements
{
public:
    using Clock = std::chrono::steady_clock;
    using OutputAvailable = std::function<bool(const std::string &)>;

    static constexpr size_t kMaxEntries = 64;

    void record(LaunchPlacement placement);
    // Matches the activation token first, then the app id. A record is used
    // once. Records whose output is gone are dropped.
    std::optional<LaunchPlacement> take(const std::string &applicationId,
                                        const std::string &activationToken,
                                        const OutputAvailable &outputAvailable,
                                        Clock::time_point now = Clock::now());
    void prune(const OutputAvailable &outputAvailable, Clock::time_point now = Clock::now());
    size_t size() const { return m_entries.size(); }

private:
    std::deque<LaunchPlacement> m_entries;
};

} // namespace cutefish::wm

#endif // CUTEFISH_WM_LAUNCH_PLACEMENT_H_
