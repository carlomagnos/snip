#include "hotkey_dialog.h"

#include "resource.h"
#include "theme.h"

#include <commctrl.h>
#include <dwmapi.h>
#include <uxtheme.h>

namespace snip {

namespace {

constexpr COLORREF darkBackground = RGB(32, 32, 32);
constexpr COLORREF darkField = RGB(45, 45, 45);
constexpr COLORREF darkText = RGB(240, 240, 240);

struct Dialog {
    HWND owner;
    int id;
    Hotkey hotkey;
    bool dark = appsAreDark();
    HBRUSH background = CreateSolidBrush(darkBackground);
    HBRUSH field = CreateSolidBrush(darkField);

    Dialog(HWND hotkeyOwner, int hotkeyId, const Hotkey& current)
        : owner(hotkeyOwner), id(hotkeyId), hotkey(current) {}
    Dialog(const Dialog&) = delete;
    Dialog& operator=(const Dialog&) = delete;
    ~Dialog() {
        DeleteObject(background);
        DeleteObject(field);
    }
};

bool isDown(int key) { return GetKeyState(key) < 0; }

UINT heldModifiers() {
    UINT modifiers = 0;
    if (isDown(VK_CONTROL)) modifiers |= MOD_CONTROL;
    if (isDown(VK_SHIFT)) modifiers |= MOD_SHIFT;
    if (isDown(VK_MENU)) modifiers |= MOD_ALT;
    if (isDown(VK_LWIN) || isDown(VK_RWIN)) modifiers |= MOD_WIN;
    return modifiers;
}

const wchar_t* explain(HotkeyIssue issue) {
    switch (issue) {
    case HotkeyIssue::needsModifiers: return L"Add Alt, Win or Ctrl+Shift, so it doesn't override common shortcuts.";
    case HotkeyIssue::reserved: return L"Windows needs that combination. Try another one.";
    case HotkeyIssue::missingKey:
    case HotkeyIssue::none: break;
    }
    return L"";
}

void setStatus(HWND dialog, const wchar_t* text) {
    SetDlgItemTextW(dialog, IDC_STATUS, text);
    // Screen readers only read text that changes away from the focus when it is raised as an alert.
    if (*text) NotifyWinEvent(EVENT_SYSTEM_ALERT, GetDlgItem(dialog, IDC_STATUS), OBJID_CLIENT, CHILDID_SELF);
}

void show(HWND dialog, const Hotkey& hotkey) {
    const HotkeyIssue issue = checkHotkey(hotkey);
    SetDlgItemTextW(dialog, IDC_COMBINATION, hotkeyText(hotkey).c_str());
    setStatus(dialog, explain(issue));
    EnableWindow(GetDlgItem(dialog, IDOK), issue == HotkeyIssue::none);
}

// Tab, Enter and Esc keep moving around, accepting and closing the window.
bool movesDialog(WPARAM key) {
    const UINT modifiers = heldModifiers();
    if (key == VK_TAB) return !(modifiers & ~MOD_SHIFT);
    return (key == VK_RETURN || key == VK_ESCAPE) && !modifiers;
}

LRESULT CALLBACK fieldProc(HWND field, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR data) {
    auto& state = *reinterpret_cast<Dialog*>(data);
    switch (message) {
    case WM_GETDLGCODE:
        return movesDialog(wParam) ? 0 : DLGC_WANTALLKEYS;
    case WM_KEYUP:
        // Print Screen only ever reports its release.
        if (wParam != VK_SNAPSHOT) return 0;
        [[fallthrough]];
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        state.hotkey = {heldModifiers(), static_cast<UINT>(wParam)};
        show(GetParent(field), state.hotkey);
        return 0;
    case WM_SYSKEYUP:
    case WM_CHAR:
    case WM_SYSCHAR:
        return 0;
    case WM_SETFOCUS: {
        const LRESULT result = DefSubclassProc(field, message, wParam, lParam);
        HideCaret(field);
        return result;
    }
    }
    return DefSubclassProc(field, message, wParam, lParam);
}

void applyDarkTheme(HWND dialog) {
    const BOOL on = TRUE;
    DwmSetWindowAttribute(dialog, DWMWA_USE_IMMERSIVE_DARK_MODE, &on, sizeof(on));
    SetWindowTheme(GetDlgItem(dialog, IDC_COMBINATION), L"DarkMode_CFD", nullptr);
    SetWindowTheme(GetDlgItem(dialog, IDOK), L"DarkMode_Explorer", nullptr);
    SetWindowTheme(GetDlgItem(dialog, IDCANCEL), L"DarkMode_Explorer", nullptr);
}

INT_PTR CALLBACK dialogProc(HWND dialog, UINT message, WPARAM wParam, LPARAM lParam) {
    auto* state = reinterpret_cast<Dialog*>(GetWindowLongPtrW(dialog, DWLP_USER));
    switch (message) {
    case WM_INITDIALOG: {
        state = reinterpret_cast<Dialog*>(lParam);
        SetWindowLongPtrW(dialog, DWLP_USER, lParam);
        const HWND field = GetDlgItem(dialog, IDC_COMBINATION);
        SetWindowSubclass(field, fieldProc, 0, reinterpret_cast<DWORD_PTR>(state));
        if (state->dark) applyDarkTheme(dialog);
        show(dialog, state->hotkey);
        SetForegroundWindow(dialog);
        SetFocus(field);
        return FALSE;
    }
    case WM_CTLCOLORDLG:
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
        if (state && state->dark) {
            const bool isField = GetDlgCtrlID(reinterpret_cast<HWND>(lParam)) == IDC_COMBINATION;
            const HDC dc = reinterpret_cast<HDC>(wParam);
            SetTextColor(dc, darkText);
            SetBkColor(dc, isField ? darkField : darkBackground);
            return reinterpret_cast<INT_PTR>(isField ? state->field : state->background);
        }
        return FALSE;
    case WM_COMMAND:
        if (LOWORD(wParam) == IDCANCEL) {
            EndDialog(dialog, IDCANCEL);
        } else if (LOWORD(wParam) == IDOK && checkHotkey(state->hotkey) == HotkeyIssue::none) {
            if (RegisterHotKey(state->owner, state->id, state->hotkey.modifiers | MOD_NOREPEAT, state->hotkey.key)) {
                EndDialog(dialog, IDOK);
            } else {
                setStatus(dialog, L"Another program already uses that combination. Try another one.");
                SetFocus(GetDlgItem(dialog, IDC_COMBINATION));
            }
        }
        return TRUE;
    }
    return FALSE;
}

}

bool changeHotkey(HINSTANCE instance, HWND owner, int id, Hotkey& hotkey) {
    UnregisterHotKey(owner, id);
    Dialog state(owner, id, hotkey);
    const INT_PTR result = DialogBoxParamW(instance, MAKEINTRESOURCEW(IDD_HOTKEY), nullptr, dialogProc,
                                           reinterpret_cast<LPARAM>(&state));
    if (result != IDOK) return false;
    hotkey = state.hotkey;
    return true;
}

}
