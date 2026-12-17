#include "Animation.hpp"
#include "imgui_internal.h"

#include <algorithm>
#include <cmath>

namespace UI::Anim
{
    bool  Enabled = true;
    float SpeedMultiplier = 1.0f;

    namespace
    {
        std::unordered_map<ImGuiID, float> g_values;

        float g_tabElapsed = 10.0f;    // seconds since last tab switch
        float g_windowElapsed = 0.0f;  // seconds since startup
        constexpr float kTabDuration = 0.30f;
        constexpr float kWindowDuration = 0.38f;
        constexpr float kScrollSpeed = 18.0f;

        // Per-window scroll animation state (see UpdateScrollAnimations).
        struct ScrollAnim
        {
            float target = 0.0f;      // scroll position the user asked for
            float lastWritten = 0.0f; // last value pushed via SetScrollY
            bool  active = false;
        };
        std::unordered_map<ImGuiID, ScrollAnim> g_scrolls;
    }

    float DeltaTime()
    {
        float dt = ImGui::GetIO().DeltaTime;
        return dt > 0.0f ? dt : 0.016f;
    }

    float EaseOutCubic(float t)
    {
        t = std::clamp(t, 0.0f, 1.0f);
        float u = 1.0f - t;
        return 1.0f - u * u * u;
    }

    float EaseInOutCubic(float t)
    {
        t = std::clamp(t, 0.0f, 1.0f);
        return t < 0.5f ? 4.0f * t * t * t : 1.0f - std::pow(-2.0f * t + 2.0f, 3.0f) / 2.0f;
    }

    float EaseOutBack(float t)
    {
        t = std::clamp(t, 0.0f, 1.0f);
        constexpr float c1 = 1.70158f;
        constexpr float c3 = c1 + 1.0f;
        float u = t - 1.0f;
        return 1.0f + c3 * u * u * u + c1 * u * u;
    }

    float Damp(float current, float target, float speed, float dt)
    {
        if (!Enabled)
            return target;
        if (dt < 0.0f)
            dt = DeltaTime();
        float k = 1.0f - std::exp(-speed * SpeedMultiplier * dt);
        return current + (target - current) * k;
    }

    ImVec4 DampColor(const ImVec4& current, const ImVec4& target, float speed, float dt)
    {
        return {
            Damp(current.x, target.x, speed, dt),
            Damp(current.y, target.y, speed, dt),
            Damp(current.z, target.z, speed, dt),
            Damp(current.w, target.w, speed, dt)
        };
    }

    float GetFloat(ImGuiID id, float target, float speed, float initial)
    {
        auto it = g_values.find(id);
        if (it == g_values.end())
        {
            float start = (initial >= 0.0f) ? initial : target;
            g_values.emplace(id, start);
            return Enabled ? start : target;
        }
        it->second = Damp(it->second, target, speed);
        return it->second;
    }

    void SetFloat(ImGuiID id, float value) { g_values[id] = value; }
    void ResetFloat(ImGuiID id) { g_values.erase(id); }

    float GetBoolProgress(ImGuiID id, bool on, float speed)
    {
        return GetFloat(id, on ? 1.0f : 0.0f, speed, on ? 1.0f : 0.0f);
    }

    void NotifyTabChanged()
    {
        g_tabElapsed = 0.0f;
    }

    float TabProgress()
    {
        // Advance at most once per frame even if queried several times.
        static int s_lastFrame = -1;
        int frame = ImGui::GetFrameCount();
        if (frame != s_lastFrame)
        {
            s_lastFrame = frame;
            g_tabElapsed += DeltaTime();
        }
        if (!Enabled)
            return 1.0f;
        return std::clamp(g_tabElapsed / kTabDuration, 0.0f, 1.0f);
    }

    float TabAlpha()   { return EaseOutCubic(TabProgress()); }
    float TabOffsetY() { return (1.0f - EaseOutCubic(TabProgress())) * 6.0f; }

