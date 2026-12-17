#pragma once

#include "../config/Config.hpp"

// Keybind overlay.
//
// A small companion window, always on top (WS_EX_TOPMOST) and draggable.
// It appears once keybinds are set. Rows are grey while idle and light up
// neon white while the key is held down.
//
// Bound keys are global hotkeys: pressing one toggles its feature even when
// the menu is not focused (in game, on the desktop, anywhere). Hotkeys are
// suppressed while the menu itself is focused so binding keys never fires
// them.
namespace UI::KeybindHud
{
    void Initialize(void* mainHwnd);
    void Update(AppConfig& cfg, bool visible, bool hotkeysEnabled);
    void Shutdown();
}
