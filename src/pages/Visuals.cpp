#include "Pages.hpp"
#include "ui/Components.hpp"

void RenderVisualsTab(AppConfig& cfg)
{
    UI::BeginTab("visuals");

    if (UI::BeginSection("Player ESP", "On-screen player information"))
    {
        UI::Toggle("Enable Boxes", &cfg.espBoxes, &cfg.hotkeys[Bind::EspBoxes], "Master switch for player boxes");
        UI::Keybind("ESP Key", &cfg.espKey, "Hold to show the ESP overlay", cfg.espBoxes);
        UI::Dropdown("Box Style", &cfg.espBoxStyle, { "2D", "3D", "Corner" }, "How player boxes are drawn", cfg.espBoxes);
        UI::Toggle("Box Outline", &cfg.espBoxOutline, &cfg.hotkeys[Bind::EspOutline], "Draw a dark outline around boxes", cfg.espBoxes);
        UI::ColorPicker("Box Colour", cfg.espBoxColor, "Colour used for player boxes", cfg.espBoxes);
        UI::Toggle("Health Bar", &cfg.espHealthBar, &cfg.hotkeys[Bind::EspHealthBar], "Show remaining health next to each box");
        UI::ColorPicker("Health Colour", cfg.espHealthColor, "Full-health bar colour", cfg.espHealthBar);
        UI::Toggle("Show Names", &cfg.espNames, &cfg.hotkeys[Bind::EspNames], "Display the player name above each box");
        UI::Toggle("Show Distance", &cfg.espDistance, &cfg.hotkeys[Bind::EspDistance], "Display distance in metres");
        UI::Toggle("Show Weapon", &cfg.espWeapon, &cfg.hotkeys[Bind::EspWeapon], "Display the held weapon under each box");
        UI::Slider("Max Distance", &cfg.espMaxDistance, 25.0f, 600.0f, "%.0f m", "Players beyond this range are not drawn");
        UI::Toggle("Skeleton", &cfg.espSkeleton, &cfg.hotkeys[Bind::EspSkeleton], "Draw a stick figure over each player");
        UI::ColorPicker("Skeleton Colour", cfg.espSkeletonColor, "Colour used for skeleton lines", cfg.espSkeleton);
        UI::Toggle("Tracers", &cfg.espTracers, &cfg.hotkeys[Bind::EspTracers], "Draw lines from the screen edge to players");
        UI::ColorPicker("Tracer Colour", cfg.espTracerColor, "Colour used for tracer lines", cfg.espTracers);
        UI::Dropdown("Tracer Origin", &cfg.espTracerOrigin, { "Bottom", "Center", "Top" }, "Where tracer lines originate", cfg.espTracers);
    }
    UI::EndSection();

    if (UI::BeginSection("World ESP", "Items and objects in the world"))
    {
        UI::Toggle("Enable Loot ESP", &cfg.lootEnabled, &cfg.hotkeys[Bind::LootEsp], "Master switch for loot highlighting");
        UI::MultiDropdown("Loot Filters", &cfg.lootFilters, { "Weapons", "Ammo", "Healing", "Attachments" }, "Categories highlighted in the world", cfg.lootEnabled);
        UI::ColorPicker("Loot Colour", cfg.lootColor, "Colour used for loot labels", cfg.lootEnabled);
        UI::Slider("Render Distance", &cfg.lootMaxDistance, 10.0f, 400.0f, "%.0f m", "Loot beyond this range is hidden", cfg.lootEnabled);
        UI::Toggle("Vehicle ESP", &cfg.vehicleEsp, &cfg.hotkeys[Bind::VehicleEsp], "Highlight vehicles through walls");
        UI::Toggle("Airdrop ESP", &cfg.airdropEsp, &cfg.hotkeys[Bind::AirdropEsp], "Highlight supply drops");
        UI::Toggle("Chams", &cfg.chamsEnabled, &cfg.hotkeys[Bind::Chams], "Render players through walls with a material");
        UI::ColorPicker("Chams Colour", cfg.chamsColor, "Colour used for chams", cfg.chamsEnabled);
        UI::Dropdown("Chams Material", &cfg.chamsMaterial, { "Flat", "Glow", "Wireframe" }, "Material applied to chams", cfg.chamsEnabled);
    }
    UI::EndSection();

    UI::NextColumn();

    if (UI::BeginSection("Effects", "Crosshair, markers and indicators"))
    {
        UI::Toggle("FOV Circle", &cfg.fovCircle, &cfg.hotkeys[Bind::FovCircle], "Draw the aim-assist radius on screen");
        UI::Slider("Circle Radius", &cfg.fovCircleRadius, 10.0f, 360.0f, "%.0f px", "Radius of the FOV circle", cfg.fovCircle);
        UI::ColorPicker("Circle Colour", cfg.fovCircleColor, "Colour of the FOV circle", cfg.fovCircle);
        UI::Toggle("Custom Crosshair", &cfg.crosshairEnabled, &cfg.hotkeys[Bind::Crosshair], "Replace the default crosshair");
        UI::Dropdown("Crosshair Style", &cfg.crosshairStyle, { "Cross", "Dot", "Circle" }, "Shape of the custom crosshair", cfg.crosshairEnabled);
        UI::ColorPicker("Crosshair Colour", cfg.crosshairColor, "Colour of the crosshair", cfg.crosshairEnabled);
        UI::Toggle("Hit Marker", &cfg.hitMarker, &cfg.hotkeys[Bind::HitMarker], "Flash a marker when a shot lands");
        UI::Dropdown("Marker Sound", &cfg.hitMarkerSound, { "None", "Click", "Bell" }, "Sound played on a confirmed hit", cfg.hitMarker);
        UI::Toggle("Damage Numbers", &cfg.damageNumbers, &cfg.hotkeys[Bind::DamageNumbers], "Floating damage values on hit");
        UI::Toggle("Offscreen Arrows", &cfg.offscreenArrows, &cfg.hotkeys[Bind::OffscreenArrows], "Indicators for players outside the view");
        UI::Slider("Arrow Distance", &cfg.arrowDistance, 20.0f, 200.0f, "%.0f px", "Distance of arrows from screen centre", cfg.offscreenArrows);
    }
    UI::EndSection();

    if (UI::BeginSection("Overlay", "HUD elements"))
    {
        UI::Toggle("Watermark", &cfg.watermark, &cfg.hotkeys[Bind::Watermark], "Show the agent.lol watermark");
        UI::Toggle("FPS Counter", &cfg.fpsCounter, &cfg.hotkeys[Bind::FpsCounter], "Show the current frame rate");
    }
    UI::EndSection();

    UI::EndTab();
}
