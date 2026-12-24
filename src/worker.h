#pragma once

#include <windows.h>

namespace snip {

// Reading the screen, writing a PNG or opening the folder window makes Windows load many megabytes
// that stay until the process ends. Each job runs in a second, short-lived snip so the tray one stays small.
inline constexpr wchar_t captureArgument[] = L"--capture";
inline constexpr wchar_t pickFolderArgument[] = L"--pick-folder";

HANDLE startWorker(const wchar_t* argument);

enum class CaptureProblem { screen, notSaved, notCopied, lost };

// Posts a CaptureProblem to the tray as wParam when something goes wrong.
int runCapture(HINSTANCE instance, HWND tray, UINT problemMessage);
int runFolderPicker();

}
