#pragma once

#include "imgui.h"
#include "../config/Config.hpp"

// Top-bar navigation: centered, icon-only tab strip.
namespace UI::Navigation
{
    enum TabIcon : int
    {
        IconHome = 0,
        IconCombat,
        IconVisuals,
        IconMovement,
        IconPlayer,
        IconMisc,
        IconSettings,
        IconConfigs,
        IconCount
    };

    struct TabDef
    {
        const char* id;
        const char* label;
        const char* description;
        TabIcon     icon;
    };

    int           TabCount();
    const TabDef& GetTab(int index);
    // Index of the tab with the given stable id ("home", "player", ...) or -1.
    int           FindTab(const char* id);

    // Renders the centered icon strip inside the top bar (cursor context is
    // the root window). Updates cfg.currentTab and fires the tab transition
    // on selection. Returns the strip's horizontal extent in window
    // coordinates so the caller can exclude it from drag hit-testing.
    ImVec2 RenderTopbarNav(AppConfig& cfg, float barHeight);
}
