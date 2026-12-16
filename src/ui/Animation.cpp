#include "Animation.hpp"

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
}
