#pragma once

#include "core.h"

namespace snip {

// Lets the user press a new combination. When it returns true, the new one is registered on owner under id.
// When it returns false no hotkey is registered and the caller has to bring the old one back.
bool changeHotkey(HINSTANCE instance, HWND owner, int id, Hotkey& hotkey);

}
