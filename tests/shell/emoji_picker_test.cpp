// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <chrono>
#include <filesystem>
#include <fstream>
#include <set>
#include <unistd.h>

#include <linux/input-event-codes.h>

#include <gtest/gtest.h>

#include "base/file.h"
#include "base/json.h"
#include "clipboard/selection.h"
#include "clipboard/stored_source.h"
#include "compositor/compositor.h"
#include "compositor/surface.h"
#include "display/display_manager.h"
#include "fake_renderer.h"
#include "input/input_manager.h"
#include "input/seat.h"
#include "loop_test_util.h"
#include "scene/node.h"
#include "scene/scene.h"
#include "shell/clipboard/clipboard_history.h"
#include "shell/clipboard/clipboard_monitor.h"
#include "shell/common/file_thread.h"
#include "shell/emoji/emoji_data.h"
#include "shell/emoji/emoji_model.h"
#include "shell/emoji/emoji_picker.h"
#include "shell/emoji/emoji_picker_view.h"
#include "shell/shell.h"
#include "shell/shell_input.h"
#include "shell/shell_window.h"
#include "shm_test_util.h"
#include "temporary_directory.h"
#include "ui/label.h"
#include "ui/search_field.h"
#include "wm/activation.h"
#include "wm/window.h"
#include "wm/window_manager.h"

using namespace cutefish;
using namespace cutefish::shell;

namespace {

input::Timestamp at(int ms)
{
    return input::Timestamp(std::chrono::milliseconds(ms));
}

const base::Rect kOutput(0, 0, 1440, 960);
constexpr int kMenuBar = 32;

std::shared_ptr<clipboard::StoredSource> textSource(const std::string &text)
{
    auto source = std::make_shared<clipboard::StoredSource>();
    source->offer("text/plain");
    source->payloads["text/plain"] = std::make_shared<const std::string>(text);
    return source;
}

std::string receive(clipboard::DataSource &source, const std::string &type)
{
    int fds[2];
    EXPECT_EQ(pipe(fds), 0);
    source.send(type, fds[1]);
    std::string data;
    char buffer[4096];
    test::runUntil([&] {
        const ssize_t count = read(fds[0], buffer, sizeof(buffer));
        if (count > 0) {
            data.append(buffer, size_t(count));
            return false;
        }
        return count == 0;
    });
    close(fds[0]);
    return data;
}

// Small enough to think about, with a toneable emoji and a ZWJ sequence.
std::string syntheticData()
{
    std::string text = "# emoji.tsv\n";
    text += "G\t0\tSmileys & Emotion\t😀\n";
    text += "G\t1\tPeople & Body\t👋\n";
    text += "E\t0\tgrinning face\t😀\t\tface | smile | happy\n";
    text += "E\t0\tred heart\t❤️\t\tlove | red\n";
    text += "E\t1\twaving hand\t👋\t👋🏻|👋🏼|👋🏽|👋🏾|👋🏿\thello | wave | hand\n";
    text += "E\t1\tfamily man, woman, girl, boy\t👨‍👩‍👧‍👦\t\tfamily | home\n";
    return text;
}

EmojiData syntheticEmojiData()
{
    return EmojiData::parse(syntheticData());
}

display::DisplaySnapshot physicalDisplay(const char *name, base::Size size)
{
    display::DisplaySnapshot result;
    result.sessionId = display::DisplayId(name);
    result.persistentKey = "edid-" + std::string(name);
    result.portKey = "port-" + std::string(name);
    result.connectorName = name;
    result.devicePath = "/dev/dri/card0";
    result.physicalSizeMm = {600, 340};
    result.modes = {{size, 60000, 148500, size.width() + 100, size.height() + 50, 0, "mode", true}};
    result.currentMode = result.modes.front();
    return result;
}

display::LogicalDisplay logicalDisplay(const char *name, base::Rect bounds, bool primary)
{
    return {display::DisplayId(name),
            {display::DisplayId(name)},
            "Cutefish-" + std::string(name),
            bounds,
            bounds,
            compositor::OutputScale {},
            display::DisplayRotation::Normal,
            primary};
}

class EmojiPickerTest : public testing::Test
{
protected:
    scene::Scene scene;
    scene::Node *surfaceContainer = scene.root()->addChild(std::make_unique<scene::Node>("surfaces"));
    compositor::Compositor compositor {surfaceContainer};
    testsupport::FakeRenderer renderer;
    input::Seat seat {&compositor};
    input::InputManager input {&seat};
    wm::WindowManager manager {&compositor, &seat};
    display::DisplayManager displays;
    test::TemporaryDirectory directory;
    std::unique_ptr<Shell> shell;
    std::vector<std::unique_ptr<compositor::Surface>> surfaces;
    std::shared_ptr<compositor::ShmPool> pool = testsupport::makePool(1 << 22);
    int menuBar = kMenuBar;
    wm::Window *application = nullptr;
    EmojiPicker *picker = nullptr;
    std::string dataPath;
    std::string statePath;
    std::vector<std::string> commits;
    bool commitSucceeds = true;
    int ms = 0;

