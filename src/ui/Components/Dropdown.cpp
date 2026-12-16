#include "ComponentsInternal.hpp"

namespace UI
{
    namespace
    {
        // Shared header box for single & multi dropdowns. Returns true when clicked.
        bool DropdownHeader(const char* label, const char* currentText, ImGuiID id, bool enabled, ImRect& outRect)
        {
            const Theme::Palette& p = Internal::Pal();
            float availW = ImGui::GetContentRegionAvail().x;

            // Label line.
            ImVec2 pos = ImGui::GetCursorScreenPos();
            float labelH = Internal::RowH(20.0f);
            ImDrawList* dl = ImGui::GetWindowDrawList();
            float y = pos.y + (labelH - ImGui::GetTextLineHeight()) * 0.5f;
            dl->AddText(ImVec2(pos.x, y), enabled ? p.text : p.textDisabled, label);
            ImGui::Dummy(ImVec2(availW, labelH));

            // Box.
            float boxH = Internal::RowH(28.0f);
            ImVec2 boxPos = ImGui::GetCursorScreenPos();
            outRect = ImRect(boxPos, boxPos + ImVec2(availW, boxH));
            InvisibleButtonId(ImGui::GetID((id ^ 0xD101)), outRect.GetSize());
            bool clicked = enabled && ImGui::IsItemClicked(ImGuiMouseButton_Left);
            bool hovered = enabled && ImGui::IsItemHovered();

            float hov = Anim::GetBoolProgress(id ^ 0xC7A1, hovered, 14.0f);
            ImU32 bg = Internal::LerpU32(p.elevatedBg, p.hoverBg, hov);
            if (!enabled)
                bg = Internal::WithAlpha(bg, 0.55f);
            dl->AddRectFilled(outRect.Min, outRect.Max, bg, 6.0f);
            dl->AddRect(outRect.Min, outRect.Max, Internal::WithAlpha(p.border, enabled ? 1.0f : 0.5f), 6.0f);

            // Current value text (secondary -> white on hover).
            ImVec2 ts = ImGui::CalcTextSize(currentText);
            dl->AddText(ImVec2(outRect.Min.x + 10.0f, outRect.Min.y + (boxH - ts.y) * 0.5f),
                        Internal::LerpU32(p.textSecondary, p.text, hov),
                        enabled ? currentText : "");

            // Chevron rotates based on popup open progress (tracked by caller via window state).
            bool popupOpen = ImGui::IsPopupOpen((id ^ 0xD101), ImGuiPopupFlags_None);
            float rot = Anim::GetBoolProgress(id ^ 0x5E17, popupOpen, 14.0f);
            float cx = outRect.Max.x - 16.0f;
            float cy = outRect.Min.y + boxH * 0.5f;
            float s = 3.4f;
            float a = rot * 3.14159f; // 0 = pointing down, PI = pointing up
            ImVec2 p1(cx - s * std::cos(a * 0.18f), cy - s * 0.8f + rot * 1.6f);
            ImVec2 p2(cx, cy + s * 0.8f - rot * 1.6f);
            ImVec2 p3(cx + s * std::cos(a * 0.18f), cy - s * 0.8f + rot * 1.6f);
            (void)p1; (void)p3;
            dl->AddLine(ImVec2(cx - s, cy - s * 0.55f + rot * s * 1.1f), ImVec2(cx, cy + s * 0.55f - rot * s * 1.1f),
                        Internal::WithAlpha(p.textSecondary, enabled ? 1.0f : 0.5f), 1.5f);
            dl->AddLine(ImVec2(cx, cy + s * 0.55f - rot * s * 1.1f), ImVec2(cx + s, cy - s * 0.55f + rot * s * 1.1f),
                        Internal::WithAlpha(p.textSecondary, enabled ? 1.0f : 0.5f), 1.5f);
            (void)p2;
            return clicked;
        }

