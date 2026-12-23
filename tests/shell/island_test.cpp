// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <chrono>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "shell/island/activity.h"
#include "shell/island/activity_sources.h"
#include "shell/island/island_layout.h"
#include "shell/menubar/device_usage.h"
#include "ui/geometry.h"

using namespace cutefish;

namespace {

std::chrono::system_clock::time_point at(int seconds)
{
    return std::chrono::system_clock::time_point(std::chrono::seconds(seconds));
}

shell::Activity activity(const std::string &id, shell::ActivityPriority priority, const std::string &text,
                         int start)
{
    shell::Activity result;
    result.id = id;
    result.priority = priority;
    result.icon = id;
    result.text = text;
    result.start = at(start);
    return result;
}

} // namespace

TEST(IslandActivityModelTest, OrdersByPriorityAndReplacesById)
{
    shell::ActivityModel model;
    int changes = 0;
    base::Subscription subscription = model.changed.connect([&] { ++changes; });
    EXPECT_TRUE(model.empty());
    EXPECT_EQ(nullptr, model.primary());

    model.set(activity("media", shell::ActivityPriority::Media, "Now playing", 10));
    model.set(activity("privacy", shell::ActivityPriority::Privacy, "Microphone", 20));
    model.set(activity("recording", shell::ActivityPriority::Recording, "Recording", 30));
    ASSERT_EQ(3u, model.ordered().size());
    EXPECT_EQ("recording", model.ordered()[0].id);
    EXPECT_EQ("privacy", model.ordered()[1].id);
    EXPECT_EQ("media", model.ordered()[2].id);
    ASSERT_NE(nullptr, model.primary());
    EXPECT_EQ("recording", model.primary()->id);
    EXPECT_EQ(3, changes);

    model.set(activity("privacy", shell::ActivityPriority::Privacy, "Camera and microphone", 25));
    EXPECT_EQ(3u, model.ordered().size());
    ASSERT_NE(nullptr, model.find("privacy"));
    EXPECT_EQ("Camera and microphone", model.find("privacy")->text);
    EXPECT_EQ(4, changes);

    model.remove("recording");
    ASSERT_NE(nullptr, model.primary());
    EXPECT_EQ("privacy", model.primary()->id);
    EXPECT_EQ(5, changes);
    model.remove("missing");
    EXPECT_EQ(5, changes);
}

TEST(IslandActivitySourcesTest, RecordingTimeCountsFromStarted)
{
    shell::ActivityModel model;
    shell::ActivitySources sources(model);
    int stops = 0;
    sources.setRecordingStop([&] { ++stops; });
    sources.setRecording(true, at(100), true);
    const shell::Activity *recording = model.find("recording");
    ASSERT_NE(nullptr, recording);
    EXPECT_EQ(at(100), recording->start);
    EXPECT_EQ("01:05", shell::formatElapsed(std::chrono::seconds(65)));
    EXPECT_EQ("00:00", shell::formatElapsed(std::chrono::seconds(0)));
    EXPECT_EQ("10:00:00", shell::formatElapsed(std::chrono::seconds(36000)));
    // A microphone in use is recorded on the same activity's detail.
    EXPECT_TRUE(recording->detail.find("microphone") != std::string::npos
                || recording->detail.find("Microphone") != std::string::npos);
    ASSERT_EQ(1u, recording->actions.size());
    EXPECT_EQ("stop", recording->actions.front().id);
    recording->actions.front().invoke();
    EXPECT_EQ(1, stops);

    sources.setRecording(false, {}, false);
    EXPECT_EQ(nullptr, model.find("recording"));
}

TEST(IslandActivitySourcesTest, ARecordingThatFailsLeavesNoActivity)
{
    shell::ActivityModel model;
    shell::ActivitySources sources(model);
    // Before the recorder reports "started", the start time is unset and
    // nothing has been recorded yet.
    sources.setRecording(true, {}, false);
    EXPECT_EQ(nullptr, model.find("recording"));
    EXPECT_TRUE(model.empty());

    sources.setRecording(true, at(100), false);
    ASSERT_NE(nullptr, model.find("recording"));
    // The recorder fails or exits: the start time is cleared and the
    // activity goes with it.
    sources.setRecording(false, {}, false);
    EXPECT_EQ(nullptr, model.find("recording"));
    EXPECT_TRUE(model.empty());
}

