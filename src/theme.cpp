#include "theme.h"

#include <shellscalingapi.h>

namespace snip {

namespace {

bool isDark(const wchar_t* value) {
    DWORD light = 1;
    DWORD size = sizeof(light);
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", value,
                 RRF_RT_REG_DWORD, nullptr, &light, &size);
    return light == 0;
}

}

bool appsAreDark() { return isDark(L"AppsUseLightTheme"); }
bool taskbarIsDark() { return isDark(L"SystemUsesLightTheme"); }

void followSystemThemeInMenus() {
    // Windows has no documented call for dark context menus. Without this export they stay light.
    constexpr WORD setPreferredAppMode = 135;
    constexpr int allowDark = 1;
    const HMODULE uxtheme = LoadLibraryExW(L"uxtheme.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!uxtheme) return;
    using SetMode = int(WINAPI*)(int);
    if (const auto set = reinterpret_cast<SetMode>(GetProcAddress(uxtheme, MAKEINTRESOURCEA(setPreferredAppMode)))) {
        set(allowDark);
    }
}

int dpiAt(POINT screenPoint) {
    UINT x = 96;
    UINT y = 96;
    GetDpiForMonitor(MonitorFromPoint(screenPoint, MONITOR_DEFAULTTONEAREST), MDT_EFFECTIVE_DPI, &x, &y);
    return static_cast<int>(x);
}

HFONT uiFont(int dpi) {
    return CreateFontW(-MulDiv(9, dpi, 72), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
}

void drawPill(HDC dc, RECT area, HFONT font, const wchar_t* text, int dpi) {
    const int radius = MulDiv(8, dpi, 96);
    const HGDIOBJ brush = SelectObject(dc, GetStockObject(DC_BRUSH));
    const HGDIOBJ pen = SelectObject(dc, GetStockObject(DC_PEN));
    const HGDIOBJ previousFont = SelectObject(dc, font);
    SetDCBrushColor(dc, RGB(32, 32, 32));
    SetDCPenColor(dc, RGB(84, 84, 84));
    RoundRect(dc, area.left, area.top, area.right, area.bottom, radius, radius);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));
    DrawTextW(dc, text, -1, &area, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(dc, previousFont);
    SelectObject(dc, pen);
    SelectObject(dc, brush);
}

}