        // Opens the popup positioned under `anchor` with a subtle slide entrance.
        bool BeginDropdownPopup(ImGuiID id, const ImRect& anchor, float width, float height)
        {
            bool isOpen = ImGui::IsPopupOpen((id ^ 0xD101), ImGuiPopupFlags_None);
            float prog = Anim::GetBoolProgress(id ^ 0xA11CE, isOpen, 16.0f);
            ImGui::SetNextWindowPos(ImVec2(anchor.Min.x, anchor.Max.y + 4.0f - (1.0f - prog) * 4.0f));
            ImGui::SetNextWindowSize(ImVec2(width, height));
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6, 6));
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(6, 2));
            // BeginPopupEx does NOT imply NoTitleBar (unlike BeginPopup) - always
            // pass it explicitly or the popup gets ImGui's default title bar.
            bool open = ImGui::BeginPopupEx((id ^ 0xD101),
                ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoSavedSettings);
            ImGui::PopStyleVar(2);
            return open;
        }
    }

    bool Dropdown(const char* label, int* value, const std::vector<const char*>& options,
                  const char* desc, bool enabled)
    {
        ImGuiID id = ImGui::GetID(label);
        const char* current = (*value >= 0 && *value < (int)options.size()) ? options[*value] : "—";
        if (!enabled)
            current = "—";

        ImRect box;
        bool clicked = DropdownHeader(label, current, id, enabled, box);
        bool changed = false;

        if (clicked)
        {
            if (ImGui::IsPopupOpen((id ^ 0xD101), ImGuiPopupFlags_None))
                ImGui::CloseCurrentPopup();
            else
            {
                Anim::SetFloat(id ^ 0xFADE, 0.0f);
                Anim::SetFloat(id ^ 0xA11CE, 0.0f);
                ImGui::OpenPopupEx((id ^ 0xD101));
            }
        }

        float popH = (float)options.size() * 28.0f + 8.0f;
        if (BeginDropdownPopup(id, box, box.GetWidth(), popH))
        {
            const Theme::Palette& p = Internal::Pal();
            for (int i = 0; i < (int)options.size(); ++i)
            {
                bool selected = (i == *value);
                ImVec2 rowPos = ImGui::GetCursorScreenPos();
                float rowH = 28.0f;
                float availW = ImGui::GetContentRegionAvail().x;
                ImRect row(rowPos, rowPos + ImVec2(availW, rowH));
                InvisibleButtonId(ImGui::GetID(i + 7919), row.GetSize());
                bool hov = ImGui::IsItemHovered();
                float hovA = Anim::GetBoolProgress(id ^ (0x1000 + i * 131), hov, 16.0f);
                float selA = Anim::GetBoolProgress(id ^ (0x2000 + i * 137), selected, 16.0f);
                ImDrawList* dl = ImGui::GetWindowDrawList();

                // Rounded hover / selection wash.
                float wash = std::max(hovA * 0.06f, selA * 0.10f);
                if (wash > 0.003f)
                    dl->AddRectFilled(row.Min + ImVec2(0, 1), row.Max - ImVec2(0, 1),
                                      Internal::WithAlpha(0xFFFFFF, wash), 5.0f);
                // Left accent for the selected entry.
                if (selA > 0.01f)
                    dl->AddRectFilled(ImVec2(row.Min.x + 1.0f, row.Min.y + 7.0f),
                                      ImVec2(row.Min.x + 3.0f, row.Max.y - 7.0f),
                                      Internal::WithAlpha(p.text, selA), 1.0f);

                ImVec2 ts = ImGui::CalcTextSize(options[i]);
                dl->AddText(ImVec2(row.Min.x + 11.0f, row.Min.y + (rowH - ts.y) * 0.5f),
                            Internal::LerpU32(p.textSecondary, p.text, selA), options[i]);

                // Animated check mark on the selected row.
                if (selA > 0.01f)
                {
                    float cx = row.Max.x - 14.0f, cy = row.Min.y + rowH * 0.5f;
                    float e = Anim::EaseOutCubic(selA);
                    ImU32 chk = Internal::WithAlpha(p.text, selA);
                    dl->AddLine(ImVec2(cx - 4.0f * e, cy + 0.0f), ImVec2(cx - 1.5f * e, cy + 2.5f * e), chk, 1.6f);
                    dl->AddLine(ImVec2(cx - 1.5f * e, cy + 2.5f * e), ImVec2(cx + 4.0f * e, cy - 3.0f * e), chk, 1.6f);
                }

                if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
                {
                    if (*value != i)
                    {
                        *value = i;
                        changed = true;
                    }
                    ImGui::CloseCurrentPopup();
                }
            }
            ImGui::EndPopup();
        }

        if (desc && *desc)
            Tooltip(desc);
        return changed;
    }

    bool MultiDropdown(const char* label, uint32_t* mask, const std::vector<const char*>& options,
                       const char* desc, bool enabled)
    {
        ImGuiID id = ImGui::GetID(label);

        int count = 0;
        std::string summary;
        for (int i = 0; i < (int)options.size(); ++i)
            if (*mask & (1u << i))
            {
                ++count;
                if (summary.empty())
                    summary = options[i];
            }
        if (count > 1)
            summary += " +" + std::to_string(count - 1);
        if (count == 0)
            summary = "None";
        if (!enabled)
            summary = "—";

        ImRect box;
        bool clicked = DropdownHeader(label, summary.c_str(), id, enabled, box);
        bool changed = false;

        if (clicked)
        {
            if (ImGui::IsPopupOpen((id ^ 0xD101), ImGuiPopupFlags_None))
                ImGui::CloseCurrentPopup();
            else
            {
                Anim::SetFloat(id ^ 0xFADE, 0.0f);
                ImGui::OpenPopupEx((id ^ 0xD101));
            }
        }

        float popH = (float)options.size() * 28.0f + 8.0f;
        if (BeginDropdownPopup(id, box, box.GetWidth(), popH))
        {
            const Theme::Palette& p = Internal::Pal();
            for (int i = 0; i < (int)options.size(); ++i)
            {
                bool on = (*mask & (1u << i)) != 0;
                ImVec2 rowPos = ImGui::GetCursorScreenPos();
                float rowH = 28.0f;
                float availW = ImGui::GetContentRegionAvail().x;
                ImRect row(rowPos, rowPos + ImVec2(availW, rowH));
                InvisibleButtonId(ImGui::GetID(i + 104729), row.GetSize());
                bool hov = ImGui::IsItemHovered();
                float hovA = Anim::GetBoolProgress(id ^ (0x2000 + i * 137), hov, 16.0f);
                ImDrawList* dl = ImGui::GetWindowDrawList();
                if (hovA > 0.01f)
                    dl->AddRectFilled(row.Min, row.Max, Internal::WithAlpha(0xFFFFFF, 0.05f * hovA), 5.0f);

                // Mini checkbox.
                float cb = 15.0f;
                ImRect cbRect(ImVec2(row.Min.x + 8.0f, row.Min.y + (rowH - cb) * 0.5f),
                              ImVec2(row.Min.x + 8.0f + cb, row.Min.y + (rowH + cb) * 0.5f));
                float prog = Anim::GetBoolProgress(id ^ (0x3000 + i * 139), on, 16.0f);
                dl->AddRectFilled(cbRect.Min, cbRect.Max, Internal::LerpU32(0x222222, 0xFFFFFF, prog), 4.0f);
                dl->AddRect(cbRect.Min, cbRect.Max, Internal::LerpU32(p.border, 0xFFFFFF, prog), 4.0f);
                if (prog > 0.5f)
                {
                    float cx = (cbRect.Min.x + cbRect.Max.x) * 0.5f;
                    float cy = (cbRect.Min.y + cbRect.Max.y) * 0.5f;
                    dl->AddLine(ImVec2(cx - 3.5f, cy + 0.5f), ImVec2(cx - 1.0f, cy + 3.0f), 0xFF111111, 1.6f);
                    dl->AddLine(ImVec2(cx - 1.0f, cy + 3.0f), ImVec2(cx + 3.5f, cy - 3.0f), 0xFF111111, 1.6f);
                }

                ImVec2 ts = ImGui::CalcTextSize(options[i]);
                dl->AddText(ImVec2(cbRect.Max.x + 8.0f, row.Min.y + (rowH - ts.y) * 0.5f),
                            on ? p.text : p.textSecondary, options[i]);

                if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
                {
                    *mask ^= (1u << i);
                    changed = true;
                }
            }
            ImGui::EndPopup();
        }

        if (desc && *desc)
            Tooltip(desc);
        return changed;
    }
}
