#include "Pages.hpp"
#include "../config/AimPoints.hpp"
#include "ui/Components.hpp"
#include "ui/Animation.hpp"

#include <algorithm>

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
        UI::Keybind("Aim Key", &cfg.aimKey, "Press to toggle aim assist on or off", cfg.aimAssist);
        UI::Toggle("Visible Check", &cfg.aimVisibleCheck, &cfg.hotkeys[Bind::AimVisible], "Only target players you can see", cfg.aimAssist);
        UI::Toggle("Team Check", &cfg.aimTeamCheck, &cfg.hotkeys[Bind::AimTeam], "Ignore teammates while aiming", cfg.aimAssist);
    }
    UI::EndSection();

    if (UI::BeginSection("Trigger Bot", "Automatic fire-assist timing"))
    {
        UI::Toggle("Enable Trigger", &cfg.triggerEnabled, &cfg.hotkeys[Bind::Trigger], "Master switch for the trigger assist");
        UI::Slider("Reaction Delay", &cfg.triggerDelay, 0.0f, 500.0f, "%.0f ms", "Delay before firing on a new target", cfg.triggerEnabled);
        UI::Slider("Hit Chance", &cfg.triggerChance, 0.0f, 100.0f, "%.0f%%", "Probability gate applied per shot", cfg.triggerEnabled);
        UI::Keybind("Trigger Key", &cfg.triggerKey, "Hold to allow the trigger assist", cfg.triggerEnabled);
        UI::Toggle("Require Visible", &cfg.triggerVisible, &cfg.hotkeys[Bind::TriggerVisible], "Only fire when the target is visible", cfg.triggerEnabled);
        UI::Dropdown("Trigger Mode", &cfg.triggerMode, { "Hold", "Toggle" }, "Hold the key or toggle it with one press", cfg.triggerEnabled);
    }
    UI::EndSection();

    if (UI::BeginSection("Silent Aim", "Hits register without moving your view"))
    {
        UI::Toggle("Enable Silent Aim", &cfg.silentAim, &cfg.hotkeys[Bind::SilentAim], "Master switch for silent aim");
        UI::Slider("FOV Radius", &cfg.silentAimFov, 10.0f, 360.0f, "%.0f px", "On-screen radius considered for targeting", cfg.silentAim);
        UI::Slider("Hit Chance", &cfg.silentAimChance, 0.0f, 100.0f, "%.0f%%", "Probability gate applied per shot", cfg.silentAim);
        UI::Keybind("Silent Key", &cfg.silentAimKey, "Hold to activate silent aim", cfg.silentAim);
        UI::Toggle("Require Visible", &cfg.silentAimVisible, &cfg.hotkeys[Bind::SilentAimVisible], "Only hit targets you can see", cfg.silentAim);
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

    if (UI::BeginSection("Humanizer", "Makes automation read less robotic"))
    {
        UI::Toggle("Enable Humanizer", &cfg.humanizerEnabled, &cfg.hotkeys[Bind::Humanizer], "Master switch for humanized aim behaviour");
        if (UI::Dropdown("Preset", &cfg.humanizerPreset, { "Legit", "Balanced", "Rage" }, "Tunes every value below at once", cfg.humanizerEnabled))
        {
            // smoothing, jitter, variance (ms), overshoot (%), breaks/min
            static constexpr float kPresets[3][5] = {
                { 70.0f, 14.0f, 90.0f, 12.0f, 4.0f },
                { 45.0f,  8.0f, 60.0f,  6.0f, 2.0f },
                { 20.0f,  2.0f, 25.0f,  2.0f, 0.0f },
            };
            const float* preset = kPresets[std::clamp(cfg.humanizerPreset, 0, 2)];
            cfg.humanizerSmoothing = preset[0];
            cfg.humanizerJitter    = preset[1];
            cfg.humanizerVariance  = preset[2];
            cfg.humanizerOvershoot = preset[3];
            cfg.humanizerBreakRate = preset[4];
        }
        UI::Slider("Path Smoothing", &cfg.humanizerSmoothing, 0.0f, 100.0f, "%.0f", "Ease the crosshair into the target instead of locking onto it", cfg.humanizerEnabled);
        UI::Slider("Micro Jitter", &cfg.humanizerJitter, 0.0f, 20.0f, "%.1f", "Subtle hand tremor on top of the aim path", cfg.humanizerEnabled);
        UI::Slider("Reaction Variance", &cfg.humanizerVariance, 0.0f, 200.0f, "%.0f ms", "Random spread around the configured reaction delay", cfg.humanizerEnabled);
        UI::Slider("Overshoot", &cfg.humanizerOvershoot, 0.0f, 25.0f, "%.0f%%", "How far the aim flicks past the target before correcting", cfg.humanizerEnabled);
        UI::Slider("Break Frequency", &cfg.humanizerBreakRate, 0.0f, 10.0f, "%.0f / min", "Short pauses per minute that mimic looking away", cfg.humanizerEnabled);
        UI::Toggle("Fatigue", &cfg.humanizerFatigue, "Slowly lose precision over a long session", cfg.humanizerEnabled);
    }
    UI::EndSection();

    UI::EndTab();
}