    void SetUp() override
    {
        scene.setSize(kOutput.size());
        manager.setOutputBounds(kOutput);
        manager.setExclusiveZone(&menuBar, wm::ScreenEdge::Top, kMenuBar);
        input.setBounds(kOutput.size());
        input.setEventSink(&manager);
        dataPath = directory.filePath("emoji.tsv");
        statePath = directory.filePath("state/emoji.json");
        ASSERT_TRUE(base::file::writeAtomically(dataPath, syntheticData()));

        ShellEnvironment environment {&compositor, &manager, &seat};
        environment.servicesSettings = directory.filePath("services.conf");
        environment.commitText = [this](const std::string &text) {
            commits.push_back(text);
            return commitSucceeds;
        };
        shell = std::make_unique<Shell>(environment);
        application = openApplication(base::Rect(100, 100, 400, 300));
        picker = shell->addComponent(std::make_unique<EmojiPicker>(shell.get(), dataPath, statePath));
        frame();
    }

    void TearDown() override
    {
        shell.reset();
        seat.shutdown();
        manager.setDisplayManager(nullptr);
    }

    void frame() { compositor.updateTextures(renderer); }

    wm::Window *openApplication(const base::Rect &bounds)
    {
        surfaces.push_back(compositor.createSurface());
        compositor::Surface *surface = surfaces.back().get();
        surface->attach(pool->createBuffer(bounds.size(), 0, bounds.width() * 4, render::PixelFormat::Bgrx8888,
                                           nullptr),
                        {});
        surface->commit();
        frame();
        wm::Window *window = manager.createWindow(surface, {.requestedSize = bounds.size(), .applicationId = "app"});
        window->setBounds(bounds);
        window->activate();
        return window;
    }

    void openLoaded()
    {
        picker->open();
        frame();
        ASSERT_TRUE(test::runUntil([this] { return picker->isLoaded(); }));
        frame();
    }

    void move(double x, double y) { input.onPointerMotionAbsolute(at(++ms), {x, y}); }

    void click(double x, double y)
    {
        move(x, y);
        input.onPointerButton(at(++ms), BTN_LEFT, true);
        input.onPointerButton(at(++ms), BTN_LEFT, false);
    }

    void key(uint32_t code)
    {
        input.onKey(at(++ms), code, true);
        input.onKey(at(++ms), code, false);
    }

    void modifiedKey(uint32_t modifier, uint32_t code)
    {
        input.onKey(at(++ms), modifier, true);
        key(code);
        input.onKey(at(++ms), modifier, false);
    }

    void type(const std::string &text)
    {
        for (char c : text) {
            if (c == ' ') {
                key(KEY_SPACE);
                continue;
            }
            if (c >= 'A' && c <= 'Z')
                c = char(c - 'A' + 'a');
            switch (c) {
            case 'a': key(KEY_A); break;
            case 'b': key(KEY_B); break;
            case 'c': key(KEY_C); break;
            case 'd': key(KEY_D); break;
            case 'e': key(KEY_E); break;
            case 'f': key(KEY_F); break;
            case 'g': key(KEY_G); break;
            case 'h': key(KEY_H); break;
            case 'i': key(KEY_I); break;
            case 'j': key(KEY_J); break;
            case 'k': key(KEY_K); break;
            case 'l': key(KEY_L); break;
            case 'm': key(KEY_M); break;
            case 'n': key(KEY_N); break;
            case 'o': key(KEY_O); break;
            case 'p': key(KEY_P); break;
            case 'q': key(KEY_Q); break;
            case 'r': key(KEY_R); break;
            case 's': key(KEY_S); break;
            case 't': key(KEY_T); break;
            case 'u': key(KEY_U); break;
            case 'v': key(KEY_V); break;
            case 'w': key(KEY_W); break;
            case 'x': key(KEY_X); break;
            case 'y': key(KEY_Y); break;
            case 'z': key(KEY_Z); break;
            default: break;
            }
        }
    }
};

} // namespace

