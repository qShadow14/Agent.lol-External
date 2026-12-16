#include "ComponentsInternal.hpp"

#include <algorithm>

namespace UI
{
    namespace
    {
        struct TabState
        {
            bool        twoColumns = true;
            bool        inSecondColumn = false;
            float       offsetY = 0.0f;
            float       columnWidth = 0.0f;
            ImVec2      columnStart = ImVec2(0, 0);
            std::string id;
        };
        TabState g_tab;
    }

    bool BeginTab(const char* id, bool twoColumns)
    {
        g_tab = TabState{};
        g_tab.id = id ? id : "";
        g_tab.twoColumns = twoColumns;
        g_tab.offsetY = Anim::TabOffsetY();

        // One alpha style var for the whole page; popped in EndTab.
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * Anim::TabAlpha());

        ImVec2 avail = ImGui::GetContentRegionAvail();
        float gap = 12.0f;
        float colW = twoColumns ? (avail.x - gap) * 0.5f : avail.x;
        g_tab.columnWidth = colW;
        g_tab.columnStart = ImGui::GetCursorPos();

        char buf[256];
        std::snprintf(buf, sizeof(buf), "%s##colL", g_tab.id.c_str());
        bool open = ImGui::BeginChild(buf, ImVec2(colW, 0), ImGuiChildFlags_None,
                                      ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoFocusOnAppearing);
        if (open && g_tab.offsetY > 0.01f)
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + g_tab.offsetY);
        return open;
    }

    void NextColumn()
    {
        if (!g_tab.twoColumns || g_tab.inSecondColumn)
            return;
        ImGui::EndChild();
        g_tab.inSecondColumn = true;

        // Place the second column explicitly: SameLine() after a full-height
        // child is unreliable (the child's line can span the whole window).
        ImGui::SetCursorPos(ImVec2(g_tab.columnStart.x + g_tab.columnWidth + 12.0f,
                                  g_tab.columnStart.y));
        char buf[256];
        std::snprintf(buf, sizeof(buf), "%s##colR", g_tab.id.c_str());
        ImGui::BeginChild(buf, ImVec2(g_tab.columnWidth, 0), ImGuiChildFlags_None,
                          ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoFocusOnAppearing);
        if (g_tab.offsetY > 0.01f)
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + g_tab.offsetY);
    }

    void EndTab()
    {
        ImGui::EndChild();
        ImGui::PopStyleVar(1); // alpha pushed in BeginTab
        g_tab = TabState{};
    }

    bool BeginSection(const char* title, const char* desc)
    {
        const Theme::Palette& p = Internal::Pal();
        float availW = ImGui::GetContentRegionAvail().x;

        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::ColorConvertU32ToFloat4(p.panelBg));
        ImGui::PushStyleColor(ImGuiCol_Border, ImGui::ColorConvertU32ToFloat4(p.border));
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, Theme::kPanelRounding);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12, 10));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8, 7));

        char buf[256];
        std::snprintf(buf, sizeof(buf), "%s##sec", title ? title : "section");
        bool open = ImGui::BeginChild(buf, ImVec2(availW, 0),
                                      ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_Borders);

        if (open)
        {
            ImVec2 pos = ImGui::GetCursorScreenPos();
            ImDrawList* dl = ImGui::GetWindowDrawList();

            ImFont* titleFont = Theme::FontSemibold ? Theme::FontSemibold : ImGui::GetFont();
            float titleH = titleFont->FontSize;
            ImGui::PushFont(titleFont);
            dl->AddText(ImVec2(pos.x, pos.y), p.text, title);
            ImGui::PopFont();

            float headerH = titleH;
            if (desc && *desc)
            {
                ImFont* smallFont = Theme::FontSmall ? Theme::FontSmall : ImGui::GetFont();
                float descY = pos.y + titleH + 3.0f;
                dl->AddText(ImVec2(pos.x, descY), p.textSecondary, desc);
                headerH = descY + smallFont->FontSize - pos.y;
            }
            ImGui::Dummy(ImVec2(0, headerH));
            ImGui::Spacing();
            Separator();
            ImGui::Spacing();
        }
        return open;
    }

    void EndSection()
    {
        ImGui::EndChild();
        ImGui::PopStyleVar(3);
        ImGui::PopStyleColor(2);
    }

    void Separator()
    {
        const Theme::Palette& p = Internal::Pal();
        ImVec2 pos = ImGui::GetCursorScreenPos();
        float w = ImGui::GetContentRegionAvail().x;
        ImGui::GetWindowDrawList()->AddLine(ImVec2(pos.x, pos.y + 0.5f),
                                            ImVec2(pos.x + w, pos.y + 0.5f), p.border, 1.0f);
        ImGui::Dummy(ImVec2(w, 1.0f));
    }
}
