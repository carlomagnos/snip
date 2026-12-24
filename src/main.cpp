#include "core.h"
#include "hotkey_dialog.h"
#include "resource.h"
#include "settings.h"
#include "theme.h"
#include "worker.h"

#include <commctrl.h>
#include <imm.h>
#include <shellapi.h>
#include <strsafe.h>
#include <windowsx.h>

#include <string>

namespace {

constexpr wchar_t className[] = L"snip.tray";
constexpr int hotkeyId = 1;
constexpr UINT iconId = 1;
constexpr UINT_PTR captureTimer = 1;

constexpr UINT trayMessage = WM_APP + 1;
constexpr UINT captureProblemMessage = WM_APP + 2;
constexpr UINT alreadyRunningMessage = WM_APP + 3;

enum Command : UINT { capture = 1, openFolder, changeFolder, changeKey, showPreviews, startup, quit };

class Tray {
public:
    explicit Tray(HINSTANCE instance) : instance_(instance), hotkey_(snip::loadSettings().hotkey) {}

    bool start();

private:
    static LRESULT CALLBACK proc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT handle(UINT message, WPARAM wParam, LPARAM lParam);

    void captureSection();
    void captureSoon();
    void explain(snip::CaptureProblem result);
    void showMenu(POINT at);
    void run(UINT command);
    void openCaptures();
    void pickFolder();
    void pickHotkey();
    void togglePreviews();
    void toggleStartup();

    bool registerHotkey();
    void addIcon();
    void refreshIcon();
    void notify(const wchar_t* title, const std::wstring& text, DWORD kind);
    NOTIFYICONDATAW iconData(UINT flags) const;

