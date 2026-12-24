#include "settings.h"

#include <shlobj.h>

namespace snip {

namespace {

constexpr wchar_t section[] = L"snip";
// Not just "snip": another program may have left "snip" turned off.
constexpr wchar_t runValue[] = L"snip screenshots";
constexpr wchar_t runKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
// Task Manager keeps its own on/off switch here; an odd first byte means the user turned the app off.
constexpr wchar_t approvedKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";

std::wstring knownFolder(REFKNOWNFOLDERID id) {
    PWSTR path = nullptr;
    std::wstring result;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &path))) result = path;
    CoTaskMemFree(path);
    return result;
}

std::wstring settingsFolder() { return knownFolder(FOLDERID_LocalAppData) + L"\\snip"; }
std::wstring settingsFile() { return settingsFolder() + L"\\snip.ini"; }
std::wstring defaultFolder() { return knownFolder(FOLDERID_Pictures) + L"\\snip"; }

bool isFolder(const std::wstring& path) {
    const DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY);
}

bool write(const wchar_t* key, const std::wstring& value) {
    CreateDirectoryW(settingsFolder().c_str(), nullptr);
    const std::wstring file = settingsFile();
    // The INI functions only keep accents when the file already starts with a UTF-16 mark.
    const HANDLE created =
        CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (created != INVALID_HANDLE_VALUE) {
        constexpr wchar_t mark = 0xFEFF;
        DWORD written = 0;
        WriteFile(created, &mark, sizeof(mark), &written, nullptr);
        CloseHandle(created);
    }
    return WritePrivateProfileStringW(section, key, value.c_str(), file.c_str()) != 0;
}

std::wstring startCommand() {
    wchar_t path[MAX_PATH];
    const DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (!length || length == MAX_PATH) return {};
    return L"\"" + std::wstring(path) + L"\"";
}

}

bool settingsExist() { return GetFileAttributesW(settingsFile().c_str()) != INVALID_FILE_ATTRIBUTES; }

Settings loadSettings() {
    const std::wstring file = settingsFile();
    Settings settings;
    wchar_t folder[1024];
    GetPrivateProfileStringW(section, L"folder", defaultFolder().c_str(), folder, static_cast<DWORD>(std::size(folder)),
                             file.c_str());
    settings.folder = folder;
    const Hotkey stored{
        GetPrivateProfileIntW(section, L"modifiers", settings.hotkey.modifiers, file.c_str()),
        GetPrivateProfileIntW(section, L"key", settings.hotkey.key, file.c_str()),
    };
    if (checkHotkey(stored) == HotkeyIssue::none) settings.hotkey = stored;
    settings.showPreviews = GetPrivateProfileIntW(section, L"preview", 0, file.c_str()) != 0;
    return settings;
}

bool saveHotkey(const Hotkey& hotkey) {
    return write(L"modifiers", std::to_wstring(hotkey.modifiers)) &&
           write(L"key", std::to_wstring(hotkey.key));
}

bool saveFolder(const std::wstring& folder) { return write(L"folder", folder); }

bool saveShowPreviews(bool enabled) { return write(L"preview", enabled ? L"1" : L"0"); }

bool folderIsReady(const std::wstring& folder) {
    if (!isFolder(folder)) SHCreateDirectoryExW(nullptr, folder.c_str(), nullptr);
    return isFolder(folder);
}

bool startsWithWindows() {
    wchar_t command[MAX_PATH + 2];
    DWORD size = sizeof(command);
    if (RegGetValueW(HKEY_CURRENT_USER, runKey, runValue, RRF_RT_REG_SZ, nullptr, command, &size) != ERROR_SUCCESS ||
        _wcsicmp(command, startCommand().c_str()) != 0) {
        return false;
    }
    BYTE approved[12]{};
    size = sizeof(approved);
    const LSTATUS status =
        RegGetValueW(HKEY_CURRENT_USER, approvedKey, runValue, RRF_RT_REG_BINARY, nullptr, approved, &size);
    return status != ERROR_SUCCESS || !(approved[0] & 1);
}

bool setStartWithWindows(bool enabled) {
    if (!enabled) {
        const LSTATUS status = RegDeleteKeyValueW(HKEY_CURRENT_USER, runKey, runValue);
        return status == ERROR_SUCCESS || status == ERROR_FILE_NOT_FOUND;
    }
    const std::wstring command = startCommand();
    if (command.empty()) return false;
    RegDeleteKeyValueW(HKEY_CURRENT_USER, approvedKey, runValue);
    return RegSetKeyValueW(HKEY_CURRENT_USER, runKey, runValue, REG_SZ, command.c_str(),
                           static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
}

}
