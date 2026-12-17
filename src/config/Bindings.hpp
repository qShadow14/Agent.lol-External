#pragma once

// ---------------------------------------------------------------------------
// Bindable rows.
//
// Every row that can carry a hotkey (the small key square next to a toggle)
// owns one stable slot here:
//   slot   - enum name used by call sites (Bind::EspBoxes)
//   id     - stable config-file id, persisted as "hotkey.<id>=<key>"
//   label  - what the keybind overlay shows
//   member - AppConfig field the key toggles (see FeatureForSlot)
// Adding a bindable row = one line in this table.
// ---------------------------------------------------------------------------

#define AGENTLOL_BINDS(X) \
    /* Combat */ \
    X(AimAssist,        "aimAssist",        "Aim Assist",   aimAssist) \
    X(AimVisible,       "aimVisibleCheck",  "Visible Check", aimVisibleCheck) \
    X(AimTeam,          "aimTeamCheck",     "Team Check",   aimTeamCheck) \
    X(Trigger,          "triggerEnabled",   "Trigger",      triggerEnabled) \
    X(TriggerVisible,   "triggerVisible",   "Trigger Vis",  triggerVisible) \
    X(SilentAim,        "silentAim",        "Silent Aim",   silentAim) \
    X(SilentAimVisible, "silentAimVisible", "Silent Vis",   silentAimVisible) \
    X(Humanizer,        "humanizerEnabled", "Humanizer",    humanizerEnabled) \
    X(StickyTarget,     "stickyTarget",     "Sticky",       stickyTarget) \
    X(RecoilControl,    "recoilControl",    "Recoil",       recoilControl) \
    X(RecoilHumanized,  "recoilHumanized",  "Humanized",    recoilHumanized) \
    /* Visuals */ \
    X(EspBoxes,         "espBoxes",         "Boxes",        espBoxes) \
    X(EspOutline,       "espBoxOutline",    "Outline",      espBoxOutline) \
    X(EspHealthBar,     "espHealthBar",     "Health",       espHealthBar) \
    X(EspNames,         "espNames",         "Names",        espNames) \
    X(EspDistance,      "espDistance",      "Distance",     espDistance) \
    X(EspWeapon,        "espWeapon",        "Weapon",       espWeapon) \
    X(EspSkeleton,      "espSkeleton",      "Skeleton",     espSkeleton) \
    X(EspTracers,       "espTracers",       "Tracers",      espTracers) \
    X(LootEsp,          "lootEnabled",      "Loot ESP",     lootEnabled) \
    X(VehicleEsp,       "vehicleEsp",       "Vehicles",     vehicleEsp) \
    X(AirdropEsp,       "airdropEsp",       "Airdrops",     airdropEsp) \
    X(Chams,            "chamsEnabled",     "Chams",        chamsEnabled) \
    X(FovCircle,        "fovCircle",        "FOV Circle",   fovCircle) \
    X(Crosshair,        "crosshairEnabled", "Crosshair",    crosshairEnabled) \
    X(HitMarker,        "hitMarker",        "Hit Marker",   hitMarker) \
    X(DamageNumbers,    "damageNumbers",    "Damage Nums",  damageNumbers) \
    X(OffscreenArrows,  "offscreenArrows",  "Arrows",       offscreenArrows) \
    X(Watermark,        "watermark",        "Watermark",    watermark) \
    X(FpsCounter,       "fpsCounter",       "FPS Counter",  fpsCounter) \
    /* Movement */ \
    X(SpeedModifier,    "speedEnabled",     "Speed",        speedEnabled) \
    X(Flight,           "flightEnabled",    "Flight",       flightEnabled) \
    X(NoClip,           "noClip",           "No Clip",      noClip) \
    X(InfiniteJump,     "infiniteJump",     "Inf. Jump",    infiniteJump) \
    X(CustomGravity,    "gravityEnabled",   "Gravity",      gravityEnabled) \
    X(SlideModifier,    "slideEnabled",     "Slide",        slideEnabled) \
    X(LadderClimb,      "ladderClimb",      "Ladder",       ladderClimb) \
    X(SwimSpeed,        "swimSpeedEnabled", "Swim Speed",   swimSpeedEnabled) \
    X(AnimationSpeed,   "animationSpeedEnabled", "Anim Speed", animationSpeedEnabled) \
    X(EmoteLoop,        "emoteLoop",        "Emote Loop",   emoteLoop) \
    /* Miscellaneous */ \
    X(AutoLoot,         "autoLoot",         "Auto Loot",    autoLoot) \
    X(InstantLoot,      "instantLoot",      "Instant Loot", instantLoot) \
    X(AutoPickup,       "autoPickup",       "Auto Pickup",  autoPickup) \
    X(AutoHeal,         "autoHeal",         "Auto Heal",    autoHeal) \
    X(AutoReload,       "autoReload",       "Auto Reload",  autoReload) \
    X(AutoSprint,       "autoSprint",       "Auto Sprint",  autoSprint) \
    X(AntiAfk,          "antiAfk",          "Anti-AFK",     antiAfk) \
    X(AutoRespawn,      "autoRespawn",      "Auto Respawn", autoRespawn) \
    X(DebugOverlay,     "debugOverlay",     "Debug",        debugOverlay) \
    X(DeveloperConsole, "developerConsole", "Console",      developerConsole) \
    /* Settings */ \
    X(Animations,       "animationsEnabled", "Animations",  animationsEnabled) \
    X(CompactMode,      "compactMode",      "Compact Mode", compactMode) \
    X(Tooltips,         "tooltipsEnabled",  "Tooltips",     tooltipsEnabled) \
    X(Notifications,    "notificationsEnabled", "Notifications", notificationsEnabled) \
    X(KeybindOverlay,   "keybindHud",       "Bind Overlay", keybindHud) \
    X(StreamerMode,     "streamerMode",     "Streamer Mode", streamerMode) \
    X(StreamProof,      "streamProof",      "Stream Proof", streamProof) \
    X(AlwaysOnTop,      "alwaysOnTop",      "Always On Top", alwaysOnTop) \
    X(VSync,            "vsyncEnabled",     "VSync",        vsyncEnabled)

