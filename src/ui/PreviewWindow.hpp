#pragma once

#include "../config/Config.hpp"

// Companion preview window.
//
// A separate, narrow OS window that sits next to the main menu (same height,
// smaller width) and renders the ESP sandbox. Purely visual and app-only: it
// draws inside the app's own windows and never over the game.
namespace UI::Preview
{
    void Initialize(void* mainHwnd);
    // Shows/hides the window for this frame, keeps it aligned to the main
    // window and repaints it with the current settings.
    void Update(const AppConfig& cfg, bool visible);
    void Shutdown();
}
