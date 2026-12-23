// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "shell/emoji/emoji_picker.h"

#include <chrono>
#include <utility>

#include "base/dbus.h"
#include "base/file.h"
#include "base/paths.h"
#include "clipboard/selection.h"
#include "clipboard/stored_source.h"
#include "input/seat.h"
#include "shell/clipboard/clipboard_monitor.h"
#include "shell/common/file_thread.h"
#include "shell/emoji/emoji_data.h"
#include "shell/emoji/emoji_picker_view.h"
#include "shell/shell_data.h"
#include "shell/shell_window.h"
#include "ui/theme.h"
#include "wm/activation.h"
#include "wm/window.h"
#include "wm/window_manager.h"

namespace cutefish::shell {

namespace {

struct LoadedEmoji {
    EmojiData data;
    std::string state;
};

} // namespace

EmojiPicker::EmojiPicker(Shell *shell, std::string dataPath, std::string statePath)
    : m_shell(shell)
    , m_dataPath(std::move(dataPath))
    , m_statePath(std::move(statePath))
{
    if (m_dataPath.empty())
        m_dataPath = shellDataFile("emoji/emoji.tsv");
    if (m_statePath.empty())
        m_statePath = base::paths::cacheHome() + "/cutefish/emoji.json";

    m_window = std::make_unique<ShellWindow>(shell, wm::WindowRole::Picker);
    auto view = std::make_unique<EmojiPickerView>(m_model);
    m_view = view.get();
    m_view->onCommit = [this](const std::string &glyph, bool keepOpen) { commit(glyph, keepOpen); };
    m_view->onCloseRequested = [this] { close(); };
    m_view->onPainted = [this] { applyGlass(); };
    m_view->onToneChanged = [this] { saveState(); };
    m_window->setContentView(std::move(view));
    m_window->setSize(base::Size(EmojiPickerView::kWidth, EmojiPickerView::kHeight));
    m_window->onKeyboardFocusChanged = [this](bool focused) {
        if (focused) {
            m_hadKeyboard = true;
        } else if (m_hadKeyboard && isOpen()) {
            m_hadKeyboard = false;
            close();
        }
    };
    m_window->onCloseRequested = [this] { close(); };
    applyGlass();

    m_restoreTimer.setSingleShot(true);
    m_restoreTimer.setInterval(std::chrono::milliseconds(200));

    m_subscriptions.push_back(m_shell->outputsChanged.connect([this] {
        if (isOpen())
            place();
    }));
}

EmojiPicker::~EmojiPicker()
{
    m_subscriptions.clear();
    m_loadJob.cancel();
    m_restoreTimer.stop();
    if (m_view) {
        m_view->onCommit = nullptr;
        m_view->onCloseRequested = nullptr;
        m_view->onPainted = nullptr;
        m_view->onToneChanged = nullptr;
        m_view = nullptr;
    }
    m_window.reset();
    if (m_object) {
        if (auto *bus = m_shell->bus())
            bus->releaseName("org.cutefish.EmojiPicker");
        m_object.reset();
    }
}

bool EmojiPicker::isOpen() const
{
    return m_window && m_window->isShown();
}

base::Rect EmojiPicker::geometry() const
{
    const base::Size size(EmojiPickerView::kWidth, EmojiPickerView::kHeight);
    const Shell::Output *output = nullptr;
    if (wm::WindowManager *manager = m_shell->windowManager()) {
        if (wm::Window *active = manager->activation()->activeWindow();
            active && active->role() == wm::WindowRole::Normal && active->isVisible()) {
            output = m_shell->outputAt(active->bounds().center());
        }
    }
    base::PointF pointer;
    if (m_shell->seat())
        pointer = m_shell->seat()->pointerLocation();
    if (!output)
        output = m_shell->outputAt(pointer.toPoint());
    if (!output)
        return base::Rect(0, 0, size.width(), size.height());
    return emojiPanelPlacement(m_shell->workArea(*output), pointer, size);
}

void EmojiPicker::place()
{
    m_window->setGeometry(geometry());
}

void EmojiPicker::applyGlass()
{
    const bool dark = ui::Theme::current().darkMode;
    if (int(dark) == m_glassDark)
        return;
    m_glassDark = dark;
    const render::GlassParams glass = dark ? popupGlass(0.10, 0.10, 0.11, 0.75)
                                           : popupGlass(0.90, 0.90, 0.92, 0.72);
    m_window->setBackgroundBlur(base::Rect(0, 0, EmojiPickerView::kWidth, EmojiPickerView::kHeight),
                                int(EmojiPickerView::kCardRadius), glass);
}

void EmojiPicker::open()
{
    if (isOpen())
        return;
    m_hadKeyboard = false;
    place();
    applyGlass();
    m_view->reset();
    m_window->show();
    if (!m_loaded)
        startLoad();
}

void EmojiPicker::close()
{
    m_hadKeyboard = false;
    m_window->hide();
}

void EmojiPicker::toggle()
{
    if (isOpen())
        close();
    else
        open();
}

bool EmojiPicker::registerService()
{
    if (m_object)
        return true;
    base::dbus::Connection *bus = m_shell->bus();
    if (!bus)
        return false;
    auto object = std::make_unique<base::dbus::Object>(bus, "/EmojiPicker", "org.cutefish.EmojiPicker");
    object->addMethod("toggle", [this] { toggle(); });
    if (!object->publish()
        || !bus->requestName("org.cutefish.EmojiPicker", base::dbus::Connection::DoNotQueue)) {
        return false;
    }
    m_object = std::move(object);
    return true;
}

void EmojiPicker::startLoad()
{
    if (m_loadJob.isPending())
        return;
    m_loadJob = runOnFileThread(
            [dataPath = m_dataPath, statePath = m_statePath] {
                LoadedEmoji loaded;
                loaded.data = EmojiData::loadFile(dataPath);
                loaded.data.filterByInstalledFonts();
                loaded.state = base::file::read(statePath).value_or(std::string());
                return loaded;
            },
            [this](LoadedEmoji loaded) {
                m_model.setStateFromJson(loaded.state);
                m_model.setData(std::move(loaded.data));
                m_loaded = true;
            });
}

void EmojiPicker::saveState()
{
    const std::string json = m_model.stateToJson();
    const std::string path = m_statePath;
    fileThread().post([path, json] { base::file::writeAtomically(path, json); });
}

void EmojiPicker::commit(const std::string &glyph, bool keepOpen)
{
    m_model.recordRecent(glyph);
    saveState();
    if (!keepOpen)
        close();
    if (m_shell->commitText(glyph))
        return;
    pasteFallback(glyph);
}

void EmojiPicker::pasteFallback(const std::string &glyph)
{
    if (!m_shell->seat())
        return;
    clipboard::SelectionController *selection = m_shell->seat()->selection();
    if (!selection)
        return;

    std::shared_ptr<clipboard::StoredSource> previous;
    if (const auto current = std::dynamic_pointer_cast<clipboard::StoredSource>(selection->source())) {
        previous = std::make_shared<clipboard::StoredSource>();
        for (const std::string &format : current->formats()) {
            previous->offer(format);
            const auto it = current->payloads.find(format);
            if (it != current->payloads.end() && it->second)
                previous->payloads[format] = std::make_shared<const std::string>(*it->second);
        }
    }

    auto emoji = std::make_shared<clipboard::StoredSource>();
    emoji->offer("text/plain");
    emoji->offer(ClipboardMonitor::kEntryType);
    emoji->offer(ClipboardMonitor::kServicesType);
    emoji->payloads["text/plain"] = std::make_shared<const std::string>(glyph);
    emoji->payloads[ClipboardMonitor::kEntryType] = std::make_shared<const std::string>("emoji");
    emoji->payloads[ClipboardMonitor::kServicesType] = std::make_shared<const std::string>("1");
    if (!selection->setSource(emoji))
        return;

    m_shell->windowManager()->sendPaste();

    m_restoreTimer.stop();
    m_restoreTimer.onTimeout = [selection, emojiSource = std::weak_ptr<clipboard::DataSource>(emoji), previous] {
        const std::shared_ptr<clipboard::DataSource> current = emojiSource.lock();
        if (!current || selection->source() != current)
            return;
        selection->setSource(previous);
    };
    m_restoreTimer.start();
}

} // namespace cutefish::shell
