#pragma once

#include <windows.h>

#include <cstdint>

namespace snip {

// A 32-bit top-down bitmap with its own drawing context.
class Canvas {
public:
    explicit Canvas(SIZE size);
    ~Canvas();
    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;

    explicit operator bool() const { return pixels_ != nullptr; }
    HDC dc() const { return dc_; }
    SIZE size() const { return size_; }
    uint32_t* pixels() const { return pixels_; }

private:
    SIZE size_;
    HDC dc_ = nullptr;
    HBITMAP bitmap_ = nullptr;
    HGDIOBJ previous_ = nullptr;
    uint32_t* pixels_ = nullptr;
};

// Every monitor together, in physical pixels.
RECT virtualScreen();

bool copyScreen(const Canvas& target, POINT origin);

}
