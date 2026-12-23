// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_SHELL_EMOJI_EMOJI_PICKER_H_
#define CUTEFISH_SHELL_EMOJI_EMOJI_PICKER_H_

#include <memory>
#include <string>
#include <vector>

#include "base/geometry.h"
#include "base/signal.h"
#include "base/thread_pool.h"
#include "base/timer.h"
#include "shell/emoji/emoji_model.h"
#include "shell/shell.h"

namespace cutefish::base::dbus {
class Object;
}

namespace cutefish::shell {

class EmojiPickerView;
class ShellWindow;

// A Picker window: the application in front stays active. Losing the keyboard
// while shown closes it.
class EmojiPicker : public Component
{
public:
    // Empty paths use the installed data and the user's cache.
    explicit EmojiPicker(Shell *shell, std::string dataPath = {}, std::string statePath = {});
    ~EmojiPicker() override;

    bool isLoaded() const { return m_loaded; }
    bool isOpen() const;
    void open();
    void close();
    void toggle();
    bool registerService();

    ShellWindow *window() const { return m_window.get(); }
    EmojiPickerView *view() const { return m_view; }
    EmojiModel &model() { return m_model; }
    const EmojiModel &model() const { return m_model; }
    base::Rect geometry() const;

private:
    void startLoad();
    void place();
    void applyGlass();
    void saveState();
    void commit(const std::string &glyph, bool keepOpen);
    void pasteFallback(const std::string &glyph);

    Shell *m_shell;
    std::string m_dataPath;
    std::string m_statePath;
    EmojiModel m_model;
    std::unique_ptr<ShellWindow> m_window;
    EmojiPickerView *m_view = nullptr;
    bool m_loaded = false;
    // The keyboard arrives after the window maps; only losing it counts.
    bool m_hadKeyboard = false;
    int m_glassDark = -1;
    base::Job m_loadJob;
    base::Timer m_restoreTimer;
    std::unique_ptr<base::dbus::Object> m_object;
    std::vector<base::Subscription> m_subscriptions;
};

} // namespace cutefish::shell

#endif // CUTEFISH_SHELL_EMOJI_EMOJI_PICKER_H_