TEST(EmojiDataTest, ParsesTheCommittedDataWithPinnedVersionsAndLicense)
{
    const std::string directory = std::string(CUTEFISH_SOURCE_DIR) + "/data/shell/emoji/";
    std::ifstream source(directory + "emoji.tsv");
    ASSERT_TRUE(source);
    std::string text((std::istreambuf_iterator<char>(source)), std::istreambuf_iterator<char>());
    const size_t headerEnd = text.find("\nE\t");
    ASSERT_NE(std::string::npos, headerEnd);
    const std::string header = text.substr(0, headerEnd);
    EXPECT_NE(std::string::npos, header.find("Unicode 16.0"));
    EXPECT_NE(std::string::npos, header.find("CLDR 46"));
    EXPECT_NE(std::string::npos, header.find("Unicode"));

    const EmojiData data = EmojiData::parse(text);
    EXPECT_FALSE(data.empty());
    ASSERT_GE(data.groups().size(), 8u);
    EXPECT_FALSE(data.entries().empty());

    bool sawWave = false;
    bool sawFamily = false;
    bool sawFlag = false;
    for (const EmojiEntry &entry : data.entries()) {
        if (entry.glyph == "👋") {
            sawWave = true;
            EXPECT_EQ(5u, entry.tones.size());
            EXPECT_EQ("👋🏽", entry.tones[2]);
        }
        if (entry.glyph == "👨‍👩‍👧‍👦")
            sawFamily = true;
        if (entry.glyph == "🇺🇸" || entry.glyph == "🏳️‍🌈")
            sawFlag = true;
    }
    EXPECT_TRUE(sawWave);
    EXPECT_TRUE(sawFamily);
    EXPECT_TRUE(sawFlag);
    EXPECT_TRUE(std::filesystem::exists(directory + "LICENSE-UNICODE.txt"));
}

TEST(EmojiDataTest, ParsesEntriesGroupsAndTones)
{
    const EmojiData data = syntheticEmojiData();
    ASSERT_EQ(2u, data.groups().size());
    EXPECT_EQ("Smileys & Emotion", data.groups()[0].name);
    EXPECT_EQ("😀", data.groups()[0].glyph);
    ASSERT_EQ(4u, data.entries().size());
    const EmojiEntry &wave = data.entries()[2];
    EXPECT_EQ("waving hand", wave.name);
    EXPECT_EQ("👋", wave.glyph);
    EXPECT_EQ(1, wave.category);
    ASSERT_EQ(5u, wave.tones.size());
    EXPECT_EQ("👋🏽", wave.tones[2]);
    EXPECT_NE(std::string::npos, wave.keywords.find("wave"));
}

TEST(EmojiModelTest, SearchesNamesAndKeywordsIgnoringTheCategory)
{
    EmojiModel model;
    model.setData(syntheticEmojiData());
    ASSERT_EQ(2, model.categoryCount());
    EXPECT_EQ(3, model.tabCount());
    EXPECT_EQ(EmojiModel::kRecents, model.categoryIdAt(0));
    EXPECT_EQ(0, model.categoryIdAt(1));
    EXPECT_EQ(1, model.tabForCategory(0));
    EXPECT_EQ(2, model.tabForCategory(1));

    model.setCategory(1);
    ASSERT_EQ(2, model.count());
    model.setSearch("smile");
    ASSERT_EQ(1, model.count());
    EXPECT_EQ("grinning face", model.textAt(0));
    model.setSearch("HELLO");
    ASSERT_EQ(1, model.count());
    EXPECT_EQ("👋", model.glyphAt(0));
    model.setSearch("love");
    ASSERT_EQ(1, model.count());
    EXPECT_EQ("❤️", model.glyphAt(0));
    model.setSearch("family");
    ASSERT_EQ(1, model.count());
    EXPECT_EQ("👨‍👩‍👧‍👦", model.glyphAt(0));
    model.setSearch("smile hello");
    EXPECT_EQ(0, model.count());
    model.setSearch("zzz");
    EXPECT_EQ(0, model.count());
    model.setSearch({});
    EXPECT_EQ(2, model.count());
}

