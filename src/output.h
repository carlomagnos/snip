#pragma once

#include "canvas.h"

#include <optional>
#include <string>
#include <vector>

namespace snip {

// A section without transparency: 24-bit rows stored bottom-up, the layout the clipboard expects.
struct Picture {
    int width = 0;
    int height = 0;
    int stride = 0;
    std::vector<BYTE> pixels;
};

Picture cutOut(const Canvas& shot, const RECT& section);
bool copyToClipboard(const Picture& picture);

// Saves with the current date as the name, never over an existing file. Returns the path.
std::optional<std::wstring> savePng(const std::wstring& folder, const Picture& picture);

}
