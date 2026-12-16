#pragma once

#include "../config/Config.hpp"

// Companion preview window.
//
// A separate, narrow OS window that sits next to the main menu (same height,
// smaller width) and renders a sandbox character. On the Visuals tab it shows
// the ESP elements; on Combat it shows clickable aim target points.
// Purely visual and app-only: it draws inside the app's own windows and never
// over the game.
namespace UI::Preview
{
    void Initialize(void* mainHwnd);
    // mode: 0 = ESP sandbox, 1 = aim target sandbox.
    // Shows/hides the window for this frame, keeps it aligned to the main
    // window and repaints it with the current settings.
    void Update(AppConfig& cfg, bool visible, int mode);
    void Shutdown();
}
