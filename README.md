<img src="res/app.ico" width="96" alt="">

# snip

A tiny screenshot tool for Windows. It lives in the tray: press **Ctrl+Shift+1**, drag a rectangle, and the picture is copied and saved as PNG.

- Enter captures the whole screen (with several monitors, the one under the mouse).
- Esc or right click cancels.
- Right-click the icon to open or change the folder, change the hotkey, show a small preview of each screenshot (off by default; click it to open the picture), start with Windows, or exit.
- Screenshots go to `Pictures\snip`. Settings are in `%LOCALAPPDATA%\snip\snip.ini`.

## Build and install

You need Visual Studio 2026 with C++ and CMake. This script builds snip, runs the tests, installs it in `%LOCALAPPDATA%\Programs\snip` and opens it:

```powershell
./tools/install.ps1
```

The first run turns on "Start with Windows". You can turn it off in the menu.

## How it stays small

The snip in the tray only handles the hotkey, the icon and the menu. Reading the screen, writing the PNG or opening the folder window makes Windows load many megabytes that stay until the program ends, so each of those jobs runs in a second snip (`src/worker.h`) that closes when it is done.

At rest it uses about 1 MB of its own, which is what Task Manager shows, and 10 to 15 MB counting the parts of Windows it shares with other programs.

## Tests

- `build/Release/core_tests.exe`: selection, file names, preview size and hotkey rules.
- `build/Release/settings_tests.exe`: a deleted save folder is created again.
- `build/Release/selector_tests.exe`: drags on a hidden desktop and checks that the selection is visible while the mouse moves.
- `pwsh -STA -File tests/e2e.ps1`: drives the installed snip with the real hotkey and mouse, compares every pixel and measures memory. It takes over the mouse for about a minute, so it refuses to start over a full-screen program or while someone is using the computer.

`tools/make-icons.ps1` draws the icons.
