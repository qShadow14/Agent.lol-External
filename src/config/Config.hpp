#pragma once

#include "Bindings.hpp"

#include <cstdint>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// Frontend configuration model.
//
// AppConfig holds every mock setting the UI exposes, grouped by page.
// ConfigManager owns multiple named snapshots of AppConfig, persists them to
// configs/*.cfg (plain key=value lines) and keeps a separate working copy so
// switching configs discards unsaved edits — the same mental model as other
// commercial tools. Leaving the UI renderer untouched by file IO keeps the
// persistence layer easy to swap (e.g. cloud sync) later.
// ---------------------------------------------------------------------------

struct AppConfig
{
    // -- Combat --------------------------------------------------------------
    bool  aimAssist        = false;
    float aimFov           = 90.0f;
    float aimSmoothness    = 12.0f;
    uint32_t aimBone       = 0x1; // bitmask of AimPoints (see AimPoints.hpp)
    int   aimType          = 0;   // Linear/Exponential/Smooth
    int   aimKey           = 0;   // 0 = unbound, 1000+mouse, else ImGuiKey
    bool  aimVisibleCheck  = false;
    bool  aimTeamCheck     = false;
    bool  triggerEnabled   = false;
    float triggerDelay     = 120.0f;  // ms
    float triggerChance    = 85.0f;   // %
    int   triggerKey       = 0;
    bool  triggerVisible   = false;
    int   triggerMode      = 0;       // Hold / Toggle
    bool  silentAim        = false;
    float silentAimFov     = 180.0f;
    float silentAimChance  = 100.0f;  // %
    int   silentAimKey     = 0;
    bool  silentAimVisible = false;
    bool  humanizerEnabled = true;
    int   humanizerPreset  = 1;      // Legit / Balanced / Rage
    float humanizerSmoothing = 45.0f; // path easing, 0-100
    float humanizerJitter  = 8.0f;    // micro tremor strength
    float humanizerVariance = 60.0f;  // ms of reaction-time spread
    float humanizerOvershoot = 6.0f;  // % past the target before correcting
    float humanizerBreakRate = 2.0f;  // short pauses per minute
    bool  humanizerFatigue = false;   // slow precision loss over a session
    int   targetPriority   = 0;       // Crosshair/Distance/Health
    uint32_t targetFilters = 0x3;     // bitmask, see Visuals page options
    bool  stickyTarget     = false;
    float targetMaxDistance = 250.0f;
    bool  recoilControl    = false;
    int   recoilKey        = 0;
    float recoilHorizontal = 2.0f;
    float recoilVertical   = 3.0f;
    bool  recoilHumanized  = false;
    float recoilRandomize  = 5.0f;

    // -- Visuals -------------------------------------------------------------
    bool  espBoxes         = false;
    int   espKey           = 0;   // hotkey shown in the keybind overlay
    int   espBoxStyle      = 0;   // 2D / 3D / Corner
    bool  espBoxOutline    = false;
    float espBoxColor[4]   = { 1.0f, 1.0f, 1.0f, 1.0f };
    bool  espHealthBar     = false;
    float espHealthColor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
    bool  espNames         = false;
    bool  espDistance      = false;
    bool  espWeapon        = false;
    float espMaxDistance   = 300.0f;
    bool  espSkeleton      = false;
    float espSkeletonColor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
    bool  espTracers       = false;
    float espTracerColor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
    int   espTracerOrigin  = 0;   // Bottom / Center / Top
    bool  chamsEnabled     = false;
    float chamsColor[4]    = { 1.0f, 1.0f, 1.0f, 1.0f };
    int   chamsMaterial    = 0;   // Flat / Glow / Wireframe
    bool  lootEnabled      = false;
    uint32_t lootFilters   = 0xF; // Weapons/Ammo/Healing/Attachments
    bool  vehicleEsp       = false;
    bool  airdropEsp       = false;
    float lootColor[4]     = { 1.0f, 1.0f, 1.0f, 1.0f };
    float lootMaxDistance  = 150.0f;
    bool  fovCircle        = false;
    float fovCircleRadius  = 90.0f;
    float fovCircleColor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
    bool  crosshairEnabled = false;
    int   crosshairStyle   = 0;   // Cross / Dot / Circle
    float crosshairColor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
    bool  hitMarker        = false;
    int   hitMarkerSound   = 0;   // None / Click / Bell
    bool  damageNumbers    = false;
    bool  offscreenArrows  = false;
    float arrowDistance    = 60.0f;
    bool  watermark        = false;
    bool  fpsCounter       = false;