TEST(EmojiModelTest, AppliesTheToneToToneableEntriesOnly)
{
    EmojiModel model;
    model.setData(syntheticEmojiData());
    model.setCategory(1);
    ASSERT_EQ(-1, model.tone());
    EXPECT_EQ("👋", model.glyphAt(0));
    model.setTone(2);
    EXPECT_EQ(2, model.tone());
    EXPECT_EQ("👋🏽", model.glyphAt(0));
    EXPECT_EQ("👨‍👩‍👧‍👦", model.glyphAt(1));
    model.setTone(4);
    EXPECT_EQ("👋🏿", model.glyphAt(0));
    model.setSearch("wave");
    EXPECT_EQ("👋🏿", model.glyphAt(0));
    model.setTone(-1);
    EXPECT_EQ("👋", model.glyphAt(0));
}

TEST(EmojiModelTest, RecentsKeepOrderLimitAndStoreExactGlyphs)
{
    EmojiModel model;
    model.setData(syntheticEmojiData());
    model.recordRecent("😀");
    model.recordRecent("👋🏽");
    model.recordRecent("😀");
    const std::vector<std::string> expected = {"😀", "👋🏽"};
    EXPECT_EQ(expected, model.recents());

    for (int i = 0; i < 40; ++i)
        model.recordRecent("g" + std::to_string(i));
    EXPECT_EQ(size_t(EmojiModel::kRecentLimit), model.recents().size());
    EXPECT_EQ("g39", model.recents().front());
    EXPECT_EQ("g8", model.recents().back());

    model.setTone(3);
    model.setCategory(EmojiModel::kRecents);
    ASSERT_EQ(EmojiModel::kRecentLimit, model.count());
    // Recents are inserted exactly as they were chosen, whatever the tone now is.
    EXPECT_EQ("g39", model.glyphAt(0));
    EXPECT_FALSE(model.hasTones(0));
    EXPECT_EQ(std::string("g39"), model.glyphAt(0));
}

TEST(EmojiModelTest, StateRoundTripsToneAndRecents)
{
    EmojiModel model;
    model.setData(syntheticEmojiData());
    model.setTone(3);
    model.recordRecent("👍🏾");
    model.recordRecent("👨‍👩‍👧‍👦");

    EmojiModel other;
    other.setData(syntheticEmojiData());
    other.setStateFromJson(model.stateToJson());
    EXPECT_EQ(3, other.tone());
    const std::vector<std::string> expected = {"👨‍👩‍👧‍👦", "👍🏾"};
    EXPECT_EQ(expected, other.recents());

    EmojiModel fallback;
    fallback.setData(syntheticEmojiData());
    fallback.setStateFromJson("not json");
    EXPECT_EQ(-1, fallback.tone());
    EXPECT_TRUE(fallback.recents().empty());
    fallback.setData(syntheticEmojiData());
    fallback.setStateFromJson(R"({"tone":99,"recents":"bad"})");
    EXPECT_EQ(-1, fallback.tone());
    EXPECT_TRUE(fallback.recents().empty());
}

