#include "output.h"

#include "core.h"

#include <shlwapi.h>
#include <wincodec.h>
#include <wrl/client.h>

namespace snip {

namespace {

using Microsoft::WRL::ComPtr;

HRESULT encode(IStream* stream, const Picture& picture) {
    ComPtr<IWICImagingFactory> factory;
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory));
    if (FAILED(hr)) return hr;
    ComPtr<IWICBitmapEncoder> encoder;
    if (FAILED(hr = factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder))) return hr;
    if (FAILED(hr = encoder->Initialize(stream, WICBitmapEncoderNoCache))) return hr;
    ComPtr<IWICBitmapFrameEncode> frame;
    if (FAILED(hr = encoder->CreateNewFrame(&frame, nullptr))) return hr;
    if (FAILED(hr = frame->Initialize(nullptr))) return hr;
    if (FAILED(hr = frame->SetSize(picture.width, picture.height))) return hr;
    WICPixelFormatGUID format = GUID_WICPixelFormat24bppBGR;
    if (FAILED(hr = frame->SetPixelFormat(&format))) return hr;
    if (format != GUID_WICPixelFormat24bppBGR) return WINCODEC_ERR_UNSUPPORTEDPIXELFORMAT;
    for (int row = picture.height - 1; row >= 0; --row) {
        BYTE* pixels = const_cast<BYTE*>(picture.pixels.data()) + static_cast<size_t>(row) * picture.stride;
        if (FAILED(hr = frame->WritePixels(1, picture.stride, picture.stride, pixels))) return hr;
    }
    if (FAILED(hr = frame->Commit())) return hr;
    if (FAILED(hr = encoder->Commit())) return hr;
    return stream->Commit(STGC_DEFAULT);
}

}

Picture cutOut(const Canvas& shot, const RECT& section) {
    Picture picture;
    picture.width = width(section);
    picture.height = height(section);
    picture.stride = (picture.width * 3 + 3) & ~3;
    picture.pixels.resize(static_cast<size_t>(picture.stride) * picture.height);
    for (int y = 0; y < picture.height; ++y) {
        const uint32_t* from =
            shot.pixels() + static_cast<size_t>(section.top + y) * shot.size().cx + section.left;
        BYTE* to = picture.pixels.data() + static_cast<size_t>(picture.height - 1 - y) * picture.stride;
        for (int x = 0; x < picture.width; ++x, to += 3) {
            to[0] = static_cast<BYTE>(from[x]);
            to[1] = static_cast<BYTE>(from[x] >> 8);
            to[2] = static_cast<BYTE>(from[x] >> 16);
        }
    }
    return picture;
}

bool copyToClipboard(const Picture& picture) {
    BITMAPINFOHEADER header{sizeof(header)};
    header.biWidth = picture.width;
    header.biHeight = picture.height;
    header.biPlanes = 1;
    header.biBitCount = 24;
    header.biSizeImage = static_cast<DWORD>(picture.pixels.size());

    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, sizeof(header) + picture.pixels.size());
    if (!memory) return false;
    auto* bytes = static_cast<BYTE*>(GlobalLock(memory));
    if (!bytes) {
        GlobalFree(memory);
        return false;
    }
    CopyMemory(bytes, &header, sizeof(header));
    CopyMemory(bytes + sizeof(header), picture.pixels.data(), picture.pixels.size());
    GlobalUnlock(memory);

    // Windows only accepts data from a process that owns a window.
    const HWND owner =
        CreateWindowExW(0, L"STATIC", nullptr, 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, nullptr, nullptr);
    // Another program can hold the clipboard for a moment.
    bool opened = false;
    for (int attempt = 0; owner && attempt < 10 && !opened; ++attempt) {
        if (attempt) Sleep(20);
        opened = OpenClipboard(owner) != 0;
    }
    bool copied = false;
    if (opened) {
        copied = EmptyClipboard() && SetClipboardData(CF_DIB, memory);
        CloseClipboard();
    }
    if (owner) DestroyWindow(owner);
    if (!copied) GlobalFree(memory);
    return copied;
}

std::optional<std::wstring> savePng(const std::wstring& folder, const Picture& picture) {
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return std::nullopt;
    SYSTEMTIME now;
    GetLocalTime(&now);
    std::wstring path;
    HRESULT hr = E_FAIL;
    {
        ComPtr<IStream> stream;
        for (int attempt = 1; attempt < 1000; ++attempt) {
            path = folder + L"\\" + captureName(now, attempt);
            hr = SHCreateStreamOnFileEx(path.c_str(), STGM_WRITE | STGM_SHARE_DENY_WRITE | STGM_FAILIFTHERE,
                                        FILE_ATTRIBUTE_NORMAL, TRUE, nullptr, &stream);
            if (hr != HRESULT_FROM_WIN32(ERROR_FILE_EXISTS) && hr != STG_E_FILEALREADYEXISTS) break;
        }
        if (SUCCEEDED(hr)) {
            hr = encode(stream.Get(), picture);
            stream.Reset();
            if (FAILED(hr)) DeleteFileW(path.c_str());
        }
    }
    CoUninitialize();
    if (FAILED(hr)) return std::nullopt;
    return path;
}

}
