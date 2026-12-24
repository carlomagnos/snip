#include "core.h"

#include <cstdio>

namespace {

int failures = 0;

void check(bool ok, const char* what) {
    if (ok) return;
    ++failures;
    std::printf("FAIL: %s\n", what);
}

bool same(const RECT& a, const RECT& b) { return EqualRect(&a, &b) != 0; }
bool same(POINT a, POINT b) { return a.x == b.x && a.y == b.y; }

constexpr SIZE screen{1920, 1080};

void selection() {
    using snip::selectionFrom;
    const RECT expected{100, 200, 301, 401};
    check(same(selectionFrom({100, 200}, {300, 400}, screen), expected), "drag down and right");
    check(same(selectionFrom({300, 400}, {100, 200}, screen), expected), "drag up and left");
    check(same(selectionFrom({300, 200}, {100, 400}, screen), expected), "drag down and left");
    check(same(selectionFrom({0, 0}, {1919, 1079}, screen), {0, 0, 1920, 1080}), "reaches every edge");
    check(same(selectionFrom({10, 10}, {-50, 5000}, screen), {0, 10, 11, 1080}), "stays on the screen");
}

void accidental() {
    check(snip::isAccidental({5, 5, 6, 6}), "a plain click is accidental");
    check(snip::isAccidental({5, 5, 8, 8}), "a shaky click is accidental");
    check(!snip::isAccidental({5, 5, 6, 60}), "a thin line is a real selection");
    check(!snip::isAccidental({5, 5, 25, 25}), "a small square is a real selection");
}

void label() {
    using snip::labelPosition;
    const SIZE size{80, 24};
    check(same(labelPosition({100, 100, 400, 300}, size, screen, 8), {320, 308}), "label goes under the selection");
    check(same(labelPosition({100, 100, 400, 1070}, size, screen, 8), {320, 68}), "label goes above when there is no room");
    check(same(labelPosition({0, 0, 1920, 1080}, size, screen, 8), {1832, 1048}), "label goes inside a full screen selection");
    check(same(labelPosition({0, 100, 20, 120}, size, screen, 8), {0, 128}), "label never leaves the left edge");
}

void thumbnail() {
    const auto fits = [](SIZE picture, SIZE expected) {
        const SIZE got = snip::thumbnailSize(picture, {280, 180});
        return got.cx == expected.cx && got.cy == expected.cy;
    };
    check(fits({1920, 1080}, {280, 158}), "a full screen is limited by its width");
    check(fits({200, 900}, {40, 180}), "a tall section is limited by its height");
    check(fits({100, 60}, {100, 60}), "a small section is not enlarged");
    check(fits({1920, 2}, {280, 1}), "a thin strip never disappears");
}

void names() {
    SYSTEMTIME t{};
    t.wYear = 2026; t.wMonth = 3; t.wDay = 7; t.wHour = 9; t.wMinute = 5; t.wSecond = 2;
    check(snip::captureName(t, 1) == L"2026-03-07 09-05-02.png", "name sorts by date");
    check(snip::captureName(t, 2) == L"2026-03-07 09-05-02 (2).png", "second capture in the same second");
}

void hotkeys() {
    using snip::checkHotkey;
    using snip::hotkeyText;
    using enum snip::HotkeyIssue;
    check(checkHotkey({}) == none, "default hotkey is valid");
    check(checkHotkey({MOD_CONTROL, 0}) == missingKey, "modifiers alone are not a hotkey");
    check(checkHotkey({MOD_CONTROL, VK_SHIFT}) == missingKey, "a modifier is not the key");
    check(checkHotkey({0, 'A'}) == needsModifiers, "a bare letter would break typing");
    check(checkHotkey({MOD_SHIFT, 'A'}) == needsModifiers, "Shift+letter would break typing");
    check(checkHotkey({MOD_CONTROL, 'C'}) == needsModifiers, "Ctrl+C would break copying");
    check(checkHotkey({MOD_ALT, 'Q'}) == none, "Alt+letter is valid");
    check(checkHotkey({MOD_WIN, 'Q'}) == none, "Win+letter is valid");
    check(checkHotkey({0, VK_SNAPSHOT}) == none, "Print Screen works alone");
    check(checkHotkey({0, VK_F9}) == none, "function keys work alone");
    check(checkHotkey({MOD_ALT, VK_F4}) == reserved, "Alt+F4 must keep closing windows");
    check(checkHotkey({MOD_ALT, VK_TAB}) == reserved, "Alt+Tab must keep switching windows");

    check(hotkeyText({}) == L"Ctrl+Shift+1", "default hotkey text");
    check(hotkeyText({MOD_WIN | MOD_ALT, VK_F9}) == L"Alt+Win+F9", "modifiers have a fixed order");
    check(hotkeyText({0, VK_SNAPSHOT}) == L"Print Screen", "Print Screen text");
    check(hotkeyText({MOD_CONTROL | MOD_ALT, VK_NUMPAD4}) == L"Ctrl+Alt+Num 4", "numpad text");
    check(hotkeyText({MOD_CONTROL | MOD_SHIFT, 0}) == L"Ctrl+Shift+", "text while still pressing");
}

}

int main() {
    selection();
    accidental();
    label();
    thumbnail();
    names();
    hotkeys();
    if (failures) {
        std::printf("%d failed\n", failures);
        return 1;
    }
    std::puts("all passed");
}
