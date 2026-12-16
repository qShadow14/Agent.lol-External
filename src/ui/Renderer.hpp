#pragma once

#include "../backend/BackendInterface.hpp"
#include "../config/Config.hpp"
#include "application/Window.hpp"

// Top-level frame renderer: syncs UI preferences, draws the sidebar/header/
// content shell and pumps notifications. Page bodies live in src/pages.
class Renderer
{
public:
    Renderer(AppConfig& cfg, ConfigManager& configs, IBackend& backend, Window& window)
        : m_cfg(cfg), m_configs(configs), m_backend(backend), m_window(window) {}

    void Render();

private:
    void SyncPreferences();

    AppConfig&     m_cfg;
    ConfigManager& m_configs;
    IBackend&      m_backend;
    Window&        m_window;
    bool           m_wantClose = false;
};
