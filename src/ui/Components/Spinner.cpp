#include "ComponentsInternal.hpp"

namespace UI
{
    void DrawSpinner(ImDrawList* dl, ImVec2 center, float radius, float alpha)
    {
        if (!dl || radius <= 0.0f || alpha <= 0.0f)
            return;

        const Theme::Palette& p = Theme::GetPalette();
        const int segments = 28;
        const float span = 5.4f; // ~310 degrees of visible arc
        const float rotation = (float)ImGui::GetTime() * 4.2f;

        for (int i = 0; i < segments; ++i)
        {
            float k0 = i / (float)segments;
            float k1 = (i + 1) / (float)segments;
            float a0 = rotation + k0 * span;
            float a1 = rotation + k1 * span;
            // Head is bright, tail fades away - classic loader gradient.
            float fade = k1 * k1;
            ImVec2 p0 = center + ImVec2(std::cos(a0), std::sin(a0)) * radius;
            ImVec2 p1 = center + ImVec2(std::cos(a1), std::sin(a1)) * radius;
            dl->AddLine(p0, p1, Internal::WithAlpha(p.text, alpha * (0.06f + 0.94f * fade)), 2.2f);
        }
    }

    void Spinner(float radius, float alpha)
    {
        ImVec2 center = ImGui::GetCursorScreenPos() + ImVec2(radius, radius);
        DrawSpinner(ImGui::GetWindowDrawList(), center, radius, alpha);
        ImGui::Dummy(ImVec2(radius * 2.0f, radius * 2.0f));
    }
}
