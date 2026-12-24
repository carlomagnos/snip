#include "core.h"

#include <algorithm>
#include <cmath>
#include <cwchar>

namespace snip {

namespace {

bool isModifierKey(UINT key) {
    return key == VK_SHIFT || key == VK_CONTROL || key == VK_MENU || key == VK_LWIN || key == VK_RWIN ||
           (key >= VK_LSHIFT && key <= VK_RMENU);
}

bool worksAlone(UINT key) {
    return (key >= VK_F1 && key <= VK_F24) || key == VK_SNAPSHOT || key == VK_PAUSE || key == VK_SCROLL;
}

std::wstring keyName(UINT key) {
    if (key >= VK_F1 && key <= VK_F24) return L"F" + std::to_wstring(key - VK_F1 + 1);
    if (key >= VK_NUMPAD0 && key <= VK_NUMPAD9) return L"Num " + std::to_wstring(key - VK_NUMPAD0);
    switch (key) {
    case VK_SNAPSHOT: return L"Print Screen";
    case VK_PAUSE: return L"Pause";
    case VK_SCROLL: return L"Scroll Lock";
    case VK_SPACE: return L"Space";
    case VK_RETURN: return L"Enter";
    case VK_TAB: return L"Tab";
    case VK_ESCAPE: return L"Esc";
    case VK_BACK: return L"Backspace";
    case VK_INSERT: return L"Insert";
    case VK_DELETE: return L"Delete";
    case VK_HOME: return L"Home";
    case VK_END: return L"End";
    case VK_PRIOR: return L"Page Up";
    case VK_NEXT: return L"Page Down";
    case VK_LEFT: return L"Left";
    case VK_RIGHT: return L"Right";
    case VK_UP: return L"Up";
    case VK_DOWN: return L"Down";
    case VK_MULTIPLY: return L"Num *";
    case VK_ADD: return L"Num +";
    case VK_SUBTRACT: return L"Num -";
    case VK_DECIMAL: return L"Num .";
    case VK_DIVIDE: return L"Num /";
    }
    const UINT character = MapVirtualKeyW(key, MAPVK_VK_TO_CHAR) & 0xFFFF;
    if (character > L' ') return std::wstring(1, static_cast<wchar_t>(character));
    return L"Key " + std::to_wstring(key);
}

}

RECT selectionFrom(POINT start, POINT end, SIZE screen) {
    const auto clampX = [&](LONG x) { return std::clamp(x, 0L, screen.cx - 1); };
    const auto clampY = [&](LONG y) { return std::clamp(y, 0L, screen.cy - 1); };
    const auto [left, right] = std::minmax({clampX(start.x), clampX(end.x)});
    const auto [top, bottom] = std::minmax({clampY(start.y), clampY(end.y)});
    return {left, top, right + 1, bottom + 1};
}

bool isAccidental(const RECT& selection) { return width(selection) <= 3 && height(selection) <= 3; }

POINT labelPosition(const RECT& selection, SIZE label, SIZE screen, int gap) {
    LONG x = std::max(0L, selection.right - label.cx);
    LONG y = selection.bottom + gap;
    if (y + label.cy > screen.cy) y = selection.top - gap - label.cy;
    if (y < 0) {
        x = std::max(0L, selection.right - gap - label.cx);
        y = selection.bottom - gap - label.cy;
    }
    return {x, y};
}

SIZE thumbnailSize(SIZE picture, SIZE limit) {
    const double scale = std::min({1.0, static_cast<double>(limit.cx) / picture.cx,
                                   static_cast<double>(limit.cy) / picture.cy});
    return {std::max(1L, std::lround(picture.cx * scale)), std::max(1L, std::lround(picture.cy * scale))};
}

std::wstring captureName(const SYSTEMTIME& t, int attempt) {
    wchar_t stamp[32];
    std::swprintf(stamp, std::size(stamp), L"%04d-%02d-%02d %02d-%02d-%02d", t.wYear, t.wMonth, t.wDay, t.wHour,
                  t.wMinute, t.wSecond);
    std::wstring name = stamp;
    if (attempt > 1) name += L" (" + std::to_wstring(attempt) + L")";
    return name + L".png";
}

HotkeyIssue checkHotkey(const Hotkey& hotkey) {
    if (!hotkey.key || isModifierKey(hotkey.key)) return HotkeyIssue::missingKey;
    if (hotkey.modifiers == MOD_ALT &&
        (hotkey.key == VK_F4 || hotkey.key == VK_TAB || hotkey.key == VK_ESCAPE || hotkey.key == VK_SPACE)) {
        return HotkeyIssue::reserved;
    }
    const bool barelyModified =
        hotkey.modifiers == 0 || hotkey.modifiers == MOD_SHIFT || hotkey.modifiers == MOD_CONTROL;
    if (barelyModified && !worksAlone(hotkey.key)) return HotkeyIssue::needsModifiers;
    return HotkeyIssue::none;
}

std::wstring hotkeyText(const Hotkey& hotkey) {
    std::wstring text;
    if (hotkey.modifiers & MOD_CONTROL) text += L"Ctrl+";
    if (hotkey.modifiers & MOD_SHIFT) text += L"Shift+";
    if (hotkey.modifiers & MOD_ALT) text += L"Alt+";
    if (hotkey.modifiers & MOD_WIN) text += L"Win+";
    if (hotkey.key && !isModifierKey(hotkey.key)) text += keyName(hotkey.key);
    return text;
}

}
