#pragma once

#include "../config/Config.hpp"

// Keybind overlay.
//
// A small companion window next to the main menu listing every bound key.
// Rows are grey while idle and light up white while the key is held down.
namespace UI::KeybindHud
{
    void Initialize(void* mainHwnd);
    void Update(const AppConfig& cfg, bool visible);
    void Shutdown();
}
