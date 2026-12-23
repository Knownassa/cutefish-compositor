// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_SHELL_ISLAND_ACTIVITY_H_
#define CUTEFISH_SHELL_ISLAND_ACTIVITY_H_

#include <chrono>
#include <functional>
#include <string>
#include <vector>

#include "base/signal.h"

namespace cutefish::shell {

enum class ActivityPriority {
    Media,
    Privacy,
    Recording,
};

struct ActivityRow {
    std::string title;
    std::string detail;
    std::string icon;

    bool operator==(const ActivityRow &) const = default;
};

struct ActivityAction {
    std::string id;
    std::string label;
    std::string icon;
    bool enabled = true;
    std::function<void()> invoke;
};

// What the island shows, with no drawing in it.
struct Activity {
    std::string id;
    ActivityPriority priority = ActivityPriority::Media;
    // An icon name, or a file URL for media artwork.
    std::string icon;
    std::string text;
    std::string detail;
    std::chrono::system_clock::time_point start {};
    std::vector<ActivityRow> rows;
    std::vector<ActivityAction> actions;
};

std::string formatElapsed(std::chrono::seconds elapsed);

// The highest priority comes first; activities of the same priority keep
// the order they were added in.
class ActivityModel
{
public:
    void set(Activity activity);
    void remove(const std::string &id);
    const Activity *find(const std::string &id) const;
    const Activity *primary() const;
    std::vector<Activity> ordered() const;
    bool empty() const { return m_activities.empty(); }

    base::Signal<> changed;

private:
    std::vector<Activity> m_activities;
};

} // namespace cutefish::shell

#endif // CUTEFISH_SHELL_ISLAND_ACTIVITY_H_
