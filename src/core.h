#pragma once

#include <windows.h>

#include <string>

namespace snip {

inline int width(const RECT& r) { return r.right - r.left; }
inline int height(const RECT& r) { return r.bottom - r.top; }

// Both corners are included, so a drag can reach the last row and column of the screen.
RECT selectionFrom(POINT start, POINT end, SIZE screen);

// A click with a bit of hand shake, not a section someone meant to capture.
bool isAccidental(const RECT& selection);

// Top-left corner for the size label: under the selection, above it, or inside when neither fits.
POINT labelPosition(const RECT& selection, SIZE label, SIZE screen, int gap);

// The picture scaled down to fit the limit, with the same shape. Never larger than the original.
SIZE thumbnailSize(SIZE picture, SIZE limit);

// attempt 1 is the plain name; later attempts add a number so nothing is ever overwritten.
std::wstring captureName(const SYSTEMTIME& time, int attempt);

struct Hotkey {
    UINT modifiers = MOD_CONTROL | MOD_SHIFT;
    UINT key = '1';
    bool operator==(const Hotkey&) const = default;
};

enum class HotkeyIssue { none, missingKey, needsModifiers, reserved };

HotkeyIssue checkHotkey(const Hotkey& hotkey);
std::wstring hotkeyText(const Hotkey& hotkey);

}
