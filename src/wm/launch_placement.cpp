// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "wm/launch_placement.h"

#include <algorithm>

namespace cutefish::wm {

namespace {

bool asciiEqual(char left, char right)
{
    const auto lower = [](char value) {
        return value >= 'A' && value <= 'Z' ? char(value - 'A' + 'a') : value;
    };
    return lower(left) == lower(right);
}

bool endsWithDesktop(std::string_view value)
{
    constexpr std::string_view suffix = ".desktop";
    if (value.size() < suffix.size())
        return false;
    return std::equal(suffix.begin(), suffix.end(), value.end() - suffix.size(), asciiEqual);
}

} // namespace

std::string normalizeApplicationId(std::string_view id)
{
    std::string result;
    result.reserve(id.size());
    for (char value : id) {
        if (value >= 'A' && value <= 'Z')
            value = char(value - 'A' + 'a');
        result.push_back(value);
    }
    if (endsWithDesktop(result))
        result.resize(result.size() - std::string_view(".desktop").size());
    return result;
}

void LaunchPlacements::record(LaunchPlacement placement)
{
    while (m_entries.size() >= kMaxEntries)
        m_entries.pop_front();
    m_entries.push_back(std::move(placement));
}

void LaunchPlacements::prune(const OutputAvailable &outputAvailable, Clock::time_point now)
{
    std::erase_if(m_entries, [&](const LaunchPlacement &entry) {
        return entry.deadline <= now
                || (outputAvailable && !outputAvailable(entry.outputName));
    });
}

std::optional<LaunchPlacement> LaunchPlacements::take(const std::string &applicationId,
                                                      const std::string &activationToken,
                                                      const OutputAvailable &outputAvailable,
                                                      Clock::time_point now)
{
    prune(outputAvailable, now);

    auto selected = m_entries.end();
    if (!activationToken.empty()) {
        selected = std::find_if(m_entries.begin(), m_entries.end(),
                                [&](const LaunchPlacement &entry) {
                                    return entry.activationToken == activationToken;
                                });
    }
    const std::string normalizedId = normalizeApplicationId(applicationId);
    if (selected == m_entries.end() && !normalizedId.empty()) {
        selected = std::find_if(m_entries.begin(), m_entries.end(),
                                [&](const LaunchPlacement &entry) {
                                    return normalizeApplicationId(entry.applicationId) == normalizedId;
                                });
    }
    if (selected == m_entries.end())
        return std::nullopt;

    LaunchPlacement result = std::move(*selected);
    m_entries.erase(selected);
    return result;
}

} // namespace cutefish::wm
