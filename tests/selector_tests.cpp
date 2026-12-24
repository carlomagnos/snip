// Drives the selector on a hidden desktop, so nothing shows on the real screen and no real input is used.
#include "canvas.h"
#include "selector.h"

#include <cstdio>
#include <fstream>
#include <string>
#include <thread>

namespace {

constexpr SIZE screen{1920, 1080};
constexpr uint32_t darkApp = 0x1E1E1E;
int failures = 0;

void check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failures;
}

HWND waitForSelector() {
    for (int i = 0; i < 300; ++i) {
        const HWND window = FindWindowW(L"snip.selector", nullptr);
        if (window && IsWindowVisible(window)) return window;
        Sleep(10);
    }
    return nullptr;
}

void readWindow(HWND window, const snip::Canvas& into) {
    HDC dc = GetDC(window);
    BitBlt(into.dc(), 0, 0, screen.cx, screen.cy, dc, 0, 0, SRCCOPY);
    ReleaseDC(window, dc);
    GdiFlush();
}

uint32_t pixel(const snip::Canvas& canvas, int x, int y) {
    return canvas.pixels()[y * screen.cx + x] & 0xFFFFFF;
}

void saveBmp(const snip::Canvas& canvas, const std::string& path) {
    BITMAPINFOHEADER info{sizeof(info), screen.cx, -screen.cy, 1, 32};
    const DWORD bytes = screen.cx * screen.cy * 4;
    BITMAPFILEHEADER file{0x4D42, static_cast<DWORD>(sizeof(file) + sizeof(info) + bytes), 0, 0, sizeof(file) + sizeof(info)};
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(&file), sizeof(file));
    out.write(reinterpret_cast<const char*>(&info), sizeof(info));
    out.write(reinterpret_cast<const char*>(canvas.pixels()), bytes);
}

void drag(HDESK desktop, const char* shots) {
    SetThreadDesktop(desktop);
    const HWND window = waitForSelector();
    check(window != nullptr, "the selector opens");
    if (!window) return;
    const snip::Canvas seen(screen);
    Sleep(100);
    readWindow(window, seen);
    const uint32_t before = pixel(seen, 300, 300);
    check(before == 0x0D0D0D, "the screen is dimmed to less than half before dragging");

    PostMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(200, 200));
    LARGE_INTEGER frequency, now, next;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&next);
    // Half a second of nonstop movement, denser than any real mouse, read while it is still moving.
    for (int i = 0; i <= 8000; ++i) {
        PostMessageW(window, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(200 + i / 8, 200 + i / 16));
        next.QuadPart += frequency.QuadPart / 16000;
        do QueryPerformanceCounter(&now);
        while (now.QuadPart < next.QuadPart);
        if (i == 6000) readWindow(window, seen);
    }
    check(pixel(seen, 220, 210) == darkApp, "the selection is visible while the mouse is still moving");
    for (int i = 0; i < 50; ++i) {
        Sleep(100);
        readWindow(window, seen);
        if (pixel(seen, 1200, 700) == darkApp) break;
    }
    if (shots) saveBmp(seen, std::string(shots) + "/selector.bmp");
    check(pixel(seen, 200, 200) == darkApp && pixel(seen, 1200, 700) == darkApp, "the whole selection shows the original pixels");
    check(pixel(seen, 199, 300) == 0xFFFFFF && pixel(seen, 198, 300) == 0xFFFFFF, "a white frame surrounds the selection");
    check(pixel(seen, 197, 300) == 0, "a black line separates the frame from light backgrounds");
    PostMessageW(window, WM_LBUTTONUP, 0, MAKELPARAM(1200, 700));
}

void pressEnter(HDESK desktop) {
    SetThreadDesktop(desktop);
    const HWND window = waitForSelector();
    if (!window) return;
    PostMessageW(window, WM_KEYDOWN, VK_RETURN, 0);
    Sleep(500);
    PostMessageW(window, WM_CLOSE, 0, 0);
}

}

int main(int argc, char** argv) {
    const HDESK desktop = CreateDesktopW(L"snip.tests", nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    if (!desktop || !SetThreadDesktop(desktop)) {
        std::printf("no hidden desktop: %lu\n", GetLastError());
        return 1;
    }
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    const snip::Canvas shot(screen);
    for (int i = 0; i < screen.cx * screen.cy; ++i) shot.pixels()[i] = darkApp;
    std::thread driver(drag, desktop, argc > 1 ? argv[1] : nullptr);
    const auto section = snip::selectSection(GetModuleHandleW(nullptr), shot, {0, 0});
    driver.join();
    const RECT expected{200, 200, 1201, 701};
    check(section && EqualRect(&*section, &expected), "the result is the dragged section");

    std::thread enter(pressEnter, desktop);
    const auto everything = snip::selectSection(GetModuleHandleW(nullptr), shot, {0, 0});
    enter.join();
    MONITORINFO monitor{sizeof(monitor)};
    POINT cursor{};
    GetCursorPos(&cursor);
    GetMonitorInfoW(MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST), &monitor);
    check(everything && EqualRect(&*everything, &monitor.rcMonitor), "Enter selects the whole monitor");
    std::printf("%d failed\n", failures);
    return failures ? 1 : 0;
}