TEST(IslandActivitySourcesTest, TwoAppsUsingTheMicrophoneShareOnePrivacyActivity)
{
    shell::ActivityModel model;
    shell::ActivitySources sources(model);
    shell::DeviceUsage::Application voice;
    voice.name = "Voice";
    voice.icon = "voice";
    voice.microphone = true;
    shell::DeviceUsage::Application browser;
    browser.name = "Browser";
    browser.icon = "browser";
    browser.microphone = true;
    sources.setDevices({voice, browser});

    const shell::Activity *privacy = model.find("privacy");
    ASSERT_NE(nullptr, privacy);
    ASSERT_EQ(2u, privacy->rows.size());
    EXPECT_EQ("Voice", privacy->rows[0].title);
    EXPECT_EQ("Browser", privacy->rows[1].title);
    EXPECT_EQ(shell::ActivityPriority::Privacy, privacy->priority);

    sources.setDevices({});
    EXPECT_EQ(nullptr, model.find("privacy"));
}

TEST(IslandActivitySourcesTest, APlayerThatQuitsLeavesNoMediaActivity)
{
    shell::ActivityModel model;
    shell::ActivitySources sources(model);
    shell::MediaActivity playing;
    playing.id = "org.mpris.MediaPlayer2.music";
    playing.title = "Song";
    playing.artist = "Band";
    playing.artUrl = "file:///art.png";
    sources.setMedia(playing);
    const shell::Activity *media = model.find("media");
    ASSERT_NE(nullptr, media);
    EXPECT_EQ("Song", media->text);
    EXPECT_EQ("Band", media->detail);
    EXPECT_EQ(shell::ActivityPriority::Media, media->priority);

    sources.setMedia(std::nullopt);
    EXPECT_EQ(nullptr, model.find("media"));
}

TEST(IslandLayoutTest, MovesIntoTheFreeGapAndShrinksToItsIcon)
{
    // The gap holds the centre.
    const shell::IslandLayout centered = shell::islandLayout(1440, 32, 600, 1000, 180, 24);
    EXPECT_TRUE(centered.visible());
    EXPECT_FALSE(centered.iconOnly);
    EXPECT_DOUBLE_EQ(630, centered.rect.x);
    EXPECT_DOUBLE_EQ(180, centered.rect.width);

    // Long app menus reach past the centre: the pill moves right of them.
    const shell::IslandLayout moved = shell::islandLayout(1440, 32, 700, 900, 180, 24);
    EXPECT_TRUE(moved.visible());
    EXPECT_FALSE(moved.iconOnly);
    EXPECT_DOUBLE_EQ(700, moved.rect.x);
    EXPECT_LE(moved.rect.x + moved.rect.width, 900);

    // Too narrow for the pill: it becomes its icon and stays in the gap.
    const shell::IslandLayout shrunk = shell::islandLayout(1440, 32, 700, 760, 180, 24);
    EXPECT_TRUE(shrunk.visible());
    EXPECT_TRUE(shrunk.iconOnly);
    EXPECT_DOUBLE_EQ(24, shrunk.rect.width);
    EXPECT_GE(shrunk.rect.x, 700);
    EXPECT_LE(shrunk.rect.x + shrunk.rect.width, 760);

    // Too narrow even for the icon: it hides and never covers the menu.
    const shell::IslandLayout hidden = shell::islandLayout(1440, 32, 700, 710, 180, 24);
    EXPECT_FALSE(hidden.visible());

    // Nothing active: it stays hidden even with a wide gap.
    EXPECT_FALSE(shell::islandLayout(1440, 32, 0, 1440, 0, 24).visible());
}

TEST(IslandLayoutTest, StopItemReturnsWhenTheRecordingIslandCannotShow)
{
    const shell::IslandLayout shown = shell::islandLayout(1440, 32, 600, 1000, 180, 24);
    const shell::IslandLayout shrunk = shell::islandLayout(1440, 32, 700, 760, 180, 24);
    const shell::IslandLayout hidden = shell::islandLayout(1440, 32, 700, 710, 180, 24);
    EXPECT_FALSE(shell::stopItemVisible(true, shown));
    EXPECT_FALSE(shell::stopItemVisible(true, shrunk));
    EXPECT_TRUE(shell::stopItemVisible(true, hidden));
    EXPECT_FALSE(shell::stopItemVisible(false, hidden));
}

TEST(IslandLayoutTest, AnIdleIslandNeedsNoSecondUpdates)
{
    EXPECT_FALSE(shell::needsElapsedTimer(nullptr));
    shell::Activity media = activity("media", shell::ActivityPriority::Media, "Now playing", 1);
    EXPECT_FALSE(shell::needsElapsedTimer(&media));
    shell::Activity privacy = activity("privacy", shell::ActivityPriority::Privacy, "Microphone", 1);
    EXPECT_FALSE(shell::needsElapsedTimer(&privacy));
    shell::Activity recording = activity("recording", shell::ActivityPriority::Recording, "Recording", 1);
    EXPECT_TRUE(shell::needsElapsedTimer(&recording));
}
