#pragma once

#include <Windows.h>
#include <cstdint>
#include <vector>

namespace capture
{
    // Captures a screen region into a BGRA8 buffer (4 bytes per pixel, top-down).
    // out is resized to w*h*4. Returns false on GDI failure.
    bool BitBltRegion(int x, int y, int w, int h, std::vector<uint8_t>& out);
}
