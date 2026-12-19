#include "BackendInterface.hpp"
#include "DebugConsole.hpp"
#include "PlayerRoster.hpp"
#include "offsets.hpp"

#include <cmath>

namespace
{
    struct WindowSearch
    {
        DWORD pid;
        HWND  window;
    };

    BOOL CALLBACK FindWindowForPid(HWND hwnd, LPARAM lp)
    {
        WindowSearch* search = reinterpret_cast<WindowSearch*>(lp);
        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        if (pid == search->pid && IsWindowVisible(hwnd) && GetWindow(hwnd, GW_OWNER) == nullptr)
        {
            search->window = hwnd;
            return FALSE;
        }
        return TRUE;
    }

    HWND FindVisibleWindowForPid(DWORD pid)
    {
        WindowSearch search{ pid, nullptr };
        EnumWindows(FindWindowForPid, reinterpret_cast<LPARAM>(&search));
        return search.window;
    }
}

MockBackend::MockBackend(ConfigManager& configs)
    : m_configs(configs)
{
}

bool MockBackend::Connect()
{
    if (m_mem && m_mem->valid())
    {
        setStatus(true, "backend", "Attached to Roblox");
        return true;
    }

    const std::int32_t pid = get_pid_by_name(L"RobloxPlayerBeta.exe");
    if (!pid)
    {
        DebugConsole::Print("Connect: RobloxPlayerBeta.exe not found");
        setStatus(false, "backend", "Not attached - Roblox is not running");
        return false;
    }
    DebugConsole::Print("Connect: found RobloxPlayerBeta.exe pid=%ld", (long)pid);

    HWND game_window = FindVisibleWindowForPid(static_cast<DWORD>(pid));
    if (!game_window)
    {
        DebugConsole::Print("Connect: no visible window for pid=%ld", (long)pid);
        setStatus(false, "backend", "Not attached - Roblox has no game window open");
        return false;
    }
    DebugConsole::Print("Connect: game window hwnd=0x%llX", (unsigned long long)(std::uintptr_t)game_window);

    HANDLE process = attach_by_pid(pid);
    if (!process)
    {
        DebugConsole::Print("Connect: attach_by_pid failed pid=%ld err=%lu", (long)pid, GetLastError());
        setStatus(false, "backend", "Not attached - failed to open Roblox, run as admin?");
        return false;
    }

    const std::uint64_t image_base = get_image_base_from_pid(pid);
    if (!image_base)
    {
        DebugConsole::Print("Connect: get_image_base_from_pid failed pid=%ld", (long)pid);
        CloseHandle(process);
        setStatus(false, "backend", "Not attached - failed to read Roblox module base");
        return false;
    }
    DebugConsole::Print("Connect: process=0x%llX base=0x%llX", (unsigned long long)(std::uintptr_t)process, (unsigned long long)image_base);
    DebugConsole::Print("offsets: FakeDataModel::Pointer=0x%X RealDataModel=0x%X VisualEngine::Pointer=0x%X ViewMatrix=0x%X",
        (unsigned)off::FakeDataModel::Pointer, (unsigned)off::FakeDataModel::RealDataModel,
        (unsigned)off::VisualEngine::Pointer, (unsigned)off::VisualEngine::ViewMatrix);
    DebugConsole::Print("offsets: Instance::ChildrenStart=0x%X Primitive::Position=0x%X Humanoid::Health=0x%X Player::ModelInstance=0x%X Players::LocalPlayer=0x%X",
        (unsigned)off::Instance::ChildrenStart, (unsigned)off::Primitive::Position,
        (unsigned)off::Humanoid::Health, (unsigned)off::Player::ModelInstance,
        (unsigned)off::Players::LocalPlayer);

    m_roblox_pid = static_cast<DWORD>(pid);
    m_roblox_window = game_window;
    m_hProc = process;
    m_mem = std::make_unique<memory_t>(process, image_base, pid);
    sdk::init(*m_mem);

    const std::uintptr_t raw_fake = m_mem->read<std::uintptr_t>(image_base + off::FakeDataModel::Pointer);
    const std::uintptr_t raw_dm = sdk::valid(raw_fake)
        ? m_mem->read<std::uintptr_t>(raw_fake + off::FakeDataModel::RealDataModel)
        : 0;
    const std::uintptr_t raw_engine = m_mem->read<std::uintptr_t>(image_base + off::VisualEngine::Pointer);
    const sdk::DataModel data_model(raw_dm);
    const auto dm_children = data_model ? data_model.children() : std::vector<sdk::Instance>{};
    DebugConsole::Print("probe: rawFake=0x%llX rawDataModel=0x%llX class='%s' name='%s' children=%d childShift=%d rawEngine=0x%llX",
        (unsigned long long)raw_fake, (unsigned long long)raw_dm,
        data_model.class_name().c_str(), data_model.name().c_str(),
        (int)dm_children.size(), sdk::detail::child_pointer_shift(), (unsigned long long)raw_engine);

    auto players_service = data_model.players();
    auto local_player = players_service.local_player();
    auto local_character = local_player.character();
    auto local_root = local_character.root();
    DebugConsole::Print("probe: players=0x%llX local=0x%llX localName='%s' model=0x%llX modelClass='%s' modelOff=0x%llX detectedModelOff=0x%llX root=0x%llX rootName='%s'",
        (unsigned long long)players_service.address,
        (unsigned long long)local_player.address,
        local_player.name().c_str(),
        (unsigned long long)local_character.address,
        local_character.class_name().c_str(),
        (unsigned long long)off::Player::ModelInstance,
        (unsigned long long)sdk::detail::player_model_offset(),
        (unsigned long long)local_root.address,
        local_root.name().c_str());

    int width = 0;
    int height = 0;
    if (!GetRobloxClientSize(width, height))
    {
        width = GetSystemMetrics(SM_CXSCREEN);
        height = GetSystemMetrics(SM_CYSCREEN);
    }

    DebugConsole::Print("Connect: client=%dx%d attaching aimbot", width, height);
    m_aimbot = std::make_unique<aimbot::Aimbot>(*m_mem, m_configs.Working(), width, height);
    m_last_roster_update = 0;
    UpdateRoster();
    setStatus(true, "backend", "Attached to Roblox");
    DebugConsole::Print("Connect: attached to Roblox pid=%lu roster=%d", (unsigned long)pid, (int)PlayerRoster::Count());
    return true;
}

