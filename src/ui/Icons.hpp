#pragma once

#include "imgui.h"

// Lucide icon set (https://lucide.dev) rendered as stroked vector paths.
//
// The geometry is Lucide's official 24x24 SVG path data, flattened into
// polylines once and cached - no icon font or image assets required, and the
// icons stay crisp at any size/DPI.
namespace UI::Icons
{
    enum class Icon
    {
        House = 0,
        Swords,
        Eye,
        Move,
        Users,
        Wrench,
        Settings,
        SlidersHorizontal,
        Trash,
        Count
    };

    // Draws `icon` centered on `center`, fitted to a `size` x `size` box.
    // `strokeScale` multiplies Lucide's default stroke width (2 / 24 units).
    void Draw(Icon icon, ImVec2 center, float size, ImU32 color, float strokeScale = 1.0f);
}
