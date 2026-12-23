// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "shell/island/activity_sources.h"

#include <algorithm>
#include <utility>

#include "base/i18n.h"
#include "shell/menubar/mpris.h"

using cutefish::i18n::tr;

namespace cutefish::shell {

namespace {

std::string joined(const std::vector<std::string> &parts)
{
    std::string result;
    for (const std::string &part : parts) {
        if (part.empty())
            continue;
        if (!result.empty())
            result += tr(" and ");
        result += part;
    }
    return result;
}

} // namespace

ActivitySources::ActivitySources(ActivityModel &model)
    : m_model(model)
{
}

ActivitySources::~ActivitySources()
{
    followDevices(nullptr);
    m_mprisChanged.reset();
    m_playerChanged.reset();
}

void ActivitySources::setRecording(bool recording, std::chrono::system_clock::time_point started, bool microphone,
                                   std::string target)
{
    // Unset until the recorder reports "started".
    const bool active = recording && started != std::chrono::system_clock::time_point {};
    if (!active) {
        m_model.remove("recording");
        return;
    }
    Activity activity;
    activity.id = "recording";
    activity.priority = ActivityPriority::Recording;
    activity.icon = "recording";
    activity.text = target.empty() ? tr("Screen recording") : std::move(target);
    activity.detail = microphone ? tr("Microphone on") : tr("Microphone off");
    activity.start = started;
    if (m_stopRecording) {
        ActivityAction stop;
        stop.id = "stop";
        stop.label = tr("Stop");
        stop.icon = "stop";
        stop.invoke = m_stopRecording;
        activity.actions.push_back(std::move(stop));
    }
    m_model.set(std::move(activity));
}

void ActivitySources::setDevices(const std::vector<DeviceUsage::Application> &applications)
{
    if (applications.empty()) {
        m_model.remove("privacy");
        return;
    }

    bool camera = false;
    bool microphone = false;
    bool audio = false;
    Activity activity;
    activity.id = "privacy";
    activity.priority = ActivityPriority::Privacy;
    for (const DeviceUsage::Application &application : applications) {
        camera = camera || application.camera;
        microphone = microphone || application.microphone;
        audio = audio || application.systemAudio;

        ActivityRow row;
        row.title = application.name.empty() ? tr("Unknown application") : application.name;
        row.icon = application.icon;
        std::vector<std::string> devices;
        if (application.camera)
            devices.push_back(tr("Camera"));
        if (application.microphone)
            devices.push_back(tr("Microphone"));
        if (application.systemAudio)
            devices.push_back(tr("Audio"));
        row.detail = joined(devices);
        activity.rows.push_back(std::move(row));
    }

    if (camera && microphone)
        activity.text = tr("Camera and microphone in use");
    else if (camera)
        activity.text = tr("Camera in use");
    else if (microphone)
        activity.text = tr("Microphone in use");
    else
        activity.text = tr("Audio in use");
    activity.icon = camera ? "camera" : microphone ? "microphone" : "system-audio";
    m_model.set(std::move(activity));
}

void ActivitySources::setMedia(const std::optional<MediaActivity> &media)
{
    if (!media) {
        m_model.remove("media");
        return;
    }
    Activity activity;
    activity.id = "media";
    activity.priority = ActivityPriority::Media;
    activity.icon = media->artUrl;
    activity.text = media->title;
    activity.detail = media->artist;

    const auto addAction = [&](std::string id, std::string label, std::string icon, bool enabled,
                               auto invoke) {
        ActivityAction action;
        action.id = std::move(id);
        action.label = std::move(label);
        action.icon = std::move(icon);
        action.enabled = enabled;
        action.invoke = std::move(invoke);
        activity.actions.push_back(std::move(action));
    };
    MprisManager *mpris = m_mpris;
    const auto call = [mpris](auto method) {
        return [mpris, method] {
            if (mpris)
                if (MprisPlayer *player = mpris->current())
                    (player->*method)();
        };
    };
    addAction("previous", tr("Previous"), "media-previous", media->canPrevious,
              call(&MprisPlayer::previous));
    addAction(media->playing ? "pause" : "play", media->playing ? tr("Pause") : tr("Play"),
              media->playing ? "media-pause" : "media-play", media->canPlayPause,
              call(&MprisPlayer::playPause));
    addAction("next", tr("Next"), "media-next", media->canNext, call(&MprisPlayer::next));
    m_model.set(std::move(activity));
}

void ActivitySources::followDevices(DeviceUsage *usage)
{
    m_devicesChanged.reset();
    if (m_devices == usage)
        return;
    m_devices = usage;
    if (m_devices) {
        m_devicesChanged = m_devices->applicationsChanged.connect([this] { refreshDevices(); });
        refreshDevices();
    }
}

void ActivitySources::refreshDevices()
{
    setDevices(m_devices ? m_devices->applications() : std::vector<DeviceUsage::Application>());
}

void ActivitySources::followMedia(MprisManager &mpris)
{
    m_mprisChanged.reset();
    m_playerChanged.reset();
    m_mpris = &mpris;
    m_mprisChanged = mpris.currentChanged.connect([this] { refreshMedia(); });
    m_playerChanged = mpris.currentPlayerChanged.connect([this] { refreshMedia(); });
    refreshMedia();
}

void ActivitySources::refreshMedia()
{
    MprisPlayer *player = m_mpris ? m_mpris->current() : nullptr;
    if (!player) {
        setMedia(std::nullopt);
        return;
    }
    MediaActivity media;
    media.id = player->service();
    media.title = player->title();
    if (media.title.empty())
        media.title = player->identity();
    media.artist = player->artist();
    media.artUrl = player->artUrl();
    media.playing = player->playbackStatus() == MprisPlayer::PlaybackStatus::Playing;
    media.canPrevious = player->canGoPrevious();
    media.canPlayPause = player->canPlay() || player->canPause();
    media.canNext = player->canGoNext();
    setMedia(media);
}

} // namespace cutefish::shell
