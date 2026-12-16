#pragma once

#include "imgui.h"

// Renders the supplied SVG brand mark (assets/logo-64.svg / logo-32.svg)
// directly with the ImGui draw list. The path data below is copied verbatim
// from the SVG (dark rounded tile + white "A" glyph with even-odd counter),
// so proportions and artwork are preserved without extra dependencies.
// Use a larger `size` (~34px) for the sidebar wordmark and the 32px render
// for compact locations (window header / taskbar-adjacent spots).
namespace UI
{
    // Draws the logo inside the square [min, min+size]. `alpha` drives the
    // subtle entrance/hover animation in the sidebar.
    void DrawLogo(ImVec2 min, float size, float alpha = 1.0f);
}