    float WindowAlpha()
    {
        static int s_lastFrame = -1;
        int frame = ImGui::GetFrameCount();
        if (frame != s_lastFrame)
        {
            s_lastFrame = frame;
            g_windowElapsed += DeltaTime();
        }
        if (!Enabled)
            return 1.0f;
        return EaseOutCubic(std::clamp(g_windowElapsed / kWindowDuration, 0.0f, 1.0f));
    }

    // --- Scroll animation ---------------------------------------------------
    // Eases each window's scroll (and thus the scrollbar thumb) toward the
    // position the user asked for, instead of jumping there in one frame.
    // See Animation.hpp for the contract.
    void UpdateScrollAnimations()
    {
        ImGuiContext* ctx = ImGui::GetCurrentContext();
        if (!ctx)
            return;

        // Animations off: drop pending scroll animations so ImGui's native
        // (instant) scrolling takes over.
        if (!Enabled)
        {
            for (auto& kv : g_scrolls)
                ResetFloat(kv.first);
            g_scrolls.clear();
            return;
        }

        ImGuiContext& g = *ctx;
        for (ImGuiWindow* w : g.Windows)
        {
            if (!w || w->SkipItems || w->ScrollMax.y <= 0.0f)
                continue;

            auto it = g_scrolls.find(w->ID);
            ScrollAnim* s = (it != g_scrolls.end()) ? &it->second : nullptr;

            // New scroll input (wheel, keyboard, app code) arrives as a
            // scroll target below FLT_MAX. Our own last write can still be
            // sitting there when the window has not begun yet: discard it
            // so it is not mistaken for input.
            float requested = w->ScrollTarget.y;
            if (s && requested < FLT_MAX && requested == s->lastWritten)
            {
                w->ScrollTarget.y = FLT_MAX;
                requested = FLT_MAX;
            }

            if (requested < FLT_MAX)
            {
                // Convert the request to an actual scroll position: ImGui
                // offsets the target by the centering ratio when scrolling
                // an item into view.
                float desired = requested;
                const float centerRatio = w->ScrollTargetCenterRatio.y;
                if (centerRatio > 0.0f)
                {
                    const float decoration = w->DecoOuterSizeY1 + w->DecoInnerSizeY1 + w->DecoOuterSizeY2;
                    desired -= centerRatio * (w->SizeFull.y - decoration);
                }
                if (!s)
                {
                    s = &g_scrolls.emplace(w->ID, ScrollAnim{}).first->second;
                    SetFloat(w->ID, w->Scroll.y); // start from where the window is
                    s->target = desired;
                }
                else
                {
                    // Accumulate the delta instead of replacing the target:
                    // ImGui computes each wheel request from the current
                    // (lagging) scroll position, so replacing would make
                    // fast wheeling feel heavy - each request would only be
                    // one wheel step ahead of the animated position.
                    s->target += desired - w->Scroll.y;
                }
                s->active = true;
            }

            if (!s || !s->active)
                continue;

            // The scrollbar grab moves Scroll directly: hand control back
            // to ImGui when the scroll no longer matches our last write.
            if (requested >= FLT_MAX && std::abs(w->Scroll.y - s->lastWritten) > 2.0f)
            {
                ResetFloat(w->ID);
                g_scrolls.erase(w->ID);
                continue;
            }

            s->target = std::clamp(s->target, 0.0f, w->ScrollMax.y);
            float cur = GetFloat(w->ID, s->target, kScrollSpeed);
            cur = std::clamp(cur, 0.0f, w->ScrollMax.y);
            if (std::abs(cur - s->target) < 0.5f)
            {
                // Close enough: snap and stop animating so ImGui resumes
                // its normal scrolling behavior.
                ImGui::SetScrollY(w, s->target);
                ResetFloat(w->ID);
                g_scrolls.erase(w->ID);
                continue;
            }
            // Cap the travel per frame so a single frame can never jump a
            // huge fraction of the content - the motion stays readable even
            // when the wheel spins fast.
            const float maxStep = std::clamp(w->InnerRect.GetHeight() * 0.08f, 16.0f, 44.0f);
            cur = w->Scroll.y + std::clamp(cur - w->Scroll.y, -maxStep, maxStep);
            ImGui::SetScrollY(w, cur);
            s->lastWritten = cur;
        }
    }
}