    // -- Movement ------------------------------------------------------------
    bool  speedEnabled     = false;
    int   speedKey         = 0;
    float speedMultiplier  = 1.2f;
    bool  flightEnabled    = false;
    float flightSpeed      = 25.0f;
    int   flightKey        = 0;
    bool  noClip           = false;
    int   noClipKey        = 0;
    bool  infiniteJump     = false;
    int   jumpKey          = 0;
    float jumpPower        = 1.0f;
    bool  gravityEnabled   = false;
    float gravityScale     = 1.0f;
    float airControl       = 0.5f;
    bool  slideEnabled     = false;
    float slidePower       = 1.0f;
    int   slideKey         = 0;
    bool  ladderClimb      = false;
    int   ladderKey        = 0;
    bool  swimSpeedEnabled = false;
    float swimSpeed        = 1.5f;
    bool  animationSpeedEnabled = false;
    float animationSpeed   = 1.0f;
    bool  emoteLoop        = false;
    int   emoteStyle       = 0;

    // -- Miscellaneous -------------------------------------------------------
    bool  autoLoot         = false;
    bool  instantLoot      = false;
    int   lootKey          = 0;
    bool  autoPickup       = false;
    int   pickupPriority   = 0;
    bool  antiAfk          = false;
    float afkInterval      = 60.0f; // seconds
    bool  autoRespawn      = false;
    bool  debugOverlay     = false;
    bool  autoHeal         = false;
    float healThreshold    = 40.0f;
    int   healKey          = 0;
    bool  autoReload       = false;
    int   reloadKey        = 0;
    bool  autoSprint       = false;
    bool  developerConsole = false;

    // -- Hotkeys -------------------------------------------------------------
    // One key per bindable row, indexed by Bind::Slot (see Bindings.hpp):
    // 0 = unbound, 1000+mouse button, otherwise an ImGuiKey.
    int   hotkeys[Bind::Count] = {};

    // -- UI preferences (persisted with the active config) ------------------
    int   currentTab       = 0;
    int   themeVariant     = 0;
    bool  animationsEnabled = true;
    float uiAnimationSpeed = 1.0f; // interface motion multiplier (Settings)
    bool  compactMode      = false;
    bool  tooltipsEnabled  = true;
    bool  notificationsEnabled = true;
    int   notificationPosition = 0;  // toast corner: TR / BR / TL / BL
    bool  keybindHud       = true;    // floating keybind list window
    bool  streamerMode     = false;   // hides account name / personal info
    bool  previewOpen      = false;   // ESP sandbox companion window
    bool  streamProof      = false;   // hides the window from capture software
    bool  alwaysOnTop      = false;   // keeps the window above others
    bool  vsyncEnabled     = true;
    int   targetFps        = 144;
    int   language         = 0;
    float menuScale        = 1.0f;    // row-height / padding multiplier
};

struct NamedConfig
{
    std::string name;
    std::string modified;   // display string (YYYY-MM-DD HH:MM) or "—"
    AppConfig   data;
};

// AppConfig field a hotkey slot toggles (see Bindings.hpp). Never null for a
// valid slot.
bool* FeatureForSlot(AppConfig& cfg, Bind::Slot slot);
bool ConfigsEqual(const AppConfig& a, const AppConfig& b);

class ConfigManager
{
public:
    // Loads every configs/*.cfg next to the executable (creates the folder
    // and a default config on first run).
    void Initialize(const std::string& configDir);

    const std::vector<NamedConfig>& Configs() const { return m_configs; }
    int  ActiveIndex() const { return m_active; }
    const std::string& ActiveName() const;
    AppConfig&       Working() { return m_working; }
    const AppConfig& Working() const { return m_working; }

    // Copy the working values into the active snapshot and write it to disk.
    bool SaveActive();
    // Discard working edits and reload the snapshot (from disk) for `index`.
    bool SwitchTo(int index);
    // Create a new snapshot from the current working values. Returns false
    // when the (sanitized) name is empty or already taken.
    bool Create(const std::string& rawName);
    bool Rename(int index, const std::string& rawName);
    bool Delete(int index);

    // Sanitize a user-provided name: trim, strip invalid filename chars,
    // clamp length. Exposed for the Configurations page preview.
    static std::string SanitizeName(const std::string& raw);
    std::string ConfigDir() const { return m_dir; }

private:
    std::string PathFor(const std::string& name) const;
    bool SaveToFile(const NamedConfig& cfg) const;
    bool LoadFromFile(const std::string& path, NamedConfig& out) const;

    std::vector<NamedConfig> m_configs;
    int         m_active = 0;
    AppConfig   m_working;
    std::string m_dir;
};
