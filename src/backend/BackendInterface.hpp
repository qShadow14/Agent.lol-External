#pragma once

#include <string>
#include <windows.h>

// ---------------------------------------------------------------------------
// Backend seam.
//
// The frontend is developed independently from the backend. Everything here
// is a placeholder with mock responses: the UI stays fully functional with
// no backend attached, and replacing MockBackend with a real implementation
// later only requires implementing IBackend — no page/component changes.
//
// NOTE: this interface intentionally exposes no game-process, injection or
// memory functionality. It is a UI-state notification channel only.
// ---------------------------------------------------------------------------

struct BackendStatus
{
    bool        connected = false;
    std::string label = "backend";
    std::string detail = "Frontend only — awaiting backend";
};

class IBackend
{
public:
    virtual ~IBackend() = default;

    // Polled once per frame from Application; real backends pump IO here.
    virtual void Poll() {}

    virtual BackendStatus GetStatus() const = 0;

    // Called by the UI layer after a setting changes. `key` is the config
    // field name (see Config.cpp serialization table); `valueSummary` is a
    // human-readable rendering for logging/mocking.
    // Returns true when the (mock) backend accepted the change.
    virtual bool OnSettingChanged(const std::string& key, const std::string& valueSummary) = 0;

    // Connection lifecycle placeholders.
    virtual bool Connect() { return false; }
    virtual void Disconnect() {}
};

class MockBackend : public IBackend
{
public:
    void Poll() override {}
    BackendStatus GetStatus() const override { return m_status; }
    bool OnSettingChanged(const std::string& key, const std::string& valueSummary) override;
    void setStatus(bool connected, std::string label, std::string detail);

    // The mock service "accepts" connections so the UI flow is complete.
    bool Connect() override;
    void Disconnect() override;

private:
    BackendStatus m_status;
    HANDLE m_hProc;
};
