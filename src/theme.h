#pragma once

#include <windows.h>

namespace snip {

bool appsAreDark();
bool taskbarIsDark();

void followSystemThemeInMenus();

int dpiAt(POINT screenPoint);
HFONT uiFont(int dpi);

// The dark rounded label used for the selection size.
void drawPill(HDC dc, RECT area, HFONT font, const wchar_t* text, int dpi);

}
