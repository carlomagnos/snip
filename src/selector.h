#pragma once

#include "canvas.h"

#include <optional>

namespace snip {

// Shows the frozen screen and waits for a drag. Returns canvas coordinates, or nothing if cancelled.
std::optional<RECT> selectSection(HINSTANCE instance, const Canvas& shot, POINT origin);

}