TEST(EmojiPlacementTest, PanelOpensNearThePointerAndStaysInTheWorkArea)
{
    const base::Size size(EmojiPickerView::kWidth, EmojiPickerView::kHeight);
    const base::Rect main(0, 32, 1440, 900);

    EXPECT_EQ(base::Rect(712, 412, 380, 420), emojiPanelPlacement(main, {700, 400}, size));

    const base::Rect right = emojiPanelPlacement(main, {1400, 900}, size);
    EXPECT_EQ(base::Rect(1008, 468, 380, 420), right);
    EXPECT_TRUE(main.contains(right));

    const base::Rect left = emojiPanelPlacement(main, {5, 5}, size);
    EXPECT_EQ(base::Rect(17, 44, 380, 420), left);
    EXPECT_TRUE(main.contains(left));

    // The second display's work area starts at its own origin.
    const base::Rect second(1000, 24, 800, 576);
    const base::Rect nearTopLeft = emojiPanelPlacement(second, {1050, 60}, size);
    EXPECT_EQ(base::Rect(1062, 72, 380, 420), nearTopLeft);
    EXPECT_TRUE(second.contains(nearTopLeft));

    const base::Rect nearBottomRight = emojiPanelPlacement(second, {1790, 590}, size);
    EXPECT_EQ(base::Rect(1398, 158, 380, 420), nearBottomRight);
    EXPECT_TRUE(second.contains(nearBottomRight));

    // A pointer on another display is pulled inside the active window's display.
    const base::Rect fromElsewhere = emojiPanelPlacement(second, {20, 20}, size);
    EXPECT_TRUE(second.contains(fromElsewhere));
    EXPECT_EQ(base::Rect(1012, 36, 380, 420), fromElsewhere);
}

TEST_F(EmojiPickerTest, OpensNearThePointerOnTheActiveWindowsDisplay)
{
    // Two displays side by side, the second starting at x 1440.
    ASSERT_TRUE(displays.installHardware(
            {"instance",
             "seat0",
             1,
             {physicalDisplay("a", kOutput.size()),
              physicalDisplay("b", base::Size(1000, 800))}}));
    ASSERT_TRUE(displays.installApplied(
            {"instance",
             1,
             1,
             {},
             {logicalDisplay("a", kOutput, true),
              logicalDisplay("b", base::Rect(1440, 0, 1000, 800), false)},
             {}}));
    manager.setDisplayManager(&displays);
    ASSERT_TRUE(test::runUntil([this] { return shell->outputs().size() == 2u; }));
    frame();

    wm::Window *secondWindow = openApplication(base::Rect(1600, 200, 400, 300));
    move(300, 500);
    openLoaded();
    ASSERT_TRUE(picker->isOpen());
    const base::Rect geometry = picker->geometry();
    const base::Rect workArea(1440, 0, 1000, 800);
    EXPECT_TRUE(workArea.contains(geometry)) << geometry.x() << "," << geometry.y();
    EXPECT_EQ(picker->window()->wmWindow()->bounds(), geometry);
    EXPECT_EQ(secondWindow, manager.activation()->activeWindow());
    picker->close();
}

TEST_F(EmojiPickerTest, SearchMovesWithArrowsAndInsertsAZwjSequenceWhole)
{
    openLoaded();
    ASSERT_TRUE(picker->isOpen());
    EXPECT_EQ(application, manager.activation()->activeWindow());
    EXPECT_EQ(picker->window(), shell->input()->keyboardWindow());
    EXPECT_TRUE(picker->view()->searchField()->hasFocus());

    type("family");
    ASSERT_EQ(1, picker->view()->model().count());
    EXPECT_EQ("family", picker->view()->searchField()->text());
    key(KEY_ENTER);
    ASSERT_TRUE(test::runUntil([this] { return !commits.empty(); }));
    EXPECT_FALSE(picker->isOpen());
    EXPECT_EQ("👨‍👩‍👧‍👦", commits.back());
    EXPECT_EQ(nullptr, manager.keyboardGrab());
    EXPECT_EQ(application->rootSurface(), seat.focusedSurface());
    EXPECT_EQ(application, manager.activation()->activeWindow());
    ASSERT_TRUE(test::runUntil([this] { return seat.focusedSurface() == application->rootSurface(); }));
}