namespace Bind
{
    enum Slot : int
    {
#define AGENTLOL_BIND_ENUM(slot, id, label, member) slot,
        AGENTLOL_BINDS(AGENTLOL_BIND_ENUM)
#undef AGENTLOL_BIND_ENUM
        Count
    };

    inline const char* SlotId(Slot slot)
    {
        static const char* const ids[] = {
#define AGENTLOL_BIND_ID(slot, id, label, member) id,
            AGENTLOL_BINDS(AGENTLOL_BIND_ID)
#undef AGENTLOL_BIND_ID
        };
        return (slot >= 0 && slot < Count) ? ids[slot] : "";
    }

    inline const char* SlotLabel(Slot slot)
    {
        static const char* const labels[] = {
#define AGENTLOL_BIND_LABEL(slot, id, label, member) label,
            AGENTLOL_BINDS(AGENTLOL_BIND_LABEL)
#undef AGENTLOL_BIND_LABEL
        };
        return (slot >= 0 && slot < Count) ? labels[slot] : "";
    }

    // Persisted field name, e.g. "hotkey.espBoxes".
    inline const char* FieldName(Slot slot)
    {
        static const char* const names[] = {
#define AGENTLOL_BIND_FIELD(slot, id, label, member) "hotkey." id,
            AGENTLOL_BINDS(AGENTLOL_BIND_FIELD)
#undef AGENTLOL_BIND_FIELD
        };
        return (slot >= 0 && slot < Count) ? names[slot] : "";
    }
}

// AGENTLOL_BINDS stays defined on purpose: Config.cpp expands it once more
// to map slots to AppConfig fields (FeatureForSlot).