    HINSTANCE instance_;
    HWND window_ = nullptr;
    HICON icon_ = nullptr;
    HANDLE picker_ = nullptr;
    UINT taskbarCreated_ = 0;
    snip::Hotkey hotkey_;
    bool hotkeyWorks_ = false;
    bool choosingKey_ = false;
};

bool Tray::start() {
    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc = proc;
    wc.hInstance = instance_;
    wc.lpszClassName = className;
    RegisterClassExW(&wc);
    taskbarCreated_ = RegisterWindowMessageW(L"TaskbarCreated");
    window_ = CreateWindowExW(WS_EX_TOOLWINDOW, className, L"snip", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, instance_,
                              this);
    if (!window_) return false;

    const bool firstRun = !snip::settingsExist();
    hotkeyWorks_ = registerHotkey();
    addIcon();
    if (firstRun) {
        snip::saveHotkey(hotkey_);
        snip::setStartWithWindows(true);
    }
    const std::wstring key = snip::hotkeyText(hotkey_);
    if (!hotkeyWorks_) {
        notify(L"The hotkey is taken",
               key + L" is used by another program. Right-click the icon and choose “Change hotkey”.",
               NIIF_WARNING);
    } else if (firstRun) {
        notify(L"snip is ready", L"Press " + key + L" and select an area.", NIIF_INFO);
    }
    return true;
}

bool Tray::registerHotkey() {
    return RegisterHotKey(window_, hotkeyId, hotkey_.modifiers | MOD_NOREPEAT, hotkey_.key) != 0;
}

NOTIFYICONDATAW Tray::iconData(UINT flags) const {
    NOTIFYICONDATAW data{sizeof(data)};
    data.hWnd = window_;
    data.uID = iconId;
    data.uFlags = flags;
    return data;
}

void Tray::addIcon() {
    NOTIFYICONDATAW data = iconData(NIF_MESSAGE);
    data.uCallbackMessage = trayMessage;
    if (!Shell_NotifyIconW(NIM_ADD, &data)) return;
    data.uVersion = NOTIFYICON_VERSION_4;
    Shell_NotifyIconW(NIM_SETVERSION, &data);
    refreshIcon();
}

void Tray::refreshIcon() {
    HICON next = nullptr;
    LoadIconMetric(instance_, MAKEINTRESOURCEW(snip::taskbarIsDark() ? IDI_TRAY_DARK : IDI_TRAY_LIGHT), LIM_SMALL, &next);

    NOTIFYICONDATAW data = iconData(NIF_ICON | NIF_TIP | NIF_SHOWTIP);
    data.hIcon = next;
    const std::wstring tip = hotkeyWorks_ ? L"snip: " + snip::hotkeyText(hotkey_) + L" to capture"
                                          : L"snip: the hotkey is taken, click to capture";
    StringCchCopyW(data.szTip, ARRAYSIZE(data.szTip), tip.c_str());
    Shell_NotifyIconW(NIM_MODIFY, &data);
    if (icon_) DestroyIcon(icon_);
    icon_ = next;
}

void Tray::notify(const wchar_t* title, const std::wstring& text, DWORD kind) {
    NOTIFYICONDATAW data = iconData(NIF_INFO);
    data.dwInfoFlags = kind | NIIF_NOSOUND | NIIF_RESPECT_QUIET_TIME;
    StringCchCopyW(data.szInfoTitle, ARRAYSIZE(data.szInfoTitle), title);
    StringCchCopyW(data.szInfo, ARRAYSIZE(data.szInfo), text.c_str());
    Shell_NotifyIconW(NIM_MODIFY, &data);
}

void Tray::captureSection() {
    if (choosingKey_) return;
    if (const HANDLE worker = snip::startWorker(snip::captureArgument)) {
        CloseHandle(worker);
    } else {
        explain(snip::CaptureProblem::screen);
    }
}

void Tray::explain(snip::CaptureProblem result) {
    const std::wstring folder = snip::loadSettings().folder;
    switch (result) {
    case snip::CaptureProblem::screen:
        notify(L"Couldn't capture", L"Windows didn't allow reading the screen right now.", NIIF_WARNING);
        break;
    case snip::CaptureProblem::notSaved:
        notify(L"Copied, but not saved", L"Couldn't write to " + folder, NIIF_WARNING);
        break;
    case snip::CaptureProblem::notCopied:
        notify(L"Saved, but not copied", L"Another program is using the clipboard.", NIIF_WARNING);
        break;
    case snip::CaptureProblem::lost:
        notify(L"The screenshot was lost", L"Couldn't copy it or save it to " + folder, NIIF_ERROR);
        break;
    }
}

// Gives the menu or the hidden icons panel time to leave the screen.
void Tray::captureSoon() {
    SetForegroundWindow(window_);
    SetTimer(window_, captureTimer, 250, nullptr);
}

void Tray::showMenu(POINT at) {
    if (choosingKey_) return;
    const HMENU menu = CreatePopupMenu();
    const std::wstring captureText =
        hotkeyWorks_ ? L"&Capture\t" + snip::hotkeyText(hotkey_) : std::wstring(L"&Capture");
    AppendMenuW(menu, MF_STRING, Command::capture, captureText.c_str());
    AppendMenuW(menu, MF_STRING, Command::openFolder, L"&Open folder");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, Command::changeFolder, L"Change &folder");
    AppendMenuW(menu, MF_STRING, Command::changeKey, L"Change &hotkey");
    AppendMenuW(menu, MF_STRING | (snip::loadSettings().showPreviews ? MF_CHECKED : 0), Command::showPreviews,
                L"Show &preview");
    AppendMenuW(menu, MF_STRING | (snip::startsWithWindows() ? MF_CHECKED : 0), Command::startup,
                L"&Start with Windows");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, Command::quit, L"&Exit");
    SetMenuDefaultItem(menu, Command::capture, FALSE);

    // Without this the menu stays open when the user clicks elsewhere.
    SetForegroundWindow(window_);
    const UINT side = GetSystemMetrics(SM_MENUDROPALIGNMENT) ? TPM_RIGHTALIGN : TPM_LEFTALIGN;
    const UINT command =
        TrackPopupMenuEx(menu, side | TPM_BOTTOMALIGN | TPM_RETURNCMD | TPM_RIGHTBUTTON, at.x, at.y, window_, nullptr);
    DestroyMenu(menu);
    run(command);
}

void Tray::run(UINT command) {
    switch (command) {
    case Command::capture: captureSoon(); break;
    case Command::openFolder: openCaptures(); break;
    case Command::changeFolder: pickFolder(); break;
    case Command::changeKey: pickHotkey(); break;
    case Command::showPreviews: togglePreviews(); break;
    case Command::startup: toggleStartup(); break;
    case Command::quit: DestroyWindow(window_); break;
    }
}

void Tray::openCaptures() {
    const std::wstring folder = snip::loadSettings().folder;
    if (!snip::folderIsReady(folder)) {
        notify(L"The folder is missing", L"Couldn't create " + folder + L". Choose another one in “Change folder”.",
               NIIF_WARNING);
        return;
    }
    wchar_t windows[MAX_PATH];
    GetWindowsDirectoryW(windows, MAX_PATH);
    const std::wstring explorer = std::wstring(windows) + L"\\explorer.exe";
    std::wstring line = L"explorer.exe \"" + folder + L"\"";
    STARTUPINFOW startupInfo{sizeof(startupInfo)};
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(explorer.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startupInfo,
                        &process)) {
        notify(L"Couldn't open the folder", folder, NIIF_WARNING);
        return;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
}

