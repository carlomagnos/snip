#include "settings.h"

#include <cstdio>
#include <string>

int main() {
    wchar_t temp[MAX_PATH];
    GetTempPathW(MAX_PATH, temp);
    const std::wstring root = std::wstring(temp) + L"snip-settings-tests-" + std::to_wstring(GetCurrentProcessId());
    const std::wstring chosen = root + L"\\Pictures\\Capturas";

    const bool ready = snip::folderIsReady(chosen);
    const DWORD attributes = GetFileAttributesW(chosen.c_str());
    const bool created = attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY);
    RemoveDirectoryW(chosen.c_str());
    RemoveDirectoryW((root + L"\\Pictures").c_str());
    RemoveDirectoryW(root.c_str());

    const bool missingDrive = !snip::folderIsReady(L"Q:\\snip-settings-tests\\Capturas");

    int failures = 0;
    if (!ready || !created) {
        ++failures;
        std::printf("FAIL: a chosen folder that was deleted is created again\n");
    }
    if (!missingDrive && GetDriveTypeW(L"Q:\\") == DRIVE_NO_ROOT_DIR) {
        ++failures;
        std::printf("FAIL: a folder on a missing drive is not ready\n");
    }
    if (!failures) std::printf("all passed\n");
    return failures;
}
