#pragma once

#include "core.h"

#include <string>

namespace snip {

struct Settings {
    std::wstring folder;
    Hotkey hotkey;
    bool showPreviews = false;
};

bool settingsExist();
Settings loadSettings();
bool saveHotkey(const Hotkey& hotkey);
bool saveFolder(const std::wstring& folder);
bool saveShowPreviews(bool enabled);

// Creates the folder again if it was deleted. False when that is impossible, for example on a missing drive.
bool folderIsReady(const std::wstring& folder);

bool startsWithWindows();
bool setStartWithWindows(bool enabled);

}
