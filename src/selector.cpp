#include "selector.h"

#include "core.h"
#include "theme.h"

#include <dwmapi.h>
#include <windowsx.h>

#include <string>

namespace snip {

namespace {

constexpr wchar_t className[] = L"snip.selector";
constexpr int frameWidth = 3;
constexpr uint32_t dimmedSixteenths = 7;
constexpr ULONGLONG repaintEvery = 8;

struct Selector {
    const Canvas& shot;
    Canvas dimmed;
    Canvas frame;
    POINT origin;
    HFONT font = nullptr;
    int dpi = 96;
    bool dragging = false;
    bool done = false;
    POINT start{};
    RECT selection{};
    ULONGLONG lastPaint = 0;
    std::optional<RECT> result;

    Selector(const Canvas& source, POINT screenOrigin)
        : shot(source), dimmed(source.size()), frame(source.size()), origin(screenOrigin) {}
    ~Selector() {
        if (font) DeleteObject(font);
    }
};

void dim(const Canvas& from, const Canvas& to) {
    const size_t count = static_cast<size_t>(from.size().cx) * from.size().cy;
    for (size_t i = 0; i < count; ++i) {
        const uint32_t pixel = from.pixels()[i];
        const uint32_t redBlue = ((pixel & 0xFF00FF) * dimmedSixteenths >> 4) & 0xFF00FF;
        const uint32_t green = ((pixel & 0x00FF00) * dimmedSixteenths >> 4) & 0x00FF00;
        to.pixels()[i] = redBlue | green;
    }
}

void useFontFor(Selector& s, POINT at) {
    const int dpi = dpiAt({at.x + s.origin.x, at.y + s.origin.y});
    if (s.font && dpi == s.dpi) return;
    if (s.font) DeleteObject(s.font);
    s.dpi = dpi;
    s.font = uiFont(dpi);
}

RECT labelRect(const Selector& s, std::wstring& text) {
    text = std::to_wstring(width(s.selection)) + L" × " + std::to_wstring(height(s.selection));
    const HGDIOBJ previous = SelectObject(s.frame.dc(), s.font);
    SIZE size{};
    GetTextExtentPoint32W(s.frame.dc(), text.c_str(), static_cast<int>(text.size()), &size);
    SelectObject(s.frame.dc(), previous);
    size.cx += MulDiv(16, s.dpi, 96);
    size.cy += MulDiv(8, s.dpi, 96);
    const POINT at = labelPosition(s.selection, size, s.shot.size(), MulDiv(8, s.dpi, 96));
    return {at.x, at.y, at.x + size.cx, at.y + size.cy};
}

RECT touchedArea(const Selector& s) {
    if (!s.dragging) return {};
    std::wstring text;
    const RECT label = labelRect(s, text);
    RECT area = s.selection;
    InflateRect(&area, frameWidth, frameWidth);
    UnionRect(&area, &area, &label);
    return area;
}

void paint(HWND window, Selector& s) {
    PAINTSTRUCT ps;
    HDC target = BeginPaint(window, &ps);
    const RECT& area = ps.rcPaint;
    HDC dc = s.frame.dc();
    const HRGN clip = CreateRectRgnIndirect(&area);
    SelectClipRgn(dc, clip);
    DeleteObject(clip);

    BitBlt(dc, area.left, area.top, width(area), height(area), s.dimmed.dc(), area.left, area.top, SRCCOPY);
    if (s.dragging) {
        const RECT& r = s.selection;
        BitBlt(dc, r.left, r.top, width(r), height(r), s.shot.dc(), r.left, r.top, SRCCOPY);
        RECT border = r;
        for (const int color : {WHITE_BRUSH, WHITE_BRUSH, BLACK_BRUSH}) {
            InflateRect(&border, 1, 1);
            FrameRect(dc, &border, static_cast<HBRUSH>(GetStockObject(color)));
        }

        std::wstring text;
        RECT label = labelRect(s, text);
        drawPill(dc, label, s.font, text.c_str(), s.dpi);
    }
    BitBlt(target, area.left, area.top, width(area), height(area), dc, area.left, area.top, SRCCOPY);
    EndPaint(window, &ps);
    s.lastPaint = GetTickCount64();
}

void finish(HWND window, Selector& s, std::optional<RECT> result) {
    if (s.done) return;
    s.done = true;
    s.result = result;
    if (GetCapture() == window) ReleaseCapture();
}

RECT monitorUnderCursor(const Selector& s) {
    POINT cursor{};
    GetCursorPos(&cursor);
    MONITORINFO monitor{sizeof(monitor)};
    GetMonitorInfoW(MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST), &monitor);
    OffsetRect(&monitor.rcMonitor, -s.origin.x, -s.origin.y);
    return monitor.rcMonitor;
}

void moveTo(HWND window, Selector& s, POINT at) {
    const RECT before = touchedArea(s);
    s.selection = selectionFrom(s.start, at, s.shot.size());
    s.dragging = true;
    const RECT after = touchedArea(s);
    InvalidateRect(window, &before, FALSE);
    InvalidateRect(window, &after, FALSE);
    // Windows only paints once no input is waiting, so a moving mouse could hide the selection until it stopped.
    if (GetTickCount64() - s.lastPaint >= repaintEvery) UpdateWindow(window);
}

LRESULT CALLBACK selectorProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_NCCREATE) {
        SetWindowLongPtrW(window, GWLP_USERDATA,
                          reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lParam)->lpCreateParams));
        return DefWindowProcW(window, message, wParam, lParam);
    }
    auto* s = reinterpret_cast<Selector*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (!s) return DefWindowProcW(window, message, wParam, lParam);
    const POINT at{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};

    switch (message) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        paint(window, *s);
        return 0;
    case WM_LBUTTONDOWN:
        useFontFor(*s, at);
        s->start = at;
        SetCapture(window);
        moveTo(window, *s, at);
        return 0;
    case WM_MOUSEMOVE:
        if (s->dragging) moveTo(window, *s, at);
        return 0;
    case WM_LBUTTONUP:
        if (!s->dragging) return 0;
        moveTo(window, *s, at);
        if (isAccidental(s->selection)) {
            const RECT area = touchedArea(*s);
            s->dragging = false;
            ReleaseCapture();
            InvalidateRect(window, &area, FALSE);
            return 0;
        }
        finish(window, *s, s->selection);
        return 0;
    case WM_RBUTTONDOWN:
    case WM_DISPLAYCHANGE:
    case WM_CLOSE:
        finish(window, *s, std::nullopt);
        return 0;
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) finish(window, *s, std::nullopt);
        if (wParam == VK_RETURN) finish(window, *s, monitorUnderCursor(*s));
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(wParam) == WA_INACTIVE) finish(window, *s, std::nullopt);
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

}

