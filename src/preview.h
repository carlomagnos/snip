#pragma once

#include "canvas.h"

#include <string>

namespace snip {

// Shows the captured section small in the corner for a moment. Clicking it opens the saved file.
void showPreview(HINSTANCE instance, const Canvas& shot, POINT origin, const RECT& section, const std::wstring& file);

// Takes away a preview left by an earlier capture, so it is not in the next one.
void closePreview();

}
