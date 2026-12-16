#include "BackendInterface.hpp"

#include <cstdio>

// Mock implementation: accepts every change, reports a disconnected status.
// Swap this class for a real transport later — the UI never sees the inside.

bool MockBackend::OnSettingChanged(const std::string& key, const std::string& valueSummary)
{
    // Intentionally a no-op beyond a debug trace. Kept silent in release UI.
    (void)key;
    (void)valueSummary;
    return true;
}

bool MockBackend::Connect()
{
    m_status.connected = true;
    m_status.label = "Mock backend";
    m_status.detail = "Connected (mock)";
    return true;
}

void MockBackend::Disconnect()
{
    m_status.connected = false;
    m_status.label = "Mock backend";
    m_status.detail = "Frontend only - awaiting backend";
}
