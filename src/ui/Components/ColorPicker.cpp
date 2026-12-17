#include "ComponentsInternal.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace UI
{
    namespace
    {
        ImU32 HsvU32(float h, float s, float v, float a = 1.0f)
        {
            float r, g, b;
            ImGui::ColorConvertHSVtoRGB(h, s, v, r, g, b);
            return ImGui::ColorConvertFloat4ToU32(ImVec4(r, g, b, a));
        }

        // Distance the rounded-corner silhouette cuts in at `d` px from an edge.
        float CornerInset(float d, float rounding)
        {
            if (d >= rounding)
                return 0.0f;
            float x = rounding - d;
            return rounding - std::sqrt(std::max(0.0f, rounding * rounding - x * x));
        }

        // 1px columns of a rounded rect, colored per column. Renders gradients
        // with clean rounded corners without clip tricks.
        template <typename Fn>
        void GradientColumns(ImDrawList* dl, const ImRect& r, float rounding, Fn colorAt)
        {
            int steps = (int)std::ceil(r.GetWidth());
            for (int i = 0; i < steps; ++i)
            {
                float x = r.Min.x + (float)i;
                float inset = CornerInset(std::min(x - r.Min.x + 0.5f, r.Max.x - x - 0.5f), rounding);
                dl->AddRectFilled(ImVec2(x, r.Min.y + inset), ImVec2(x + 1.0f, r.Max.y - inset),
                                  colorAt((i + 0.5f) / (float)steps));
            }
        }

        // Saturation/value square for a hue: white -> hue across, fading to black down.
        void DrawSvSquare(ImDrawList* dl, const ImRect& r, float hue, float rounding)
        {
            float hr, hg, hb;
            ImGui::ColorConvertHSVtoRGB(hue, 1.0f, 1.0f, hr, hg, hb);
            int steps = (int)std::ceil(r.GetWidth());
            for (int i = 0; i < steps; ++i)
            {
                float t = (i + 0.5f) / (float)steps;
                float x = r.Min.x + (float)i;
                float inset = CornerInset(std::min(x - r.Min.x + 0.5f, r.Max.x - x - 0.5f), rounding);
                ImU32 top = ImGui::ColorConvertFloat4ToU32(ImVec4(1.0f + (hr - 1.0f) * t,
                                                                1.0f + (hg - 1.0f) * t,
                                                                1.0f + (hb - 1.0f) * t, 1.0f));
                dl->AddRectFilledMultiColor(ImVec2(x, r.Min.y + inset), ImVec2(x + 1.0f, r.Max.y - inset),
                                            top, top, IM_COL32(0, 0, 0, 255), IM_COL32(0, 0, 0, 255));
            }
        }

        void DrawHueBar(ImDrawList* dl, const ImRect& r, float rounding)
        {
            GradientColumns(dl, r, rounding, [](float t) { return HsvU32(t, 1.0f, 1.0f); });
        }

        void DrawAlphaBar(ImDrawList* dl, const ImRect& r, float rounding, const float col[4])
        {
            // Checkerboard base so partial alpha reads correctly.
            ImGui::RenderColorRectWithAlphaCheckerboard(dl, r.Min, r.Max, IM_COL32(0, 0, 0, 0),
                                                        5.0f, ImVec2(0, 0), rounding);
            GradientColumns(dl, r, rounding, [&](float t) {
                return ImGui::ColorConvertFloat4ToU32(ImVec4(col[0], col[1], col[2], t));
            });
        }

        // Color swatch over a checkerboard (transparency visible).
        void DrawSwatch(ImDrawList* dl, const ImRect& r, ImU32 col, float rounding)
        {
            ImGui::RenderColorRectWithAlphaCheckerboard(dl, r.Min, r.Max, IM_COL32(0, 0, 0, 0),
                                                        5.0f, ImVec2(0, 0), rounding);
            dl->AddRectFilled(r.Min, r.Max, col, rounding);
        }

        // Small pill marker used on the hue / alpha strips.
        void StripMarker(ImDrawList* dl, float x, const ImRect& r)
        {
            dl->AddRectFilled(ImVec2(x - 2.5f, r.Min.y - 1.5f), ImVec2(x + 2.5f, r.Max.y + 1.5f),
                              IM_COL32(0, 0, 0, 110), 2.0f);
            dl->AddRectFilled(ImVec2(x - 1.5f, r.Min.y - 0.5f), ImVec2(x + 1.5f, r.Max.y + 0.5f),
                              IM_COL32(255, 255, 255, 255), 1.5f);
        }

        // Quick picks: neutrals first, then a hue spread.
        const float kPresets[12][3] = {
            { 1.00f, 1.00f, 1.00f }, { 0.65f, 0.65f, 0.65f }, { 0.30f, 0.30f, 0.30f }, { 0.00f, 0.00f, 0.00f },
            { 1.00f, 0.25f, 0.25f }, { 1.00f, 0.60f, 0.20f }, { 1.00f, 0.90f, 0.25f }, { 0.35f, 0.90f, 0.35f },
            { 0.25f, 0.85f, 0.90f }, { 0.30f, 0.55f, 1.00f }, { 0.70f, 0.40f, 1.00f }, { 1.00f, 0.40f, 0.75f },
        };
    }

    bool ColorPicker(const char* label, float color[4], const char* desc, bool enabled)
    {
        ImGuiID id = ImGui::GetID(label);
        const ImGuiID popupId = id ^ 0xC0101;
        const Theme::Palette& p = Internal::Pal();
        float height = Internal::RowH(30.0f);

        ImRect rect = Internal::BeginRow(id, height);
        bool hovered = enabled && ImGui::IsItemHovered();
        float hov = Anim::GetBoolProgress(id ^ 0x51AB, hovered, 14.0f);
        Internal::DrawHoverWash(rect, hov);

        // Swatch on the right (checkerboard shows through transparency).
        const float swW = 40.0f, swH = 20.0f;
        ImRect swatch(ImVec2(rect.Max.x - swW - 2.0f, rect.Min.y + (height - swH) * 0.5f),
                      ImVec2(rect.Max.x - 2.0f, rect.Min.y + (height + swH) * 0.5f));

        ImDrawList* dl = ImGui::GetWindowDrawList();
        auto to255 = [](float v) { return (int)(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
        ImU32 col = ImGui::ColorConvertFloat4ToU32({ color[0], color[1], color[2], color[3] });
        DrawSwatch(dl, swatch, enabled ? col : Internal::WithAlpha(col, 0.55f), 5.0f);
        dl->AddRect(swatch.Min, swatch.Max,
                    Internal::LerpU32(p.border, 0xFFFFFF, hov * 0.35f), 5.0f);

        ImRect labelRect(rect.Min, ImVec2(swatch.Min.x - 8.0f, rect.Max.y));
        Internal::DrawLabel(label, labelRect, enabled);

        // Exact value readout, right-aligned before the swatch.
        char hex[16];
        if (color[3] < 0.999f)
            std::snprintf(hex, sizeof(hex), "#%02X%02X%02X%02X",
                          to255(color[0]), to255(color[1]), to255(color[2]), to255(color[3]));
        else
            std::snprintf(hex, sizeof(hex), "#%02X%02X%02X",
                          to255(color[0]), to255(color[1]), to255(color[2]));
        ImFont* small = Theme::FontSmall ? Theme::FontSmall : ImGui::GetFont();
        float tw = small->CalcTextSizeA(small->FontSize, 1000.0f, 0.0f, hex).x;
        dl->AddText(small, small->FontSize,
                    ImVec2(swatch.Min.x - 8.0f - tw, rect.Min.y + (height - small->FontSize) * 0.5f),
                    enabled ? p.textSecondary : p.textDisabled, hex);

        // --- Picker popup geometry -------------------------------------------
        const float pad = 10.0f, contentW = 244.0f;
        const float svH = 140.0f, barH = 12.0f, previewH = 22.0f, presetH = 16.0f;
        const float presetGap = 5.0f, hexRowH = 20.0f;
        const float contentH = svH + 8 + barH + 6 + barH + 10 + previewH + 8 +
                               (presetH * 2.0f + presetGap) + 8 + hexRowH;
        const float popW = contentW + pad * 2.0f, popH = contentH + pad * 2.0f;

        static ImGuiID hsvOwner = 0;
        static float hsH = 0.0f, hsS = 0.0f, hsV = 1.0f;
        static float before[4] = { 1, 1, 1, 1 };
        static double copiedAt = -100.0;

        bool changed = false;

        if (enabled && ImGui::IsItemClicked(ImGuiMouseButton_Left))
        {
            if (ImGui::IsPopupOpen(popupId, ImGuiPopupFlags_None))
                ImGui::CloseCurrentPopup();
            else
            {
                for (int i = 0; i < 4; ++i)
                    before[i] = color[i];
                // Anchor under the swatch, flipping above the row and clamping
                // when the popup would leave the app window.
                ImGuiViewport* vp = ImGui::GetMainViewport();
                float px = swatch.Max.x - popW;
                float py = swatch.Max.y + 4.0f;
                if (py + popH > vp->Pos.y + vp->Size.y - 8.0f)
                    py = rect.Min.y - popH - 4.0f;
                px = std::clamp(px, vp->Pos.x + 8.0f, vp->Pos.x + vp->Size.x - popW - 8.0f);
                py = std::max(py, vp->Pos.y + 8.0f);
                ImGui::SetNextWindowPos(ImVec2(px, py));
                ImGui::OpenPopupEx(popupId);
            }
        }

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(pad, pad));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
        bool open = ImGui::BeginPopupEx(popupId,
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize);
        ImGui::PopStyleVar(2);

        if (open)
        {
            ImDrawList* pdl = ImGui::GetWindowDrawList();
            const ImVec2 origin = ImGui::GetCursorScreenPos();

            if (hsvOwner != popupId)
            {
                hsvOwner = popupId;
                ImGui::ColorConvertRGBtoHSV(color[0], color[1], color[2], hsH, hsS, hsV);
            }

            auto writeHsv = [&]()
            {
                float r, g, b;
                ImGui::ColorConvertHSVtoRGB(hsH, hsS, hsV, r, g, b);
                if (r != color[0] || g != color[1] || b != color[2])
                {
                    color[0] = r;
                    color[1] = g;
                    color[2] = b;
                    changed = true;
                }
            };

            // Saturation / value square.
            ImVec2 sqPos = ImGui::GetCursorScreenPos();
            ImRect sq(sqPos, sqPos + ImVec2(contentW, svH));
            InvisibleButtonId(popupId ^ 0x100, sq.GetSize());
            if (ImGui::IsItemActive())
            {
                ImVec2 m = ImGui::GetIO().MousePos;
                hsS = std::clamp((m.x - sq.Min.x) / sq.GetWidth(), 0.0f, 1.0f);
                hsV = 1.0f - std::clamp((m.y - sq.Min.y) / sq.GetHeight(), 0.0f, 1.0f);
                writeHsv();
            }
            DrawSvSquare(pdl, sq, hsH, 6.0f);
            pdl->AddRect(sq.Min, sq.Max, p.border, 6.0f);
            {
                ImVec2 c(sq.Min.x + hsS * sq.GetWidth(), sq.Min.y + (1.0f - hsV) * sq.GetHeight());
                pdl->AddCircle(c, 6.5f, IM_COL32(0, 0, 0, 120), 24, 3.0f);
                pdl->AddCircle(c, 6.0f, IM_COL32(255, 255, 255, 245), 24, 1.5f);
            }

            ImGui::Dummy(ImVec2(0, 8));

            // Hue strip.
            ImVec2 huePos = ImGui::GetCursorScreenPos();
            ImRect hue(huePos, huePos + ImVec2(contentW, barH));
            InvisibleButtonId(popupId ^ 0x200, hue.GetSize());
            if (ImGui::IsItemActive())
            {
                float t = (ImGui::GetIO().MousePos.x - hue.Min.x) / hue.GetWidth();
                hsH = std::clamp(t, 0.0f, 0.999f);
                writeHsv();
            }
            DrawHueBar(pdl, hue, barH * 0.5f);
            pdl->AddRect(hue.Min, hue.Max, p.border, barH * 0.5f);
            StripMarker(pdl, hue.Min.x + hsH * hue.GetWidth(), hue);

            ImGui::Dummy(ImVec2(0, 6));

            // Alpha strip.
            ImVec2 alphaPos = ImGui::GetCursorScreenPos();
            ImRect alphaR(alphaPos, alphaPos + ImVec2(contentW, barH));
            InvisibleButtonId(popupId ^ 0x300, alphaR.GetSize());
            if (ImGui::IsItemActive())
            {
                float a = std::clamp((ImGui::GetIO().MousePos.x - alphaR.Min.x) / alphaR.GetWidth(), 0.0f, 1.0f);
                if (a != color[3])
                {
                    color[3] = a;
                    changed = true;
                }
            }
            DrawAlphaBar(pdl, alphaR, barH * 0.5f, color);
            pdl->AddRect(alphaR.Min, alphaR.Max, p.border, barH * 0.5f);
            StripMarker(pdl, alphaR.Min.x + color[3] * alphaR.GetWidth(), alphaR);

            ImGui::Dummy(ImVec2(0, 10));

            // Before / after preview.
            ImVec2 pvPos = ImGui::GetCursorScreenPos();
            ImGui::Dummy(ImVec2(contentW, previewH));
            float halfW = (contentW - 6.0f) * 0.5f;
            ImRect oldR(pvPos, pvPos + ImVec2(halfW, previewH));
            ImRect newR(ImVec2(pvPos.x + halfW + 6.0f, pvPos.y),
                        ImVec2(pvPos.x + contentW, pvPos.y + previewH));
            DrawSwatch(pdl, oldR, ImGui::ColorConvertFloat4ToU32(
                { before[0], before[1], before[2], before[3] }), 5.0f);
            DrawSwatch(pdl, newR, ImGui::ColorConvertFloat4ToU32(
                { color[0], color[1], color[2], color[3] }), 5.0f);
            pdl->AddRect(oldR.Min, oldR.Max, p.border, 5.0f);
            pdl->AddRect(newR.Min, newR.Max, p.border, 5.0f);

            ImGui::Dummy(ImVec2(0, 8));

            // Preset swatches.
            ImVec2 prOrigin = ImGui::GetCursorScreenPos();
            float cellW = (contentW - presetGap * 5.0f) / 6.0f;
            for (int i = 0; i < 12; ++i)
            {
                ImVec2 cpos(prOrigin.x + (i % 6) * (cellW + presetGap),
                            prOrigin.y + (i / 6) * (presetH + presetGap));
                ImGui::SetCursorScreenPos(cpos);
                InvisibleButtonId(popupId ^ (0x9000 + i), ImVec2(cellW, presetH));
                bool pHov = ImGui::IsItemHovered();
                float pProg = Anim::GetBoolProgress(popupId ^ (0xA000 + i), pHov, 18.0f);
                ImRect cr(cpos, cpos + ImVec2(cellW, presetH));
                pdl->AddRectFilled(cr.Min, cr.Max, ImGui::ColorConvertFloat4ToU32(
                    { kPresets[i][0], kPresets[i][1], kPresets[i][2], 1.0f }), 4.0f);
                pdl->AddRect(cr.Min, cr.Max,
                             Internal::LerpU32(p.border, 0xFFFFFF, pProg), 4.0f, 0, 1.0f + pProg * 0.5f);
                if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
                {
                    color[0] = kPresets[i][0];
                    color[1] = kPresets[i][1];
                    color[2] = kPresets[i][2];
                    color[3] = 1.0f;
                    ImGui::ColorConvertRGBtoHSV(color[0], color[1], color[2], hsH, hsS, hsV);
                    changed = true;
                }
            }
            ImGui::SetCursorScreenPos(ImVec2(prOrigin.x, prOrigin.y + presetH * 2.0f + presetGap));

            ImGui::Dummy(ImVec2(0, 8));

            // Hex readout + copy chip.
            ImVec2 hexPos = ImGui::GetCursorScreenPos();
            ImGui::Dummy(ImVec2(contentW, hexRowH));

            char hexNow[16];
            if (color[3] < 0.999f)
                std::snprintf(hexNow, sizeof(hexNow), "#%02X%02X%02X%02X",
                              to255(color[0]), to255(color[1]), to255(color[2]), to255(color[3]));
            else
                std::snprintf(hexNow, sizeof(hexNow), "#%02X%02X%02X",
                              to255(color[0]), to255(color[1]), to255(color[2]));

            pdl->AddText(small, small->FontSize,
                         ImVec2(hexPos.x, hexPos.y + (hexRowH - small->FontSize) * 0.5f),
                         p.textSecondary, hexNow);

            ImRect copyR(ImVec2(hexPos.x + contentW - 64.0f, hexPos.y),
                         ImVec2(hexPos.x + contentW, hexPos.y + hexRowH));
            ImGui::SetCursorScreenPos(copyR.Min);
            InvisibleButtonId(popupId ^ 0xB000, copyR.GetSize());
            bool cHov = ImGui::IsItemHovered();
            float cProg = Anim::GetBoolProgress(popupId ^ 0xB001, cHov, 18.0f);
            pdl->AddRectFilled(copyR.Min, copyR.Max,
                               Internal::LerpU32(p.elevatedBg, p.hoverBg, cProg), 5.0f);
            pdl->AddRect(copyR.Min, copyR.Max,
                         Internal::LerpU32(p.border, 0xFFFFFF, cProg * 0.4f), 5.0f);
            const char* copyLabel = (ImGui::GetTime() - copiedAt < 1.2) ? "Copied" : "Copy";
            ImVec2 cts = small->CalcTextSizeA(small->FontSize, 1000.0f, 0.0f, copyLabel);
            pdl->AddText(small, small->FontSize,
                         ImVec2(copyR.Min.x + (copyR.GetWidth() - cts.x) * 0.5f,
                                copyR.Min.y + (hexRowH - small->FontSize) * 0.5f),
                         Internal::LerpU32(p.textSecondary, p.text, cProg), copyLabel);
            if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
            {
                ImGui::SetClipboardText(hexNow);
                copiedAt = ImGui::GetTime();
            }

            ImGui::SetCursorScreenPos(ImVec2(origin.x, origin.y + contentH));
            ImGui::EndPopup();
        }
        else if (hsvOwner == popupId)
            hsvOwner = 0;

        if (desc && *desc)
            Tooltip(desc);
        return changed;
    }
}
