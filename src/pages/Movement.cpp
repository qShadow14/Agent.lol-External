#include "Pages.hpp"
#include "ui/Components.hpp"

void RenderMovementTab(AppConfig& cfg)
{
    UI::BeginTab("movement");

    if (UI::BeginSection("Character", "Speed, flight and jumping"))
    {
        UI::Toggle("Speed Modifier", &cfg.speedEnabled, &cfg.hotkeys[Bind::SpeedModifier], "Multiply movement speed");
        UI::Slider("Speed Multiplier", &cfg.speedMultiplier, 1.0f, 3.0f, "%.2fx", "Movement speed multiplier", cfg.speedEnabled);
        UI::Keybind("Speed Key", &cfg.speedKey, "Hold to move faster", cfg.speedEnabled);
        UI::Toggle("Flight", &cfg.flightEnabled, &cfg.hotkeys[Bind::Flight], "Fly freely while the flight key is held");
        UI::Slider("Flight Speed", &cfg.flightSpeed, 5.0f, 100.0f, "%.0f", "Vertical flight speed", cfg.flightEnabled);
        UI::Keybind("Flight Key", &cfg.flightKey, "Hold or toggle to fly", cfg.flightEnabled);
        UI::Toggle("No Clip", &cfg.noClip, &cfg.hotkeys[Bind::NoClip], "Pass through walls while active");
        UI::Keybind("No Clip Key", &cfg.noClipKey, "Toggle no-clip movement", cfg.noClip);
        UI::Toggle("Infinite Jump", &cfg.infiniteJump, &cfg.hotkeys[Bind::InfiniteJump], "Jump again in mid-air");
        UI::Keybind("Jump Key", &cfg.jumpKey, "Hold to keep jumping", cfg.infiniteJump);
        UI::Slider("Jump Power", &cfg.jumpPower, 0.5f, 3.0f, "%.2fx", "Jump height multiplier");
        UI::Toggle("Custom Gravity", &cfg.gravityEnabled, &cfg.hotkeys[Bind::CustomGravity], "Scale gravity while playing");
        UI::Slider("Gravity Scale", &cfg.gravityScale, 0.2f, 2.5f, "%.2fx", "Lower values fall slower", cfg.gravityEnabled);
        UI::Slider("Air Control", &cfg.airControl, 0.0f, 1.0f, "%.2f", "Steering authority while airborne");
    }
    UI::EndSection();

    if (UI::BeginSection("Traversing", "Slides, ladders and water"))
    {
        UI::Toggle("Slide Modifier", &cfg.slideEnabled, &cfg.hotkeys[Bind::SlideModifier], "Boost slide distance");
        UI::Slider("Slide Power", &cfg.slidePower, 0.5f, 3.0f, "%.2fx", "Slide momentum multiplier", cfg.slideEnabled);
        UI::Keybind("Slide Key", &cfg.slideKey, "Hold to slide", cfg.slideEnabled);
        UI::Toggle("Ladder Climb", &cfg.ladderClimb, &cfg.hotkeys[Bind::LadderClimb], "Climb ladders at full speed");
        UI::Keybind("Ladder Key", &cfg.ladderKey, "Hold to climb ladders", cfg.ladderClimb);
        UI::Toggle("Swim Speed", &cfg.swimSpeedEnabled, &cfg.hotkeys[Bind::SwimSpeed], "Swim faster than normal");
        UI::Slider("Swim Multiplier", &cfg.swimSpeed, 1.0f, 4.0f, "%.2fx", "Swimming speed multiplier", cfg.swimSpeedEnabled);
    }
    UI::EndSection();

    UI::NextColumn();

    if (UI::BeginSection("Animation", "Character animation controls"))
    {
        UI::Toggle("Animation Speed", &cfg.animationSpeedEnabled, &cfg.hotkeys[Bind::AnimationSpeed], "Speed up character animations");
        UI::Slider("Animation Multiplier", &cfg.animationSpeed, 0.2f, 3.0f, "%.2fx", "Animation playback multiplier", cfg.animationSpeedEnabled);
        UI::Toggle("Emote Loop", &cfg.emoteLoop, &cfg.hotkeys[Bind::EmoteLoop], "Loop the selected emote");
        UI::Dropdown("Emote Style", &cfg.emoteStyle, { "Dance", "Wave", "Point", "Celebrate" }, "Emote played on loop", cfg.emoteLoop);
    }
    UI::EndSection();

    UI::EndTab();
}