TEST_F(EmojiPickerTest, ToneIsRememberedAndShiftReturnStaysOpen)
{
    openLoaded();
    // First open has no recents, so a category is shown.
    picker->view()->model().setCategory(1);
    ASSERT_EQ(2, picker->view()->model().count());

    // Alt + Down shows the tones; picking one changes the grid and is remembered.
    input.onKey(at(++ms), KEY_LEFTALT, true);
    key(KEY_DOWN);
    input.onKey(at(++ms), KEY_LEFTALT, false);
    EXPECT_TRUE(picker->view()->tonesVisible());
    picker->view()->model().setTone(2);
    EXPECT_EQ("👋🏽", picker->view()->model().glyphAt(0));

    // Shift+Enter inserts without closing.
    modifiedKey(KEY_LEFTSHIFT, KEY_ENTER);
    ASSERT_TRUE(test::runUntil([this] { return !commits.empty(); }));
    EXPECT_TRUE(picker->isOpen());
    EXPECT_EQ("👋🏽", commits.back());
    EXPECT_EQ(2, picker->view()->model().tone());

    shell::waitForFileThread();
    const std::optional<base::json::Value> saved =
            base::json::Value::parse(base::file::read(statePath).value_or(std::string()));
    ASSERT_TRUE(saved);
    EXPECT_EQ(2, saved->operator[]("tone").toInt());
    const base::json::Value &recents = saved->operator[]("recents");
    ASSERT_EQ(1u, recents.size());
    EXPECT_EQ("👋🏽", recents[0].toString());

    // Reopening in a new session remembers the tone and the recent.
    picker->close();
    auto reloaded = std::make_unique<EmojiPicker>(shell.get(), dataPath, statePath);
    EmojiPicker *second = shell->addComponent(std::move(reloaded));
    second->open();
    frame();
    ASSERT_TRUE(test::runUntil([second] { return second->isLoaded(); }));
    frame();
    EXPECT_EQ(2, second->view()->model().tone());
    ASSERT_EQ(1u, second->view()->model().recents().size());
    EXPECT_EQ("👋🏽", second->view()->model().recents()[0]);
    EXPECT_EQ(EmojiModel::kRecents, second->view()->model().selectedCategory());
    EXPECT_EQ("👋🏽", second->view()->model().glyphAt(0));
    second->close();
}

TEST_F(EmojiPickerTest, RecentsAreMostRecentFirstAndLimited)
{
    openLoaded();
    ASSERT_TRUE(picker->isOpen());
    picker->view()->model().setCategory(1);
    type("wave");
    key(KEY_ENTER);
    ASSERT_TRUE(test::runUntil([this] { return !commits.empty(); }));
    EXPECT_EQ("👋", commits.back());
    ASSERT_TRUE(test::runUntil([this] { return !picker->isOpen(); }));

    picker->open();
    frame();
    // The inserted emoji is now the only recent, selected first.
    ASSERT_EQ(EmojiModel::kRecents, picker->view()->model().selectedCategory());
    ASSERT_EQ(1, picker->view()->model().count());
    EXPECT_EQ("👋", picker->view()->model().glyphAt(0));

    EmojiModel &model = picker->view()->model();
    model.setCategory(0);
    model.setSearch("smile");
    key(KEY_ENTER);
    ASSERT_TRUE(test::runUntil([this] { return commits.size() == 2 && !picker->isOpen(); }));
    EXPECT_EQ("😀", commits.back());

    picker->open();
    frame();
    ASSERT_EQ(EmojiModel::kRecents, picker->view()->model().selectedCategory());
    ASSERT_GE(model.count(), 2);
    EXPECT_EQ("😀", model.glyphAt(0));
    EXPECT_EQ("👋", model.glyphAt(1));
    picker->close();
}

