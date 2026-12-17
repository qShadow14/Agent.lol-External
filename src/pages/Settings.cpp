#include "Pages.hpp"
#include "ui/Components.hpp"
#include "ui/Theme.hpp"

void RenderSettingsTab(AppConfig& cfg)
{
    UI::BeginTab("settings");

    if (UI::BeginSection("Appearance", "Theme and motion"))
    {
        if (UI::Dropdown("Theme", &cfg.themeVariant, { "Midnight", "Graphite", "Onyx" },
                         "Monochrome palette variant"))
        {
            UI::PushNotification("Theme updated", "Appearance applied immediately.", UI::NotificationType::Success);
        }
        UI::Toggle("Animations", &cfg.animationsEnabled, &cfg.hotkeys[Bind::Animations], "Smooth transitions across the whole interface");
        UI::Slider("Animation Speed", &cfg.uiAnimationSpeed, 0.5f, 2.0f, "%.2fx",
                   "Global multiplier for interface motion", cfg.animationsEnabled);
        UI::Toggle("Compact Mode", &cfg.compactMode, &cfg.hotkeys[Bind::CompactMode], "Tighter row spacing");
        UI::Slider("Menu Scale", &cfg.menuScale, 0.85f, 1.3f, "%.2fx",
                   "Scales control padding throughout the menu");
    }
    UI::EndSection();

    if (UI::BeginSection("Feedback", "Tooltips and notifications"))
    {
        UI::Toggle("Tooltips", &cfg.tooltipsEnabled, &cfg.hotkeys[Bind::Tooltips], "Show help text when hovering a control");
        UI::Toggle("Notifications", &cfg.notificationsEnabled, &cfg.hotkeys[Bind::Notifications], "Toast messages for actions and events");
        UI::Dropdown("Notification Position", &cfg.notificationPosition,
                     { "Top Right", "Bottom Right", "Top Left", "Bottom Left" },
                     "Screen corner toasts slide in from", cfg.notificationsEnabled);
        UI::Toggle("Keybind Overlay", &cfg.keybindHud, &cfg.hotkeys[Bind::KeybindOverlay], "Floating list of your keybinds next to the menu");
        UI::Dropdown("Language", &cfg.language, { "English", "Deutsch", "Français", "Español" },
                     "Interface language (mock)");
    }
    UI::EndSection();

    UI::NextColumn();

    if (UI::BeginSection("Privacy", "Stream-friendly presentation"))
    {
        UI::Toggle("Streamer Mode", &cfg.streamerMode, &cfg.hotkeys[Bind::StreamerMode],
                   "Hides your account name and status details — safe to show on stream");
        UI::Toggle("Stream Proof", &cfg.streamProof, &cfg.hotkeys[Bind::StreamProof],
                   "Hides the menu from OBS, Discord and other capture software");
        UI::Toggle("Always on Top", &cfg.alwaysOnTop, &cfg.hotkeys[Bind::AlwaysOnTop],
                   "Keeps the menu above other windows");
        if (UI::Button("Send Test Notification", ImVec2(ImGui::GetContentRegionAvail().x, 30.0f), false))
            UI::PushNotification("Test notification", "This is how notifications appear.", UI::NotificationType::Info);
    }
    UI::EndSection();

    if (UI::BeginSection("Performance", "Rendering options"))
    {
        UI::Toggle("VSync", &cfg.vsyncEnabled, &cfg.hotkeys[Bind::VSync], "Cap the frame rate to your display refresh");
        UI::SliderInt("Target FPS", &cfg.targetFps, 30, 360, "%d",
                      "Frame cap used when VSync is off", !cfg.vsyncEnabled);
        UI::Separator();
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(UI::Theme::GetPalette().textSecondary),
                           "Renderer            DirectX 11");
        ImGui::Spacing();
        if (UI::Button("Reset UI Preferences", ImVec2(ImGui::GetContentRegionAvail().x, 30.0f), false))
        {
            cfg.themeVariant = UI::Theme::ThemeMidnight;
            cfg.animationsEnabled = true;
            cfg.uiAnimationSpeed = 1.0f;
            cfg.compactMode = false;
            cfg.menuScale = 1.0f;
            cfg.tooltipsEnabled = true;
            cfg.keybindHud = true;
            cfg.notificationsEnabled = true;
            cfg.notificationPosition = 0;
            UI::PushNotification("Preferences reset", "UI preferences restored to defaults.", UI::NotificationType::Success);
        }
    }
    UI::EndSection();

    UI::EndTab();
}