std::optional<RECT> selectSection(HINSTANCE instance, const Canvas& shot, POINT origin) {
    Selector selector(shot, origin);
    if (!selector.dimmed || !selector.frame) return std::nullopt;
    dim(shot, selector.dimmed);

    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc = selectorProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_CROSS);
    wc.lpszClassName = className;
    RegisterClassExW(&wc);

    const HWND previous = GetForegroundWindow();
    const HWND window =
        CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, className, L"snip: select an area", WS_POPUP, origin.x,
                        origin.y, shot.size().cx, shot.size().cy, nullptr, nullptr, instance, &selector);
    if (!window) return std::nullopt;
    const BOOL noTransitions = TRUE;
    DwmSetWindowAttribute(window, DWMWA_TRANSITIONS_FORCEDISABLED, &noTransitions, sizeof(noTransitions));
    ShowWindow(window, SW_SHOW);
    SetForegroundWindow(window);
    UpdateWindow(window);

    MSG message;
    while (!selector.done) {
        const BOOL got = GetMessageW(&message, nullptr, 0, 0);
        if (got <= 0) {
            if (got == 0) PostQuitMessage(static_cast<int>(message.wParam));
            selector.result.reset();
            break;
        }
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    const bool wasInFront = GetForegroundWindow() == window;
    selector.done = true;
    DestroyWindow(window);
    if (wasInFront && previous) SetForegroundWindow(previous);
    return selector.result;
}

}
