#include "Pages.hpp"
#include "../config/AimPoints.hpp"
#include "ui/Components.hpp"
#include "ui/Animation.hpp"

void RenderCombatTab(AppConfig& cfg)
{
    UI::BeginTab("combat");

    if (UI::BeginSection("Aim Assist", "Target tracking preferences"))
    {
        UI::Toggle("Enable Aim Assist", &cfg.aimAssist, &cfg.hotkeys[Bind::AimAssist], "Master switch for aim assistance");
        UI::Slider("FOV Radius", &cfg.aimFov, 10.0f, 360.0f, "%.0f px", "On-screen radius considered for targeting", cfg.aimAssist);
        UI::Slider("Smoothness", &cfg.aimSmoothness, 1.0f, 30.0f, "%.1f", "Higher values move the aim more gradually", cfg.aimAssist);
        UI::MultiDropdown("Target Bone", &cfg.aimBone,
                          { "Head", "Neck", "Chest", "Center", "Pelvis",
                            "Left Arm", "Right Arm", "Left Hand", "Right Hand",
                            "Left Leg", "Right Leg", "Left Foot", "Right Foot" },
                          "Body parts the aim snaps to (also clickable in the Preview)", cfg.aimAssist);
        UI::Dropdown("Aim Curve", &cfg.aimType, { "Linear", "Exponential", "Smooth" }, "Movement curve used while tracking", cfg.aimAssist);
        UI::Keybind("Aim Key", &cfg.aimKey, "Hold to activate aim assist", cfg.aimAssist);
        UI::Toggle("Visible Check", &cfg.aimVisibleCheck, &cfg.hotkeys[Bind::AimVisible], "Only target players you can see", cfg.aimAssist);
        UI::Toggle("Team Check", &cfg.aimTeamCheck, &cfg.hotkeys[Bind::AimTeam], "Ignore teammates while aiming", cfg.aimAssist);
    }
    UI::EndSection();

    if (UI::BeginSection("Trigger", "Automatic fire-assist timing"))
    {
        UI::Toggle("Enable Trigger", &cfg.triggerEnabled, &cfg.hotkeys[Bind::Trigger], "Master switch for the trigger assist");
        UI::Slider("Reaction Delay", &cfg.triggerDelay, 0.0f, 500.0f, "%.0f ms", "Delay before firing on a new target", cfg.triggerEnabled);
        UI::Slider("Hit Chance", &cfg.triggerChance, 0.0f, 100.0f, "%.0f%%", "Probability gate applied per shot", cfg.triggerEnabled);
        UI::Keybind("Trigger Key", &cfg.triggerKey, "Hold to allow the trigger assist", cfg.triggerEnabled);
        UI::Toggle("Require Visible", &cfg.triggerVisible, &cfg.hotkeys[Bind::TriggerVisible], "Only fire when the target is visible", cfg.triggerEnabled);
        UI::Dropdown("Trigger Mode", &cfg.triggerMode, { "Hold", "Toggle" }, "Hold the key or toggle it with one press", cfg.triggerEnabled);
    }
    UI::EndSection();

    UI::NextColumn();

    if (UI::BeginSection("Target Selection", "How targets are prioritised"))
    {
        UI::Dropdown("Priority", &cfg.targetPriority, { "Closest to Crosshair", "Closest Distance", "Lowest Health" });
        UI::MultiDropdown("Target Filters", &cfg.targetFilters, { "Visible Only", "Enemies", "Knocked", "Any State" });
        UI::Toggle("Sticky Target", &cfg.stickyTarget, &cfg.hotkeys[Bind::StickyTarget], "Keep the current target until it leaves range");
        UI::Slider("Max Distance", &cfg.targetMaxDistance, 25.0f, 500.0f, "%.0f m");
    }
    UI::EndSection();

    if (UI::BeginSection("Recoil Control", "Compensate weapon kick"))
    {
        UI::Toggle("Enable Recoil Control", &cfg.recoilControl, &cfg.hotkeys[Bind::RecoilControl], "Master switch for recoil compensation");
        UI::Keybind("Recoil Key", &cfg.recoilKey, "Hold to compensate recoil", cfg.recoilControl);
        UI::Slider("Horizontal", &cfg.recoilHorizontal, 0.0f, 10.0f, "%.1f", "Sideways compensation strength", cfg.recoilControl);
        UI::Slider("Vertical", &cfg.recoilVertical, 0.0f, 10.0f, "%.1f", "Vertical compensation strength", cfg.recoilControl);
        UI::Toggle("Humanized Pattern", &cfg.recoilHumanized, &cfg.hotkeys[Bind::RecoilHumanized], "Vary the pattern slightly to look natural", cfg.recoilControl);
        UI::Slider("Randomization", &cfg.recoilRandomize, 0.0f, 25.0f, "%.0f%%", "Amount of pattern variation", cfg.recoilControl && cfg.recoilHumanized);
    }
    UI::EndSection();

    UI::EndTab();
}
