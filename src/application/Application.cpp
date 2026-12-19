#include "Application.hpp"

#include "backends/imgui_impl_dx11.h"
#include "backends/imgui_impl_win32.h"
#include "backend/DebugConsole.hpp"
#include "ui/AuthOverlay.hpp"
#include "ui/Navigation.hpp"
#include "ui/PreviewWindow.hpp"
#include "ui/KeybindHud.hpp"
#include "ui/NotificationHost.hpp"
#include "ui/Theme.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <thread>

namespace
{
    std::string ExeDir()
    {
        char buf[MAX_PATH];
        DWORD len = GetModuleFileNameA(nullptr, buf, MAX_PATH);
        std::string path(buf, len);
        size_t pos = path.find_last_of("\\/");
        return pos == std::string::npos ? std::string(".") : path.substr(0, pos);
    }
}

bool Application::Initialize()
{
    DebugConsole::Initialize();

    // Configs live next to the executable so the app is portable.
    m_configs.Initialize((std::filesystem::path(ExeDir()) / "configs").string());

    // Context must exist before the Win32/DX11 backends are initialized
    // (they query ImGui::GetIO() during init).
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    if (!m_window.Create(700, 500, L"agent.lol"))
    {
        ImGui::DestroyContext();
        return false;
    }

    m_backend = std::make_unique<MockBackend>(m_configs);

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr; // no imgui.ini clutter

    // DPI-aware font sizes (clamped to keep the 700x500 layout intact).
    HDC hdc = GetDC(m_window.Hwnd());
    UINT dpi = GetDeviceCaps(hdc, LOGPIXELSX);
    ReleaseDC(m_window.Hwnd(), hdc);
    float dpiScale = dpi ? (float)dpi / 96.0f : 1.0f;

    UI::Theme::LoadFonts(dpiScale);
    UI::Theme::SetThemeVariant(m_configs.Working().themeVariant);
    UI::Theme::ApplyTheme();

    m_renderer = std::make_unique<Renderer>(m_configs.Working(), m_configs, *m_backend, m_window);
    UI::Preview::Initialize(m_window.Hwnd());
    UI::KeybindHud::Initialize(m_window.Hwnd());
    UI::NotificationHost::Initialize();
    m_initialized = true;
    return true;
}

int Application::Run()
{
    if (!m_initialized)
        return 1;

    while (!m_window.ShouldClose())
    {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (msg.message == WM_QUIT)
                return 0;
        }

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        m_backend->Poll();
        m_renderer->Render();

        m_window.BeginFrame();
        m_window.EndFrame(m_configs.Working().vsyncEnabled);

        // Companion sandbox window: ESP on the Visuals tab, aim points on
        // Combat. Opened from the Preview button.
        AppConfig& working = m_configs.Working();
        const int tabIndex = working.currentTab;
        const int mode = tabIndex == UI::Navigation::FindTab("combat") ? 1 : 0;
        const bool onPreviewTab = tabIndex == UI::Navigation::FindTab("visuals") ||
                                  tabIndex == UI::Navigation::FindTab("combat");
        const bool previewVisible = UI::Auth::IsLoggedIn() && working.previewOpen && onPreviewTab;
        UI::Preview::Update(working, previewVisible, mode);

        // Keybind HUD (Settings > Keybind Overlay): a small companion
        // window left of the menu, grey when idle, neon white while held.
        UI::KeybindHud::Update(working, working.keybindHud, UI::Auth::IsLoggedIn());
        UI::NotificationHost::Update(working.notificationPosition);

        // Frame cap when VSync is off (Settings > Target FPS).
        static auto s_lastFrame = std::chrono::steady_clock::now();
        const AppConfig& cfg = m_configs.Working();
        if (cfg.vsyncEnabled)
        {
            s_lastFrame = std::chrono::steady_clock::now();
        }
        else
        {
            const int fps = std::clamp(cfg.targetFps, 30, 360);
            s_lastFrame += std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                std::chrono::duration<double>(1.0 / fps));
            const auto now = std::chrono::steady_clock::now();
            if (s_lastFrame > now)
                std::this_thread::sleep_until(s_lastFrame);
            else
                s_lastFrame = now; // fell behind - resync instead of bursting
        }
    }
    return 0;
}

void Application::Shutdown()
{
    if (m_initialized)
    {
        m_configs.SaveActive();
        if (m_backend)
        {
            m_backend->Disconnect();
            m_backend.reset();
        }
        UI::Preview::Shutdown();
        UI::KeybindHud::Shutdown();
        UI::NotificationHost::Shutdown();
        m_window.Destroy(); // backend shutdown requires the live context
        ImGui::DestroyContext();
        m_initialized = false;
    }
    DebugConsole::Shutdown();
}
