#include "Renderer.hpp"

#include "Animation.hpp"
#include "AuthOverlay.hpp"
#include "Components.hpp"
#include "Logo.hpp"
#include "Navigation.hpp"
#include "Theme.hpp"
#include "pages/Pages.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace
{
    ImU32 WithA(ImU32 c, float a)
    {
        ImVec4 v = ImGui::ColorConvertU32ToFloat4(c);
        v.w *= a;
        return ImGui::ColorConvertFloat4ToU32(v);
    }

    constexpr float topbarHeight = 56.0f;
    constexpr float pageHeaderHeight = 50.0f;

    // Minimal window control button (minimize / close) drawn with the
    // monochrome language. Returns true when clicked.
    bool WindowControl(const char* id, ImVec2 min, bool isClose, const UI::Theme::Palette& p)
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImRect btn(min, min + ImVec2(40.0f, 32.0f));
        ImGui::SetCursorPos(btn.Min);
        ImGui::InvisibleButton(id, btn.GetSize());
        bool hov = ImGui::IsItemHovered();
        float hovP = UI::Anim::GetBoolProgress(ImGui::GetID(id) ^ 0xC105E, hov, 16.0f);

        dl = ImGui::GetWindowDrawList();
        if (hovP > 0.01f)
            dl->AddRectFilled(btn.Min, btn.Max,
                              WithA(0xFFFFFFFF, isClose ? hovP : hovP * 0.12f), 6.0f);

        ImVec2 c = (btn.Min + btn.Max) * 0.5f;
        ImU32 glyph = (isClose && hovP > 0.5f) ? 0xFF0A0A0A : p.textSecondary;
        if (isClose)
        {
            dl->AddLine(c + ImVec2(-4.5f, -4.5f), c + ImVec2(4.5f, 4.5f), glyph, 1.6f);
            dl->AddLine(c + ImVec2(4.5f, -4.5f), c + ImVec2(-4.5f, 4.5f), glyph, 1.6f);
        }
        else
        {
            dl->AddLine(c + ImVec2(-5.0f, 0.0f), c + ImVec2(5.0f, 0.0f), glyph, 1.6f);
        }
        return ImGui::IsItemClicked(ImGuiMouseButton_Left);
    }

    // Startup loader: logo + spinner + wordmark, fading out into the UI.
    void DrawStartupLoader(const UI::Theme::Palette& p)
    {
        static float s_start = -1.0f;
        float now = (float)ImGui::GetTime();
        if (s_start < 0.0f)
            s_start = now;
        float elapsed = now - s_start;
        const float hold = 0.75f, fadeDur = 0.30f;
        float out = std::clamp((elapsed - hold) / fadeDur, 0.0f, 1.0f);
        float overlayA = UI::Anim::Enabled ? (1.0f - out) : 0.0f;
        if (overlayA <= 0.001f)
            return;

        ImDrawList* fg = ImGui::GetForegroundDrawList();
        ImVec2 size = ImGui::GetIO().DisplaySize;
        fg->AddRectFilled(ImVec2(0, 0), size, WithA(p.windowBg, overlayA));

        ImVec2 center(size.x * 0.5f, size.y * 0.5f - 26.0f);
        const float logoSize = 44.0f;
        UI::DrawLogo(center - ImVec2(logoSize * 0.5f, logoSize * 0.5f), logoSize, overlayA);

        UI::DrawSpinner(fg, ImVec2(size.x * 0.5f, center.y + logoSize * 0.5f + 26.0f), 9.0f,
                        overlayA * 0.9f);

        ImFont* logoFont = UI::Theme::FontLogo ? UI::Theme::FontLogo : ImGui::GetFont();
        ImVec2 ts = ImGui::CalcTextSize("agent.lol");
        fg->AddText(logoFont, logoFont->FontSize,
                    ImVec2(size.x * 0.5f - ts.x * 0.5f, center.y + logoSize * 0.5f + 44.0f),
                    WithA(p.text, overlayA * 0.85f), "agent.lol");
    }
}

void Renderer::SyncPreferences()
{
    // Bridge persisted UI preferences into theme/animation globals each frame
    // (cheap assignments; ApplyTheme only runs when the variant changes).
    static int s_appliedTheme = -1;
    if (m_cfg.themeVariant != s_appliedTheme)
    {
        UI::Theme::SetThemeVariant(m_cfg.themeVariant);
        UI::Theme::ApplyTheme();
        s_appliedTheme = m_cfg.themeVariant;
    }
    UI::Anim::Enabled = m_cfg.animationsEnabled;
    UI::Anim::SpeedMultiplier = m_cfg.uiAnimationSpeed;
    float menuScale = m_cfg.menuScale;
    if (menuScale < 0.85f) menuScale = 0.85f;
    if (menuScale > 1.3f)  menuScale = 1.3f;
    // Baseline 1.12 keeps row heights in proportion with the larger fonts.
    UI::Theme::RowScale = menuScale * (m_cfg.compactMode ? 0.98f : 1.12f);
    UI::TooltipsEnabled = m_cfg.tooltipsEnabled;
    UI::NotificationsEnabled = m_cfg.notificationsEnabled;

    // Window-level preferences: real effects on the Win32 window, applied
    // only when they change.
    static int s_appliedWindowPrefs = -1;
    int windowPrefs = (m_cfg.streamProof ? 1 : 0) | (m_cfg.alwaysOnTop ? 2 : 0);
    if (windowPrefs != s_appliedWindowPrefs)
    {
        m_window.SetStreamProof(m_cfg.streamProof);
        m_window.SetAlwaysOnTop(m_cfg.alwaysOnTop);
        s_appliedWindowPrefs = windowPrefs;
    }
}

