#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <windows.h>

#include "../config/Config.hpp"
#include "cheats/aimbot/aimbot.h"
#include "memory/memory.hpp"

struct BackendStatus
{
    bool        connected = false;
    std::string label = "backend";
    std::string detail = "Not attached";
};

class IBackend
{
public:
    virtual ~IBackend() = default;

    virtual void Poll() {}

    virtual BackendStatus GetStatus() const = 0;

    virtual bool OnSettingChanged(const std::string& key, const std::string& valueSummary) = 0;

    virtual bool Connect() { return false; }
    virtual void Disconnect() {}
};

class MockBackend : public IBackend
{
public:
    explicit MockBackend(ConfigManager& configs);
    void Poll() override;
    BackendStatus GetStatus() const override { return m_status; }
    bool OnSettingChanged(const std::string& key, const std::string& valueSummary) override;
    void setStatus(bool connected, std::string label, std::string detail);

    bool Connect() override;
    void Disconnect() override;

private:
    BackendStatus m_status;
    HANDLE m_hProc = nullptr;
    HWND m_roblox_window = nullptr;
    DWORD m_roblox_pid = 0;
    ConfigManager& m_configs;
    std::unique_ptr<memory_t> m_mem;
    std::unique_ptr<aimbot::Aimbot> m_aimbot;
    std::uint64_t m_last_roster_update = 0;

    void UpdateScreenDimensions();
    void UpdateRoster();
    bool GetRobloxClientSize(int& width, int& height) const;
};
