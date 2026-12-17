#include "BackendInterface.hpp"
#include "./memory/memory.hpp"

#include <cstdio>

namespace
{
    struct WindowSearch
    {
        DWORD pid;
        bool  found;
    };

    BOOL CALLBACK FindWindowForPid(HWND hwnd, LPARAM lp)
    {
        WindowSearch* search = reinterpret_cast<WindowSearch*>(lp);
        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        if (pid == search->pid && IsWindowVisible(hwnd) && GetWindow(hwnd, GW_OWNER) == nullptr)
        {
            search->found = true;
            return FALSE; // stop enumerating
        }
        return TRUE;
    }

    // Roblox can keep a windowless background process alive after the client
    // is closed - attaching to that is "attaching to nothing". Only count it
    // as attached when the process has a visible top-level window.
    bool HasVisibleWindow(DWORD pid)
    {
        WindowSearch search{ pid, false };
        EnumWindows(FindWindowForPid, reinterpret_cast<LPARAM>(&search));
        return search.found;
    }
}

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
    if (m_hProc)
    {
        setStatus(true, "backend", "Attached to Roblox");
        return true;
    }

    int32_t roblox_pid = get_pid_by_name(L"RobloxPlayerBeta.exe");
    if (!roblox_pid) {
        setStatus(false, "backend", "Not attached - Roblox is not running");
        return false;
    }

    if (!HasVisibleWindow((DWORD)roblox_pid)) {
        setStatus(false, "backend", "Not attached - Roblox has no game window open");
        return false;
    }

    HANDLE hProc = attach_by_pid(roblox_pid);
    if (!hProc) {
        setStatus(false, "backend", "Not attached - failed to open Roblox, run as admin?");
        return false;
    }

    m_hProc = hProc;
    setStatus(true, "backend", "Attached to Roblox");
    return true;
}

void MockBackend::Poll()
{
    // Drop the attach as soon as the Roblox process is gone, so the UI
    // flips back to "unattached" without the user disconnecting manually.
    if (m_hProc)
    {
        DWORD code = 0;
        if (!GetExitCodeProcess(m_hProc, &code) || code != STILL_ACTIVE)
            Disconnect();
    }
}

void MockBackend::Disconnect()
{
    if (m_hProc) {
        CloseHandle(m_hProc);
        m_hProc = nullptr;
    }
    m_status.connected = false;
    m_status.label = "backend";
    m_status.detail = "Not attached";
}