void Renderer::Render()
{
    // Eased scroll animation: damp each scrollable window's scroll target
    // through the shared animation engine before windows lay out.
    UI::Anim::UpdateScrollAnimations();

    WindowChrome::ResetDragRects();
    SyncPreferences();

    {
        static AppConfig s_prev = m_cfg;
        if (!ConfigsEqual(s_prev, m_cfg))
        {
            m_backend.OnSettingChanged("setting", "updated");
            s_prev = m_cfg;
        }
    }

    const UI::Theme::Palette& p = UI::Theme::GetPalette();
    float windowAlpha = UI::Anim::WindowAlpha();

    // Logged out: the login screen owns the whole frame. Skipping the main
    // window (rather than layering on top of it) guarantees mouse/keyboard
    // input reaches the overlay instead of being captured by the window
    // underneath.
    if (!UI::Auth::IsLoggedIn())
    {
        // Keep the window draggable by its top edge - nothing interactive
        // lives there on the login screen.
        WindowChrome::AddDragRect(ImRect(ImVec2(0, 0), ImVec2(ImGui::GetIO().DisplaySize.x, 30.0f)));
        DrawStartupLoader(p);
        UI::Auth::RenderLoginOverlay(m_cfg);
        return;
    }

    ImGui::SetNextWindowPos(ImVec2(0, 0), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize, ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, windowAlpha);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                             ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoCollapse |
                             ImGuiWindowFlags_NoBringToFrontOnFocus;
    ImGui::Begin("agent.lol", nullptr, flags);

    ImVec2 winSize = ImGui::GetWindowSize();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(ImVec2(0, 0), winSize, p.windowBg);
    dl->AddRect(ImVec2(0.5f, 0.5f), winSize - ImVec2(0.5f, 0.5f), p.border, UI::Theme::kWindowRounding);

    // ======================= Top bar =======================
    // Brand (left).
    const float logoSize = 26.0f;
    ImVec2 logoPos(14.0f, (topbarHeight - logoSize) * 0.5f);
    float logoProg = UI::Anim::GetFloat(ImGui::GetID("tbLogo"), 1.0f, 8.0f, 0.6f);
    bool logoHovered = ImGui::IsMouseHoveringRect(logoPos, logoPos + ImVec2(logoSize, logoSize));
    float logoScale = logoProg * (logoHovered ? 1.05f : 1.0f) *
                      (1.0f + 0.008f * std::sin(ImGui::GetTime() * 1.6f));
    float drawSize = logoSize * logoScale;
    UI::DrawLogo(logoPos + ImVec2((logoSize - drawSize) * 0.5f, (logoSize - drawSize) * 0.5f),
                 drawSize, std::clamp(logoProg, 0.0f, 1.0f));

    ImFont* logoFont = UI::Theme::FontLogo ? UI::Theme::FontLogo : ImGui::GetFont();
    ImVec2 wordmarkPos = logoPos + ImVec2(logoSize + 9.0f, -5.0f);
    ImGui::PushFont(logoFont);
    float w1 = ImGui::CalcTextSize("agent").x;
    dl->AddText(wordmarkPos, p.text, "agent");
    dl->AddText(wordmarkPos + ImVec2(w1, 0), p.textSecondary, ".lol");
    ImGui::PopFont();
    if (UI::Theme::FontSmall)
        ImGui::PushFont(UI::Theme::FontSmall);
    dl->AddText(wordmarkPos + ImVec2(0, logoFont->FontSize + 1.0f), p.textDisabled, "v1.0.0  ·  EXTERNAL");
    if (UI::Theme::FontSmall)
        ImGui::PopFont();

    // Centered icon navigation.
    ImVec2 navExtent = UI::Navigation::RenderTopbarNav(m_cfg, topbarHeight);

    // Window controls (right).
    float closeX = winSize.x - 48.0f;
    float minX = closeX - 44.0f;
    float ctrlY = (topbarHeight - 32.0f) * 0.5f;
    if (WindowControl("##winMin", ImVec2(minX, ctrlY), false, p))
        m_window.Minimize();
    if (WindowControl("##winClose", ImVec2(closeX, ctrlY), true, p))
        m_window.RequestClose();

    // Drag regions: the empty parts of the top bar only, never the nav strip
    // or the window controls (those must receive normal clicks).
    WindowChrome::AddDragRect(ImRect(ImVec2(0, 0), ImVec2(navExtent.x - 10.0f, topbarHeight)));
    WindowChrome::AddDragRect(ImRect(ImVec2(navExtent.y + 10.0f, 0), ImVec2(minX - 10.0f, topbarHeight)));

    // Divider under the top bar.
    dl->AddLine(ImVec2(0, topbarHeight + 0.5f), ImVec2(winSize.x, topbarHeight + 0.5f), p.border);

    // ======================= Page header =======================
    const UI::Navigation::TabDef& tab = UI::Navigation::GetTab(m_cfg.currentTab);
    float headerY = topbarHeight;
    ImFont* titleFont = UI::Theme::FontTitle ? UI::Theme::FontTitle : ImGui::GetFont();
    ImGui::PushFont(titleFont);
    dl->AddText(ImVec2(14.0f, headerY + 7.0f), p.text, tab.label);
    ImGui::PopFont();
    if (UI::Theme::FontSmall)
        ImGui::PushFont(UI::Theme::FontSmall);
    dl->AddText(ImVec2(14.0f, headerY + 32.0f), p.textSecondary, tab.description);
    if (UI::Theme::FontSmall)
        ImGui::PopFont();

    // Preview button (opens the companion sandbox window) - ESP and aim tabs.
    if (m_cfg.currentTab == UI::Navigation::FindTab("visuals") ||
        m_cfg.currentTab == UI::Navigation::FindTab("combat"))
    {
        const float bw = 78.0f, bh = 22.0f;
        ImGui::SetCursorPos(ImVec2(winSize.x - 14.0f - bw, headerY + 14.0f));
        if (UI::Button("Preview", ImVec2(bw, bh), m_cfg.previewOpen))
            m_cfg.previewOpen = !m_cfg.previewOpen;
    }

    // ======================= Page body =======================
    ImGui::SetCursorPos(ImVec2(14.0f, headerY + pageHeaderHeight + 4.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8, 10));
    ImGui::BeginChild("##pageBody", ImVec2(winSize.x - 28.0f, 0),
                      ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
    const int tab_index = m_cfg.currentTab;
    if (tab_index == UI::Navigation::FindTab("home"))
        RenderHomeTab(m_cfg, m_backend);
    else if (tab_index == UI::Navigation::FindTab("combat"))
        RenderCombatTab(m_cfg);
    else if (tab_index == UI::Navigation::FindTab("visuals"))
        RenderVisualsTab(m_cfg);
    else if (tab_index == UI::Navigation::FindTab("movement"))
        RenderMovementTab(m_cfg);
    else if (tab_index == UI::Navigation::FindTab("player"))
        RenderPlayerTab(m_cfg);
    else if (tab_index == UI::Navigation::FindTab("misc"))
        RenderMiscTab(m_cfg);
    else if (tab_index == UI::Navigation::FindTab("settings"))
        RenderSettingsTab(m_cfg);
    else if (tab_index == UI::Navigation::FindTab("configs"))
        RenderConfigurationsTab(m_cfg, m_configs);
    else
        RenderHomeTab(m_cfg, m_backend);
    ImGui::EndChild();
    ImGui::PopStyleVar(1);

    // HUD overlays (Visuals > Overlay toggles).
    {
        ImFont* hudFont = UI::Theme::FontSmall ? UI::Theme::FontSmall : ImGui::GetFont();
        float hudY = winSize.y - 8.0f - hudFont->FontSize;
        if (m_cfg.watermark)
            dl->AddText(hudFont, hudFont->FontSize, ImVec2(14.0f, hudY), p.textDisabled,
                        "agent.lol  -  v1.0.0");
        if (m_cfg.fpsCounter)
        {
            char fpsBuf[32];
            std::snprintf(fpsBuf, sizeof(fpsBuf), "%.0f FPS", ImGui::GetIO().Framerate);
            ImGui::PushFont(hudFont);
            float tw = ImGui::CalcTextSize(fpsBuf).x;
            ImGui::PopFont();
            dl->AddText(hudFont, hudFont->FontSize, ImVec2(winSize.x - 14.0f - tw, hudY),
                        p.textDisabled, fpsBuf);
        }
    }

    ImGui::End();

    // Foreground frame so the border paints over child edges.
    {
        ImDrawList* fg = ImGui::GetForegroundDrawList();
        ImVec2 winMax = ImGui::GetIO().DisplaySize;
        fg->AddRect(ImVec2(0.5f, 0.5f), winMax - ImVec2(0.5f, 0.5f),
                    WithA(p.border, windowAlpha), UI::Theme::kWindowRounding);
    }

    // ---- Startup loader: logo + spinner, then fades into the UI ----
    DrawStartupLoader(p);

    ImGui::PopStyleVar(2);
    UI::Auth::RenderLoginOverlay(m_cfg);
}
