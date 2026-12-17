#include "BackendInterface.hpp"
#include "./memory/memory.hpp"

#include <cstdio>

bool MockBackend::OnSettingChanged(const std::string& key, const std::string& valueSummary)
{
    (void)key;
    (void)valueSummary;
    return true;
}

void MockBackend::setStatus(bool connected, std::string label, std::string detail)
{
    m_status.connected = connected;
    m_status.label = std::move(label);
    m_status.detail = std::move(detail);
}

bool MockBackend::Connect()
{
    int32_t roblox_pid = get_pid_by_name(L"RobloxPlayerBeta.exe");
    if (!roblox_pid) {
        setStatus(false, "backend", "Open Roblox first!");
        return false;
    }

    HANDLE hProc = attach_by_pid(roblox_pid);
    if (!hProc) {
        setStatus(false, "backend", "Failed to attach to roblox, run as admin?");
        return false;
    }

    m_hProc = hProc;
    setStatus(true, "backend", "Attached to Roblox");
    return true;
}

void MockBackend::Disconnect()
{
    if (m_hProc) {
        CloseHandle(m_hProc);
        m_hProc = nullptr;
    }
    m_status.connected = false;
    m_status.label = "Mock backend";
    m_status.detail = "Frontend only - awaiting backend";
}