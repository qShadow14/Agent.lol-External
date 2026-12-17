#include "Pages.hpp"
#include "ui/Components.hpp"
#include "ui/Theme.hpp"

void RenderMiscTab(AppConfig& cfg)
{
    UI::BeginTab("misc");

    if (UI::BeginSection("Interaction", "Looting and pickups"))
    {
        UI::Toggle("Auto Loot", &cfg.autoLoot, &cfg.hotkeys[Bind::AutoLoot], "Collect nearby loot automatically");
        UI::Toggle("Instant Loot", &cfg.instantLoot, &cfg.hotkeys[Bind::InstantLoot], "Skip the looting animation", cfg.autoLoot);
        UI::Keybind("Loot Key", &cfg.lootKey, "Hold to loot while held", cfg.autoLoot);
        UI::Toggle("Auto Pickup", &cfg.autoPickup, &cfg.hotkeys[Bind::AutoPickup], "Pick up preferred weapons on walk-over");
        UI::Dropdown("Pickup Priority", &cfg.pickupPriority, { "First Found", "Highest Rarity", "Best Fit" }, "Which weapon wins on walk-over", cfg.autoPickup);
    }
    UI::EndSection();

    if (UI::BeginSection("Automation", "Hands-off helpers"))
    {
        UI::Toggle("Auto Heal", &cfg.autoHeal, &cfg.hotkeys[Bind::AutoHeal], "Use healing items below the threshold");
        UI::Slider("Heal Threshold", &cfg.healThreshold, 5.0f, 95.0f, "%.0f%%", "Heal when health drops below this", cfg.autoHeal);
        UI::Keybind("Heal Key", &cfg.healKey, "Key used to trigger healing", cfg.autoHeal);
        UI::Toggle("Auto Reload", &cfg.autoReload, &cfg.hotkeys[Bind::AutoReload], "Reload automatically when empty");
        UI::Keybind("Reload Key", &cfg.reloadKey, "Hold to reload", cfg.autoReload);
        UI::Toggle("Auto Sprint", &cfg.autoSprint, &cfg.hotkeys[Bind::AutoSprint], "Sprint whenever moving forward");
        UI::Toggle("Anti-AFK", &cfg.antiAfk, &cfg.hotkeys[Bind::AntiAfk], "Prevent the idle kick");
        UI::Slider("AFK Interval", &cfg.afkInterval, 15.0f, 300.0f, "%.0f s", "How often to nudge activity", cfg.antiAfk);
        UI::Toggle("Auto Respawn", &cfg.autoRespawn, &cfg.hotkeys[Bind::AutoRespawn], "Respawn immediately after death");
    }
    UI::EndSection();

    UI::NextColumn();

    if (UI::BeginSection("General", "Application utilities"))
    {
        UI::Toggle("Streamer Mode", &cfg.streamerMode, &cfg.hotkeys[Bind::StreamerMode],
                   "Hide account name and personal details — ideal for recording or streaming");
        UI::Toggle("Debug Overlay", &cfg.debugOverlay, &cfg.hotkeys[Bind::DebugOverlay], "Show internal diagnostics overlay");
        UI::Toggle("Developer Console", &cfg.developerConsole, &cfg.hotkeys[Bind::DeveloperConsole], "Show the debug console output");

        UI::Separator();
        float btnW = ImGui::GetContentRegionAvail().x;
        if (UI::Button("Reset All Settings", ImVec2(btnW, 30.0f), false))
        {
            AppConfig defaults;
            int tab = cfg.currentTab;
            cfg = defaults;
            cfg.currentTab = tab;
            UI::PushNotification("Settings reset", "All values restored to defaults.", UI::NotificationType::Success);
        }
        ImGui::Spacing();
        if (UI::Button("Copy Config Summary", ImVec2(btnW, 30.0f), false))
            UI::PushNotification("Copied", "Config summary copied to clipboard.", UI::NotificationType::Success);
    }
    UI::EndSection();

    if (UI::BeginSection("About", "Build information"))
    {
        UI::Separator();
        // Static info rows rendered as disabled toggles would be confusing —
        // use plain rows via the Toggle visual language is avoided; text is
        // drawn by the section's own layout below.
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(UI::Theme::GetPalette().textSecondary),
                           "Version            v1.0.0");
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(UI::Theme::GetPalette().textSecondary),
                           "Backend            Mock (frontend only)");
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(UI::Theme::GetPalette().textSecondary),
                           "Renderer           DirectX 11");
        ImGui::Spacing();
        float btnW = ImGui::GetContentRegionAvail().x;
        if (UI::Button("Check for Updates", ImVec2(btnW, 30.0f), false))
            UI::PushNotification("Up to date", "You are running the latest build.", UI::NotificationType::Success);
    }
    UI::EndSection();

    UI::EndTab();
}
