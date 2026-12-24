#include "settings.h"
#include "worker.h"

#include <shobjidl.h>
#include <wrl/client.h>

namespace snip {

namespace {

using Microsoft::WRL::ComPtr;

bool canWriteIn(const std::wstring& folder) {
    const std::wstring probe = folder + L"\\snip-" + std::to_wstring(GetCurrentProcessId()) + L".tmp";
    const HANDLE file = CreateFileW(probe.c_str(), GENERIC_WRITE | DELETE, 0, nullptr, CREATE_NEW,
                                    FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    CloseHandle(file);
    return true;
}

std::wstring askForFolder(const std::wstring& current) {
    ComPtr<IFileOpenDialog> dialog;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog)))) return {};
    FILEOPENDIALOGOPTIONS options{};
    dialog->GetOptions(&options);
    dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
    dialog->SetTitle(L"snip: choose where to save screenshots");
    dialog->SetOkButtonLabel(L"Save here");
    ComPtr<IShellItem> start;
    if (SUCCEEDED(SHCreateItemFromParsingName(current.c_str(), nullptr, IID_PPV_ARGS(&start)))) {
        dialog->SetFolder(start.Get());
    }
    if (FAILED(dialog->Show(nullptr))) return {};
    ComPtr<IShellItem> chosen;
    PWSTR path = nullptr;
    if (FAILED(dialog->GetResult(&chosen)) || FAILED(chosen->GetDisplayName(SIGDN_FILESYSPATH, &path))) return {};
    std::wstring folder = path;
    CoTaskMemFree(path);
    return folder;
}

void warn(const wchar_t* text) { MessageBoxW(nullptr, text, L"snip", MB_ICONWARNING | MB_SETFOREGROUND); }

}

int runFolderPicker() {
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE))) return 1;
    std::wstring current = loadSettings().folder;
    folderIsReady(current);
    for (;;) {
        current = askForFolder(current);
        if (current.empty()) break;
        if (!canWriteIn(current)) {
            warn(L"Windows doesn't allow saving files in that folder. Choose another one.");
            continue;
        }
        if (!saveFolder(current)) warn(L"Couldn't save the change. Screenshots still go to the previous folder.");
        break;
    }
    CoUninitialize();
    return 0;
}

}
