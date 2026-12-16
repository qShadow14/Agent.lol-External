#include "Pages.hpp"
#include "imgui_internal.h"
#include "ui/Components.hpp"
#include "ui/Theme.hpp"

#include <cstdio>
#include <cstring>

namespace
{
    char   g_newName[64] = "";
    char   g_renameBuf[64] = "";
    int    g_renameIndex = -1;
    int    g_confirmDelete = -1;

    void SmallButtonAt(const char* label, float x, float y, float w, const std::function<void()>& fn)
    {
        ImGui::SetCursorScreenPos(ImVec2(x, y));
        UI::Button(label, ImVec2(w, 24.0f), false, fn);
    }
}

void RenderConfigurationsTab(AppConfig& cfg, ConfigManager& configs)
{
    const UI::Theme::Palette& p = UI::Theme::GetPalette();
    UI::BeginTab("configs", false);

    // --- Current -------------------------------------------------------------
    if (UI::BeginSection("Current Configuration", "Changes are kept in memory until you save"))
    {
        ImVec2 pos = ImGui::GetCursorScreenPos();
        if (UI::Theme::FontSemibold)
            ImGui::PushFont(UI::Theme::FontSemibold);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddText(pos, p.text, configs.ActiveName().c_str());
        if (UI::Theme::FontSemibold)
            ImGui::PopFont();
        ImGui::Dummy(ImVec2(0, 20.0f));

        float availW = ImGui::GetContentRegionAvail().x;
        float btnW = (availW - 8.0f) * 0.5f;
        if (UI::Button("Save Configuration", ImVec2(btnW, 32.0f), true))
        {
            if (configs.SaveActive())
                UI::PushNotification("Configuration saved", "Stored to configs folder.", UI::NotificationType::Success);
            else
                UI::PushNotification("Save failed", "Could not write the config file.", UI::NotificationType::Warning);
        }
        ImGui::SameLine();
        if (UI::Button("Reload from Disk", ImVec2(btnW, 32.0f), false))
        {
            configs.SwitchTo(configs.ActiveIndex());
            cfg.currentTab = 5; // stay on this page
            UI::PushNotification("Reloaded", "Active configuration reloaded from disk.", UI::NotificationType::Info);
        }
    }
    UI::EndSection();

    // --- Create ---------------------------------------------------------------
    if (UI::BeginSection("Create New"))
    {
        float availW = ImGui::GetContentRegionAvail().x;
        float inputW = availW - 118.0f;
        ImGui::SetNextItemWidth(inputW);
        ImGui::InputText("##newCfgName", g_newName, sizeof(g_newName));
        ImGui::SameLine();
        if (UI::Button("Create", ImVec2(110.0f, 24.0f), true))
        {
            std::string name = ConfigManager::SanitizeName(g_newName);
            if (configs.Create(name))
            {
                cfg.currentTab = 5;
                std::snprintf(g_newName, sizeof(g_newName), "");
                UI::PushNotification("Configuration created", ("'" + name + "' is now active.").c_str(), UI::NotificationType::Success);
            }
            else
            {
                UI::PushNotification("Could not create", "Name is empty or already exists.", UI::NotificationType::Warning);
            }
        }
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(p.textDisabled),
                           "The new configuration starts as a copy of your current settings.");
    }
    UI::EndSection();

    // --- List -------------------------------------------------------------------
    if (UI::BeginSection("Saved Configurations", "Stored in the configs folder next to the exe"))
    {
        float availW = ImGui::GetContentRegionAvail().x;
        const auto& list = configs.Configs();

        for (int i = 0; i < (int)list.size(); ++i)
        {
            const NamedConfig& item = list[i];
            bool isActive = (i == configs.ActiveIndex());
            ImVec2 rowPos = ImGui::GetCursorScreenPos();
            float rowH = 38.0f;

            ImDrawList* dl = ImGui::GetWindowDrawList();
            if (isActive)
                dl->AddRectFilled(rowPos, rowPos + ImVec2(availW, rowH),
                                  ImGui::ColorConvertFloat4ToU32(ImVec4(1, 1, 1, 0.04f)), 7.0f);

            if (g_renameIndex == i)
            {
                // Inline rename editor.
                ImGui::SetCursorScreenPos(rowPos + ImVec2(8.0f, 7.0f));
                ImGui::SetNextItemWidth(220.0f);
                ImGui::InputText("##renameInput", g_renameBuf, sizeof(g_renameBuf));
                ImGui::SameLine();
                float bx = rowPos.x + availW - 8.0f - 64.0f * 2.0f - 8.0f;
                (void)bx;
                ImGui::SetCursorScreenPos(rowPos + ImVec2(availW - 8.0f - 64.0f * 2.0f - 8.0f, 7.0f));
                bool ok = UI::Button("Confirm##r", ImVec2(64.0f, 24.0f), true);
                ImGui::SameLine();
                bool cancel = UI::Button("Cancel##r", ImVec2(64.0f, 24.0f), false);
                if (ok)
                {
                    std::string newName = ConfigManager::SanitizeName(g_renameBuf);
                    if (configs.Rename(i, newName))
                    {
                        cfg.currentTab = 5;
                        UI::PushNotification("Renamed", ("Now called '" + newName + "'.").c_str(), UI::NotificationType::Success);
                    }
                    else
                        UI::PushNotification("Rename failed", "Name is invalid or already in use.", UI::NotificationType::Warning);
                    g_renameIndex = -1;
                }
                if (cancel)
                    g_renameIndex = -1;
            }
            else
            {
                // Name + modified date.
                if (UI::Theme::FontSemibold)
                    ImGui::PushFont(UI::Theme::FontSemibold);
                dl->AddText(rowPos + ImVec2(10.0f, 5.0f), p.text, item.name.c_str());
                if (UI::Theme::FontSemibold)
                    ImGui::PopFont();
                if (UI::Theme::FontSmall)
                    ImGui::PushFont(UI::Theme::FontSmall);
                dl->AddText(rowPos + ImVec2(10.0f, 22.0f), p.textDisabled, item.modified.c_str());
                if (UI::Theme::FontSmall)
                    ImGui::PopFont();

                // Active pill.
                float nameW = ImGui::CalcTextSize(item.name.c_str()).x;
                if (isActive)
                {
                    const char* tag = "ACTIVE";
                    ImVec2 ts = ImGui::CalcTextSize(tag);
                    ImRect pillRect(rowPos + ImVec2(10.0f + nameW + 8.0f, 6.0f),
                                    rowPos + ImVec2(10.0f + nameW + 8.0f + ts.x + 12.0f, 6.0f + ts.y + 5.0f));
                    dl->AddRectFilled(pillRect.Min, pillRect.Max, p.text, 3.0f);
                    dl->AddText(pillRect.Min + ImVec2(6.0f, 2.0f), IM_COL32(10, 10, 10, 255), tag);
                }

                // Action buttons (right aligned). Labels carry row indices
                // so ImGui IDs stay unique after ## stripping for display.
                char loadLabel[32], renameLabel[32], deleteLabel[32];
                std::snprintf(loadLabel, sizeof(loadLabel), "Load##%d", i);
                std::snprintf(renameLabel, sizeof(renameLabel), "Rename##%d", i);
                std::snprintf(deleteLabel, sizeof(deleteLabel), "Delete##%d", i);

                float y = rowPos.y + 7.0f;
                float x = rowPos.x + availW - 8.0f;
                bool canDelete = list.size() > 1;

                x -= 64.0f;
                if (canDelete)
                {
                    const char* delText = (g_confirmDelete == i) ? deleteLabel : deleteLabel;
                    (void)delText;
                    char delLabel[40];
                    std::snprintf(delLabel, sizeof(delLabel), "%s##del%d", g_confirmDelete == i ? "Confirm?" : "Delete", i);
                    SmallButtonAt(delLabel, x, y, 64.0f, [&]() {
                        if (g_confirmDelete == i)
                        {
                            std::string removed = configs.Configs()[i].name;
                            if (configs.Delete(i))
                            {
                                cfg.currentTab = 5;
                                UI::PushNotification("Deleted", ("'" + removed + "' was removed.").c_str(), UI::NotificationType::Info);
                            }
                            g_confirmDelete = -1;
                        }
                        else
                        {
                            g_confirmDelete = i;
                        }
                    });
                }
                x -= 72.0f;
                SmallButtonAt(renameLabel, x, y, 64.0f, [&]() {
                    g_renameIndex = i;
                    g_confirmDelete = -1;
                    std::snprintf(g_renameBuf, sizeof(g_renameBuf), "%s", configs.Configs()[i].name.c_str());
                });
                x -= 62.0f;
                if (!isActive)
                {
                    SmallButtonAt(loadLabel, x, y, 54.0f, [&]() {
                        std::string name = configs.Configs()[i].name;
                        if (configs.SwitchTo(i))
                        {
                            cfg.currentTab = 5;
                            UI::PushNotification("Loaded", ("Now using '" + name + "'.").c_str(), UI::NotificationType::Success);
                        }
                    });
                }
            }

            ImGui::SetCursorScreenPos(rowPos + ImVec2(0, rowH));
            ImGui::Dummy(ImVec2(availW, 0.0f));
            ImGui::SetCursorScreenPos(rowPos + ImVec2(0, rowH + 4.0f));
            if (i + 1 < (int)list.size())
            {
                UI::Separator();
                ImGui::Spacing();
            }
        }

        if (list.empty())
            ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(p.textSecondary), "No saved configurations yet.");
    }
    UI::EndSection();

    UI::EndTab();
}
