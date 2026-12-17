#pragma once

#include "imgui.h"
#include <unordered_map>

// Centralized animation engine.
// Every interactive element animates through this system so durations and
// easing stay consistent across the whole interface. Animations are
// frame-rate independent exponential damping (no per-widget timers).
namespace UI::Anim
{
    // User preference (Settings > Animations). When disabled, values snap.
    extern bool  Enabled;
    // Global speed multiplier (Settings slider, 0.5 .. 2.0).
    extern float SpeedMultiplier;

    float DeltaTime();

    // Easing helpers (also used for one-shot transitions).
    float EaseOutCubic(float t);
    float EaseInOutCubic(float t);
    float EaseOutBack(float t); // subtle overshoot, used sparingly

    // Damped approach of `current` toward `target`.
    // speed ~ 10-20 gives snappy UI motion at 60fps+.
    float Damp(float current, float target, float speed, float dt = -1.0f);
    ImVec4 DampColor(const ImVec4& current, const ImVec4& target, float speed, float dt = -1.0f);

    // Per-widget animated values, keyed by ImGui ID.
    // First call initializes to `initial` (defaults to target when omitted).
    float GetFloat(ImGuiID id, float target, float speed, float initial = -1.0f);
    void  SetFloat(ImGuiID id, float value);
    void  ResetFloat(ImGuiID id);

    // Boolean progress: 0 -> 1 when on, 1 -> 0 when off (stateful per ID).
    float GetBoolProgress(ImGuiID id, bool on, float speed);

    // --- Tab transition state ---------------------------------------------
    // Tracks the fade/slide used when switching pages.
    void  NotifyTabChanged();
    float TabProgress();      // 0..1 progress of current tab entrance
    float TabAlpha();         // eased alpha for content
    float TabOffsetY();       // eased vertical drift for content

    // --- Window entrance ----------------------------------------------------
    float WindowAlpha();      // startup fade-in

    // --- Scroll animation ----------------------------------------------------
    // Smoothly eased scrolling for every scrollable window: the scroll
    // offset (and the scrollbar thumb drawn from it) damps toward the
    // requested position instead of jumping. Call once per frame after
    // ImGui::NewFrame() (so input targets exist) and before the windows
    // are begun. Honors Enabled / SpeedMultiplier and hands control back
    // to ImGui when the animation settles or the scrollbar is dragged.
    void UpdateScrollAnimations();
}