void Tray::pickFolder() {
    if (picker_) {
        if (WaitForSingleObject(picker_, 0) == WAIT_TIMEOUT) return;
        CloseHandle(picker_);
    }
    picker_ = snip::startWorker(snip::pickFolderArgument);
    if (!picker_) notify(L"Couldn't open the folder window", L"Try again in a moment.", NIIF_WARNING);
}

void Tray::pickHotkey() {
    choosingKey_ = true;
    if (snip::changeHotkey(instance_, window_, hotkeyId, hotkey_)) {
        hotkeyWorks_ = true;
        if (!snip::saveHotkey(hotkey_)) {
            notify(L"The hotkey wasn't saved", L"It works now, but the previous one returns after a restart.", NIIF_WARNING);
        }
    } else {
        hotkeyWorks_ = registerHotkey();
    }
    choosingKey_ = false;
    refreshIcon();
}

void Tray::togglePreviews() {
    if (!snip::saveShowPreviews(!snip::loadSettings().showPreviews)) {
        notify(L"Couldn't change the option", L"Windows didn't allow writing the settings.", NIIF_WARNING);
    }
}

void Tray::toggleStartup() {
    if (!snip::setStartWithWindows(!snip::startsWithWindows())) {
        notify(L"Couldn't change the startup option", L"Windows didn't allow changing the startup programs.", NIIF_WARNING);
    }
}

LRESULT Tray::handle(UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == taskbarCreated_) {
        addIcon();
        return 0;
    }
    switch (message) {
    case WM_HOTKEY:
        captureSection();
        return 0;
    case WM_TIMER:
        KillTimer(window_, captureTimer);
        captureSection();
        return 0;
    case trayMessage:
        switch (LOWORD(lParam)) {
        case NIN_SELECT:
        case NIN_KEYSELECT:
            if (!choosingKey_) captureSoon();
            break;
        case WM_CONTEXTMENU:
            showMenu({GET_X_LPARAM(wParam), GET_Y_LPARAM(wParam)});
            break;
        }
        return 0;
    case captureProblemMessage:
        explain(static_cast<snip::CaptureProblem>(wParam));
        return 0;
    case alreadyRunningMessage:
        notify(L"snip is already running", L"Look for its icon next to the clock.", NIIF_INFO);
        return 0;
    case WM_SETTINGCHANGE:
        if (lParam && wcscmp(reinterpret_cast<const wchar_t*>(lParam), L"ImmersiveColorSet") == 0) refreshIcon();
        return 0;
    case WM_DPICHANGED:
    case WM_DISPLAYCHANGE:
        refreshIcon();
        return 0;
    case WM_DESTROY: {
        NOTIFYICONDATAW data = iconData(0);
        Shell_NotifyIconW(NIM_DELETE, &data);
        if (icon_) DestroyIcon(icon_);
        if (picker_) CloseHandle(picker_);
        PostQuitMessage(0);
        return 0;
    }
    }
    return DefWindowProcW(window_, message, wParam, lParam);
}

LRESULT CALLBACK Tray::proc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_NCCREATE) {
        auto* tray = static_cast<Tray*>(reinterpret_cast<CREATESTRUCTW*>(lParam)->lpCreateParams);
        tray->window_ = window;
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(tray));
    }
    auto* tray = reinterpret_cast<Tray*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    return tray ? tray->handle(message, wParam, lParam) : DefWindowProcW(window, message, wParam, lParam);
}

}

int WINAPI wWinMain(_In_ HINSTANCE instance, _In_opt_ HINSTANCE, _In_ PWSTR commandLine, _In_ int) {
    snip::followSystemThemeInMenus();
    if (wcscmp(commandLine, snip::captureArgument) == 0) {
        return snip::runCapture(instance, FindWindowW(className, nullptr), captureProblemMessage);
    }
    if (wcscmp(commandLine, snip::pickFolderArgument) == 0) return snip::runFolderPicker();

    // Windows releases the mutex when the process ends.
    CreateMutexW(nullptr, FALSE, L"Local\\snip.single");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (const HWND running = FindWindowW(className, nullptr)) PostMessageW(running, alreadyRunningMessage, 0, 0);
        return 0;
    }

    // Nothing here takes written text, and the input services would add about 3 MB.
    ImmDisableIME(static_cast<DWORD>(-1));

    Tray tray(instance);
    if (!tray.start()) return 1;

    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return static_cast<int>(message.wParam);
}