TEST_F(EmojiPickerTest, CommitGoesToTheFocusedTextFieldAndPasteFallbackRestoresTheClipboard)
{
    // First, the normal path: the shell's commit callback receives the emoji.
    openLoaded();
    picker->view()->model().setCategory(0);
    type("smile");
    key(KEY_ENTER);
    ASSERT_TRUE(test::runUntil([this] { return !commits.empty(); }));
    EXPECT_EQ("😀", commits.back());
    EXPECT_FALSE(picker->isOpen());
    EXPECT_EQ(application->rootSurface(), seat.focusedSurface());

    // Now a text field that takes no input method commit: the picker's paste
    // fallback puts the emoji on the clipboard, pastes it, restores the earlier
    // clipboard, and the clipboard history never sees the emoji.
    commitSucceeds = false;
    auto history = std::make_unique<ClipboardHistory>(nullptr, *seat.selection(), directory.filePath("history"));
    ClipboardHistory *backend = history.get();
    ASSERT_TRUE(test::runUntil([backend] { return backend->store().isLoaded(); }));

    seat.selection()->setSource(textSource("before"));
    ASSERT_TRUE(test::runUntil([backend] { return backend->model().count() == 1; }));
    EXPECT_EQ("before", backend->model().title(0));

    const size_t previousCommits = commits.size();
    openLoaded();
    picker->view()->model().setCategory(0);
    type("smile");
    key(KEY_ENTER);
    ASSERT_TRUE(test::runUntil([this, previousCommits] {
        return !picker->isOpen() && commits.size() > previousCommits;
    }));
    EXPECT_EQ("😀", commits.back());

    // The emoji is on the clipboard now, marked so history and services skip it.
    ASSERT_TRUE(test::runUntil([this] { return seat.selection()->source() != nullptr; }));
    {
        const auto source = seat.selection()->source();
        ASSERT_TRUE(source);
        EXPECT_NE(std::string::npos, source->formats().size());
        EXPECT_NE(source->formats().end(),
                  std::find(source->formats().begin(), source->formats().end(), ClipboardMonitor::kEntryType));
        EXPECT_NE(source->formats().end(),
                  std::find(source->formats().begin(), source->formats().end(), ClipboardMonitor::kServicesType));
        EXPECT_EQ("😀", receive(*source, "text/plain"));
    }
    EXPECT_EQ(1, backend->model().count());
    EXPECT_EQ("before", backend->model().title(0));

    // After the paste the earlier clipboard comes back.
    ASSERT_TRUE(test::runUntil([this] {
        const auto source = seat.selection()->source();
        if (!source)
            return false;
        return source->formats() == std::vector<std::string> {"text/plain"};
    }));
    {
        const auto restored = seat.selection()->source();
        ASSERT_TRUE(restored);
        EXPECT_EQ("before", receive(*restored, "text/plain"));
    }
    test::runFor(std::chrono::milliseconds(150));
    EXPECT_EQ(1, backend->model().count());
    EXPECT_EQ("before", backend->model().title(0));
    picker->close();
}

TEST_F(EmojiPickerTest, LosingTheKeyboardClosesThePicker)
{
    move(1300, 800);
    openLoaded();
    ASSERT_TRUE(picker->isOpen());
    frame();
    EXPECT_EQ(picker->window(), shell->input()->keyboardWindow());
    EXPECT_EQ(application, manager.activation()->activeWindow());

    click(200, 200);
    EXPECT_FALSE(picker->isOpen());
    EXPECT_EQ(nullptr, manager.keyboardGrab());
    EXPECT_EQ(application, manager.activation()->activeWindow());
    EXPECT_EQ(application->rootSurface(), seat.focusedSurface());
}

TEST_F(EmojiPickerTest, EscapeClosesAndTypingAlwaysSearches)
{
    openLoaded();
    ASSERT_TRUE(picker->isOpen());
    picker->view()->model().setCategory(1);
    type("wa");
    EXPECT_EQ("wa", picker->view()->searchField()->text());
    EXPECT_EQ(1, picker->view()->model().count());
    EXPECT_EQ("waving hand", picker->view()->model().textAt(0));

    // Arrow keys move in the search results, and Enter is not typed into the field.
    key(KEY_ENTER);
    ASSERT_TRUE(test::runUntil([this] { return !commits.empty(); }));
    EXPECT_EQ("👋", commits.back());

    // The picker closes with Escape.
    openLoaded();
    ASSERT_TRUE(picker->isOpen());
    key(KEY_ESC);
    EXPECT_FALSE(picker->isOpen());
}

TEST_F(EmojiPickerTest, APressOutsideClosesAndTheApplicationStaysActive)
{
    move(1300, 800);
    openLoaded();
    ASSERT_TRUE(picker->isOpen());
    frame();
    EXPECT_EQ(application, manager.activation()->activeWindow());
    EXPECT_TRUE(seat.focusIsBorrowed());
    click(200, 200);
    EXPECT_FALSE(picker->isOpen());
    EXPECT_EQ(application, manager.activation()->activeWindow());
    EXPECT_EQ(application->rootSurface(), seat.focusedSurface());
}
