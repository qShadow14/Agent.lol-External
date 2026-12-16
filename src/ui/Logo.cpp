#include "Logo.hpp"
#include "Theme.hpp"

#include <vector>

namespace UI
{
    namespace
    {
        // SVG path subpaths (viewBox 128x128), transform:
        // translate(64 64) scale(0.1732) translate(-376 -290)
        const ImVec2 kSub1[] = { {230,68}, {298,78}, {188,515}, {122,507} };
        const ImVec2 kSub2[] = { {330,68}, {402,80}, {290,517}, {224,507} };
        const ImVec2 kSub3[] = { {455,65}, {524,65}, {630,508}, {565,515},
                                 {537,412}, {442,412}, {415,517}, {347,507} };
        const ImVec2 kCounter[] = { {489,232}, {456,352}, {522,352} }; // even-odd hole

        ImVec2 MapPoint(const ImVec2& svg, ImVec2 min, float size)
        {
            float x = 64.0f + (svg.x - 376.0f) * 0.1732f;
            float y = 64.0f + (svg.y - 290.0f) * 0.1732f;
            float s = size / 128.0f;
            return { min.x + x * s, min.y + y * s };
        }

        template <size_t N>
        void FillPoly(ImDrawList* dl, const ImVec2 (&pts)[N], ImVec2 min, float size, ImU32 col)
        {
            ImVec2 mapped[N];
            for (size_t i = 0; i < N; ++i)
                mapped[i] = MapPoint(pts[i], min, size);
            dl->AddConcavePolyFilled(mapped, (int)N, col);
        }
    }

    void DrawLogo(ImVec2 min, float size, float alpha)
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const Theme::Palette& p = Theme::GetPalette();
        float rounding = size * 0.22f; // SVG rect rx=28/128

        auto withA = [](ImU32 c, float a) {
            ImVec4 v = ImGui::ColorConvertU32ToFloat4(c);
            v.w *= a;
            return ImGui::ColorConvertFloat4ToU32(v);
        };

        // Tile background (#161616 in the SVG) + hairline border for definition.
        dl->AddRectFilled(min, min + ImVec2(size, size), withA(0xFF161616, alpha), rounding);
        dl->AddRect(min, min + ImVec2(size, size), withA(p.border, alpha * 0.7f), rounding);

        ImU32 glyph = withA(0xFFFFFFFF, alpha);
        FillPoly(dl, kSub1, min, size, glyph);
        FillPoly(dl, kSub2, min, size, glyph);
        FillPoly(dl, kSub3, min, size, glyph);
        // Punch the counter triangle back to the tile colour (even-odd rule).
        FillPoly(dl, kCounter, min, size, withA(0xFF161616, alpha));
    }
}
