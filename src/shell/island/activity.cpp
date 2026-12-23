// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "shell/island/activity.h"

#include <algorithm>
#include <format>

namespace cutefish::shell {

namespace {

bool sameContent(const Activity &a, const Activity &b)
{
    if (a.id != b.id || a.priority != b.priority || a.icon != b.icon || a.text != b.text
        || a.detail != b.detail || a.start != b.start || a.rows != b.rows
        || a.actions.size() != b.actions.size())
        return false;
    for (size_t i = 0; i < a.actions.size(); ++i) {
        if (a.actions[i].id != b.actions[i].id || a.actions[i].label != b.actions[i].label
            || a.actions[i].icon != b.actions[i].icon || a.actions[i].enabled != b.actions[i].enabled)
            return false;
    }
    return true;
}

} // namespace

std::string formatElapsed(std::chrono::seconds elapsed)
{
    const int64_t total = std::max<int64_t>(0, elapsed.count());
    const int64_t hours = total / 3600;
    const int64_t minutes = (total % 3600) / 60;
    const int64_t seconds = total % 60;
    if (hours > 0)
        return std::format("{:02}:{:02}:{:02}", hours, minutes, seconds);
    return std::format("{:02}:{:02}", minutes, seconds);
}

void ActivityModel::set(Activity activity)
{
    const auto found = std::find_if(m_activities.begin(), m_activities.end(),
                                    [&](const Activity &candidate) { return candidate.id == activity.id; });
    if (found != m_activities.end()) {
        if (sameContent(*found, activity))
            return;
        *found = std::move(activity);
    } else {
        m_activities.push_back(std::move(activity));
    }
    changed();
}

void ActivityModel::remove(const std::string &id)
{
    const auto found = std::find_if(m_activities.begin(), m_activities.end(),
                                    [&](const Activity &candidate) { return candidate.id == id; });
    if (found == m_activities.end())
        return;
    m_activities.erase(found);
    changed();
}

const Activity *ActivityModel::find(const std::string &id) const
{
    const auto found = std::find_if(m_activities.begin(), m_activities.end(),
                                    [&](const Activity &candidate) { return candidate.id == id; });
    return found == m_activities.end() ? nullptr : &*found;
}

std::vector<Activity> ActivityModel::ordered() const
{
    std::vector<Activity> result = m_activities;
    std::stable_sort(result.begin(), result.end(), [](const Activity &a, const Activity &b) {
        return int(a.priority) > int(b.priority);
    });
    return result;
}

const Activity *ActivityModel::primary() const
{
    const Activity *best = nullptr;
    for (const Activity &activity : m_activities) {
        if (!best || int(activity.priority) > int(best->priority))
            best = &activity;
    }
    return best;
}

} // namespace cutefish::shell