void MockBackend::Poll()
{
    if (m_hProc)
    {
        DWORD code = 0;
        if (!GetExitCodeProcess(m_hProc, &code) || code != STILL_ACTIVE)
        {
            Disconnect();
            return;
        }
    }

    if (!m_aimbot || !m_mem)
        return;

    if (!m_roblox_window || !IsWindow(m_roblox_window))
    {
        DebugConsole::Print("Poll: Roblox game window is gone, disconnecting");
        Disconnect();
        return;
    }

    UpdateScreenDimensions();
    m_aimbot->Update();

    const std::uint64_t now = GetTickCount64();
    if (now - m_last_roster_update >= 500)
    {
        m_last_roster_update = now;
        UpdateRoster();
    }

    int width = 0;
    int height = 0;
    GetRobloxClientSize(width, height);
    DebugConsole::PrintThrottled(20, 1000,
        "poll: pid=%lu window=0x%llX client=%dx%d roster=%d",
        (unsigned long)m_roblox_pid, (unsigned long long)(std::uintptr_t)m_roblox_window,
        width, height, (int)PlayerRoster::Count());
}

void MockBackend::Disconnect()
{
    const bool was_active = m_aimbot || m_mem || m_hProc;
    if (was_active)
        DebugConsole::Print("Disconnect: releasing backend and detaching Roblox");
    m_aimbot.reset();
    sdk::shutdown();
    m_mem.reset();
    m_hProc = nullptr;
    m_roblox_window = nullptr;
    m_roblox_pid = 0;
    PlayerRoster::Clear();
    m_status.connected = false;
    m_status.label = "backend";
    m_status.detail = "Not attached";
}

bool MockBackend::OnSettingChanged(const std::string& key, const std::string& valueSummary)
{
    (void)key;
    (void)valueSummary;
    if (m_aimbot)
        m_aimbot->SetConfig(m_configs.Working());
    return true;
}

void MockBackend::UpdateScreenDimensions()
{
    int width = 0;
    int height = 0;
    if (GetRobloxClientSize(width, height))
        m_aimbot->SetScreenDimensions(width, height);
}

bool MockBackend::GetRobloxClientSize(int& width, int& height) const
{
    if (!m_roblox_window || !IsWindow(m_roblox_window))
        return false;

    RECT rect{};
    if (!GetClientRect(m_roblox_window, &rect))
        return false;

    width = rect.right - rect.left;
    height = rect.bottom - rect.top;
    return width > 0 && height > 0;
}

void MockBackend::UpdateRoster()
{
    PlayerRoster::Clear();
    if (!m_mem || !m_mem->valid())
        return;

    auto data_model = sdk::DataModel::get_current();
    if (!data_model)
        return;

    auto players_service = data_model.players();
    if (!players_service)
        return;

    auto local_player = players_service.local_player();
    if (!local_player)
        return;

    auto local_root = local_player.character().root();
    if (!local_root)
        return;

    const sdk::Vector3 local_position = local_root.position();

    for (auto& player : players_service.get_players())
    {
        if (!player)
            continue;

        PlayerRoster::Entry entry;
        entry.name = player.name();
        if (entry.name.empty())
            continue;

        entry.team = player.team().name();
        if (entry.team.empty())
            entry.team = "None";

        auto character = player.character();
        if (character)
        {
            auto humanoid = character.humanoid();
            if (humanoid)
                entry.health = humanoid.health();

            auto target_root = character.root();
            if (target_root)
            {
                const sdk::Vector3 target_position = target_root.position();
                const float dx = target_position.x - local_position.x;
                const float dy = target_position.y - local_position.y;
                const float dz = target_position.z - local_position.z;
                entry.distance = std::sqrt(dx * dx + dy * dy + dz * dz);
            }
        }
        else
        {
            entry.health = 0.0f;
        }

        entry.weapon = "None";
        entry.ping = 0;
        PlayerRoster::Add(std::move(entry));
    }
}

void MockBackend::setStatus(bool connected, std::string label, std::string detail)
{
    m_status.connected = connected;
    m_status.label = std::move(label);
    m_status.detail = std::move(detail);
}
