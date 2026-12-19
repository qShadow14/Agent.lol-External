#pragma once

#include "Window.hpp"
#include "../backend/BackendInterface.hpp"
#include "../config/Config.hpp"
#include "../ui/Renderer.hpp"

#include <memory>

// Owns the application lifetime: window, ImGui context pieces (via Window),
// config manager and (mock) backend.
class Application
{
public:
    bool Initialize();
    int  Run();
    void Shutdown();

private:
    Window         m_window;
    ConfigManager  m_configs;
    std::unique_ptr<MockBackend> m_backend;
    std::unique_ptr<Renderer> m_renderer;
    bool m_initialized = false;
};
