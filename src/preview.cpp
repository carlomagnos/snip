#include "preview.h"

#include "core.h"
#include "theme.h"

#include <dwmapi.h>
#include <shellapi.h>

#include <algorithm>

namespace snip {

namespace {

constexpr wchar_t className[] = L"snip.preview";
constexpr UINT_PTR timer = 1;
constexpr UINT visibleMs = 1250;
constexpr UINT fadeStepMs = 15;
constexpr int fadeSteps = 16;
constexpr int frameWidth = 3;

struct Preview {
    Canvas image;
    std::wstring file;
    int step = 0;
};

// The section may be too thin to see or click, so it sits in the middle of a small dark card.
void draw(const Preview& preview, const Canvas& shot, const RECT& section, SIZE picture) {
    const HDC dc = preview.image.dc();
    RECT edge{0, 0, preview.image.size().cx, preview.image.size().cy};
    SetDCBrushColor(dc, RGB(32, 32, 32));
    FillRect(dc, &edge, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    SetStretchBltMode(dc, HALFTONE);
    SetBrushOrgEx(dc, 0, 0, nullptr);
    StretchBlt(dc, (edge.right - picture.cx) / 2, (edge.bottom - picture.cy) / 2, picture.cx, picture.cy, shot.dc(),
               section.left, section.top, width(section), height(section), SRCCOPY);
    for (const int color : {BLACK_BRUSH, WHITE_BRUSH, WHITE_BRUSH}) {
        FrameRect(dc, &edge, static_cast<HBRUSH>(GetStockObject(color)));
        InflateRect(&edge, -1, -1);
    }
}

void openFile(const std::wstring& file) {
    SHELLEXECUTEINFOW open{sizeof(open)};
    // This process ends right after, so Windows has to finish opening the file first.
    open.fMask = SEE_MASK_NOASYNC;
    open.lpFile = file.c_str();
    open.nShow = SW_SHOWNORMAL;
    ShellExecuteExW(&open);
}

bool underCursor(HWND window) {
    POINT cursor{};
    RECT area{};
    return GetCursorPos(&cursor) && GetWindowRect(window, &area) && PtInRect(&area, cursor);
}

LRESULT CALLBACK previewProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_NCCREATE) {
        SetWindowLongPtrW(window, GWLP_USERDATA,
                          reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lParam)->lpCreateParams));
        return DefWindowProcW(window, message, wParam, lParam);
    }
    auto* preview = reinterpret_cast<Preview*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (!preview) return DefWindowProcW(window, message, wParam, lParam);

    switch (message) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        const HDC dc = BeginPaint(window, &ps);
        BitBlt(dc, 0, 0, preview->image.size().cx, preview->image.size().cy, preview->image.dc(), 0, 0, SRCCOPY);
        EndPaint(window, &ps);
        return 0;
    }
    case WM_TIMER:
        if (underCursor(window)) {
            preview->step = 0;
            SetLayeredWindowAttributes(window, 0, 255, LWA_ALPHA);
            SetTimer(window, timer, visibleMs, nullptr);
        } else if (++preview->step > fadeSteps) {
            DestroyWindow(window);
        } else {
            SetLayeredWindowAttributes(window, 0, static_cast<BYTE>(255 - 255 * preview->step / fadeSteps), LWA_ALPHA);
            SetTimer(window, timer, fadeStepMs, nullptr);
        }
        return 0;
    case WM_LBUTTONUP:
        ShowWindow(window, SW_HIDE);
        openFile(preview->file);
        DestroyWindow(window);
        return 0;
    case WM_RBUTTONUP:
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

}

void closePreview() {
    const HWND previous = FindWindowW(className, nullptr);
    if (!previous) return;
    SendMessageTimeoutW(previous, WM_CLOSE, 0, 0, SMTO_ABORTIFHUNG, 500, nullptr);
    DwmFlush();
}

void showPreview(HINSTANCE instance, const Canvas& shot, POINT origin, const RECT& section, const std::wstring& file) {
    const POINT center{origin.x + (section.left + section.right) / 2, origin.y + (section.top + section.bottom) / 2};
    MONITORINFO monitor{sizeof(monitor)};
    GetMonitorInfoW(MonitorFromPoint(center, MONITOR_DEFAULTTONEAREST), &monitor);
    const int dpi = dpiAt(center);
    const auto scaled = [dpi](int value) { return MulDiv(value, dpi, 96); };

    const SIZE picture = thumbnailSize({width(section), height(section)}, {scaled(280), scaled(180)});
    const SIZE card{std::max<LONG>(picture.cx, scaled(64)) + 2 * frameWidth, std::max<LONG>(picture.cy, scaled(40)) + 2 * frameWidth};
    Preview preview{Canvas(card), file};
    if (!preview.image) return;
    draw(preview, shot, section, picture);

    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc = previewProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_HAND);
    wc.lpszClassName = className;
    RegisterClassExW(&wc);
    const HWND window = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED, className,
                                        L"snip: open the screenshot", WS_POPUP, monitor.rcWork.right - card.cx - scaled(16),
                                        monitor.rcWork.bottom - card.cy - scaled(16), card.cx, card.cy, nullptr, nullptr,
                                        instance, &preview);
    if (!window) return;
    SetLayeredWindowAttributes(window, 0, 255, LWA_ALPHA);
    ShowWindow(window, SW_SHOWNOACTIVATE);
    SetTimer(window, timer, visibleMs, nullptr);

    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0) DispatchMessageW(&message);
}

}
