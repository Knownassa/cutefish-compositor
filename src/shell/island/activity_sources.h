// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_SHELL_ISLAND_ACTIVITY_SOURCES_H_
#define CUTEFISH_SHELL_ISLAND_ACTIVITY_SOURCES_H_

#include <chrono>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "base/signal.h"
#include "shell/island/activity.h"
#include "shell/menubar/device_usage.h"

namespace cutefish::shell {

class MprisManager;

struct MediaActivity {
    std::string id;
    std::string title;
    std::string artist;
    std::string artUrl;
    bool playing = true;
    bool canPrevious = true;
    bool canPlayPause = true;
    bool canNext = true;
};

// Turns the recorder, device usage and media player into activities.
class ActivitySources
{
public:
    explicit ActivitySources(ActivityModel &model);
    ~ActivitySources();

    ActivitySources(const ActivitySources &) = delete;
    ActivitySources &operator=(const ActivitySources &) = delete;

    // `target` describes what is recorded; empty means the whole screen.
    void setRecording(bool recording, std::chrono::system_clock::time_point started, bool microphone,
                      std::string target = {});
    void setDevices(const std::vector<DeviceUsage::Application> &applications);
    void setMedia(const std::optional<MediaActivity> &media);

    // Follow `usage` and `mpris` until they or this go. Null detaches.
    void followDevices(DeviceUsage *usage);
    void followMedia(MprisManager &mpris);
    void setRecordingStop(std::function<void()> stop) { m_stopRecording = std::move(stop); }

private:
    void refreshDevices();
    void refreshMedia();

    ActivityModel &m_model;
    std::function<void()> m_stopRecording;
    DeviceUsage *m_devices = nullptr;
    MprisManager *m_mpris = nullptr;
    base::Subscription m_devicesChanged;
    base::Subscription m_mprisChanged;
    base::Subscription m_playerChanged;
};

} // namespace cutefish::shell

#endif // CUTEFISH_SHELL_ISLAND_ACTIVITY_SOURCES_H_
