#include "aimbot.h"
#include "../../cheats/helper.hpp"
#include "../../DebugConsole.hpp"
#include "../../../config/Bindings.hpp"

#include "imgui.h"

#include <algorithm>
#include <cmath>
#include <random>
#include <windows.h>

namespace aimbot
{
    namespace
    {
        int ToVirtualKey(int key)
        {
            if (key >= 1000 && key < 1005)
            {
                static const int mouse_keys[5] = { VK_LBUTTON, VK_RBUTTON, VK_MBUTTON,
                                                   VK_XBUTTON1, VK_XBUTTON2 };
                return mouse_keys[key - 1000];
            }

            if (key >= ImGuiKey_A && key <= ImGuiKey_Z)
                return 'A' + (key - ImGuiKey_A);
            if (key >= ImGuiKey_0 && key <= ImGuiKey_9)
                return '0' + (key - ImGuiKey_0);
            if (key >= ImGuiKey_F1 && key <= ImGuiKey_F12)
                return VK_F1 + (key - ImGuiKey_F1);
            if (key >= ImGuiKey_Keypad0 && key <= ImGuiKey_Keypad9)
                return VK_NUMPAD0 + (key - ImGuiKey_Keypad0);

            switch (key)
            {
            case ImGuiKey_Tab: return VK_TAB;
            case ImGuiKey_LeftArrow: return VK_LEFT;
            case ImGuiKey_RightArrow: return VK_RIGHT;
            case ImGuiKey_UpArrow: return VK_UP;
            case ImGuiKey_DownArrow: return VK_DOWN;
            case ImGuiKey_PageUp: return VK_PRIOR;
            case ImGuiKey_PageDown: return VK_NEXT;
            case ImGuiKey_Home: return VK_HOME;
            case ImGuiKey_End: return VK_END;
            case ImGuiKey_Insert: return VK_INSERT;
            case ImGuiKey_Delete: return VK_DELETE;
            case ImGuiKey_Backspace: return VK_BACK;
            case ImGuiKey_Space: return VK_SPACE;
            case ImGuiKey_Enter: return VK_RETURN;
            case ImGuiKey_Escape: return VK_ESCAPE;
            case ImGuiKey_LeftCtrl: return VK_LCONTROL;
            case ImGuiKey_LeftShift: return VK_LSHIFT;
            case ImGuiKey_LeftAlt: return VK_LMENU;
            case ImGuiKey_LeftSuper: return VK_LWIN;
            case ImGuiKey_RightCtrl: return VK_RCONTROL;
            case ImGuiKey_RightShift: return VK_RSHIFT;
            case ImGuiKey_RightAlt: return VK_RMENU;
            case ImGuiKey_RightSuper: return VK_RWIN;
            case ImGuiKey_Menu: return VK_APPS;
            case ImGuiKey_CapsLock: return VK_CAPITAL;
            case ImGuiKey_ScrollLock: return VK_SCROLL;
            case ImGuiKey_NumLock: return VK_NUMLOCK;
            case ImGuiKey_PrintScreen: return VK_SNAPSHOT;
            case ImGuiKey_Pause: return VK_PAUSE;
            case ImGuiKey_Apostrophe: return VK_OEM_7;
            case ImGuiKey_Comma: return VK_OEM_COMMA;
            case ImGuiKey_Minus: return VK_OEM_MINUS;
            case ImGuiKey_Period: return VK_OEM_PERIOD;
            case ImGuiKey_Slash: return VK_OEM_2;
            case ImGuiKey_Semicolon: return VK_OEM_1;
            case ImGuiKey_Equal: return VK_OEM_PLUS;
            case ImGuiKey_LeftBracket: return VK_OEM_4;
            case ImGuiKey_Backslash: return VK_OEM_5;
            case ImGuiKey_RightBracket: return VK_OEM_6;
            case ImGuiKey_GraveAccent: return VK_OEM_3;
            case ImGuiKey_KeypadDecimal: return VK_DECIMAL;
            case ImGuiKey_KeypadDivide: return VK_DIVIDE;
            case ImGuiKey_KeypadMultiply: return VK_MULTIPLY;
            case ImGuiKey_KeypadSubtract: return VK_SUBTRACT;
            case ImGuiKey_KeypadAdd: return VK_ADD;
            case ImGuiKey_KeypadEnter: return VK_RETURN;
            case ImGuiKey_KeypadEqual: return VK_OEM_NEC_EQUAL;
            default: return 0;
            }
        }
    }

    Aimbot::Aimbot(memory_t& m, const AppConfig& c, int sw, int sh)
        : mem(m), cfg(&c), screen_width(sw), screen_height(sh), last_shot_time(0)
    {
    }

    void Aimbot::SetConfig(const AppConfig& c)
    {
        cfg = &c;
    }

    void Aimbot::SetScreenDimensions(int width, int height)
    {
        screen_width = width;
        screen_height = height;
    }

    void Aimbot::Update()
    {
        if (!cfg)
            return;

        const int raw_key = cfg->aimKey;
        const int virtual_key = ToVirtualKey(raw_key);
        const bool key_down = virtual_key != 0 && (GetAsyncKeyState(virtual_key) & 0x8000) != 0;
        DebugConsole::PrintThrottled(1, 1000,
            "aim state: aimAssist=%d keyRaw=%d vk=0x%X keyDown=%d screen=%dx%d fov=%.0f smooth=%.1f maxDist=%.0f teamCheck=%d sticky=%d humanizer=%d",
            cfg->aimAssist ? 1 : 0, raw_key, virtual_key, key_down ? 1 : 0,
            screen_width, screen_height, cfg->aimFov, cfg->aimSmoothness,
            cfg->targetMaxDistance, cfg->aimTeamCheck ? 1 : 0, cfg->stickyTarget ? 1 : 0,
            cfg->humanizerEnabled ? 1 : 0);

        if (!cfg->aimAssist)
        {
            sticky_target.reset();
            DebugConsole::PrintThrottled(2, 1000,
                "aim off: toggle Aim Key to enable (raw=%d vk=0x%X keyDown=%d)", raw_key, virtual_key, key_down ? 1 : 0);
            return;
        }

        auto target = SelectTarget();
        if (!target)
            return;

        AimAt(*target);
    }

    std::vector<Target> Aimbot::GatherCandidates()
    {
        std::vector<Target> out;

        auto data_model = sdk::DataModel::get_current();
        if (!data_model)
        {
            const auto fake = sdk::mem::read<uintptr_t>(sdk::mem::base() + off::FakeDataModel::Pointer);
            DebugConsole::PrintThrottled(10, 1000,
                "gather fail: DataModel null base=0x%llX fakeOff=0x%X rawFake=0x%llX realOff=0x%X",
                (unsigned long long)sdk::mem::base(), (unsigned)off::FakeDataModel::Pointer,
                (unsigned long long)fake, (unsigned)off::FakeDataModel::RealDataModel);
            return out;
        }

        auto players_service = data_model.players();
        if (!players_service)
        {
            const auto kids = data_model.children();
            DebugConsole::PrintThrottled(11, 1000,
                "gather fail: Players null dm=0x%llX class='%s' name='%s' children=%d childShift=%d childrenStart=0x%X",
                (unsigned long long)data_model.address, data_model.class_name().c_str(),
                data_model.name().c_str(), (int)kids.size(),
                sdk::detail::child_pointer_shift(), (unsigned)off::Instance::ChildrenStart);
            return out;
        }

        auto local_player = players_service.local_player();
        if (!local_player)
        {
            DebugConsole::PrintThrottled(12, 1000,
                "gather fail: LocalPlayer null players=0x%llX rawLocal=0x%llX localOff=0x%X playersChildren=%d",
                (unsigned long long)players_service.address,
                (unsigned long long)players_service.get<uintptr_t>(off::Players::LocalPlayer),
                (unsigned)off::Players::LocalPlayer, (int)players_service.children().size());
            return out;
        }

        auto workspace = data_model.workspace();
        auto camera = workspace.camera();
        projection = roblox::ViewMatrix::BuildViewProjection(
            mem.handle, mem.base, camera, local_player,
            static_cast<float>(screen_width), static_cast<float>(screen_height));

        auto local_character = local_player.character();
        auto local_root = local_character.root();
        if (!local_root)
        {
            DebugConsole::PrintThrottled(13, 1000,
                "gather fail: local root null player='%s' modelPtr=0x%llX modelClass='%s' modelOff=0x%llX detectedModelOff=0x%llX proj=%s fov=%.1f fovSrc=%d camReady=%d camPos=(%.1f,%.1f,%.1f)",
                local_player.name().c_str(), (unsigned long long)local_character.address,
                local_character.class_name().c_str(), (unsigned long long)off::Player::ModelInstance,
                (unsigned long long)sdk::detail::player_model_offset(),
                roblox::ViewMatrix::KindName(projection.kind), projection.fov, projection.fov_source,
                projection.camera_ready ? 1 : 0, projection.camera_position.x,
                projection.camera_position.y, projection.camera_position.z);
            return out;
        }

        if (projection.kind == roblox::ViewMatrix::ViewProjection::Kind::None)
        {
            DebugConsole::PrintThrottled(14, 1000,
                "gather fail: no projection engineRaw=0x%llX engineOff=0x%X matrixOff=0x%X camReady=%d camPos=(%.1f,%.1f,%.1f) workspace=0x%llX camera=0x%llX",
                (unsigned long long)projection.engine, (unsigned)projection.engine_pointer_offset,
                (unsigned)projection.matrix_offset, projection.camera_ready ? 1 : 0,
                projection.camera_position.x, projection.camera_position.y, projection.camera_position.z,
                (unsigned long long)workspace.address, (unsigned long long)camera.address);
            return out;
        }

        const sdk::Vector3 local_position = local_root.position();
        const uintptr_t local_team = cfg->aimTeamCheck ? local_player.team().address : 0;
        const float fov_radius = cfg->aimFov;
        const float width = static_cast<float>(screen_width);
        const float height = static_cast<float>(screen_height);

        int total = 0;
        int accepted = 0;
        int self_skips = 0;
        int team_skips = 0;
        int no_char = 0;
        int no_root = 0;
        int dead = 0;
        int far_skips = 0;
        int no_part = 0;
        int offscreen = 0;
        int fov_skips = 0;

        auto all_players = players_service.get_players();
        for (int i = 0; i < static_cast<int>(all_players.size()); ++i)
        {
            auto& player = all_players[i];
            ++total;

            const bool log_player = i < 5;
            const std::string player_name = log_player && player ? player.name() : std::string();

            if (!player || player.address == local_player.address)
            {
                ++self_skips;
                if (log_player)
                    DebugConsole::PrintThrottled(100 + i, 1500,
                        "player[%d] '%s' skipped: self-or-null addr=0x%llX local=0x%llX",
                        i, player_name.c_str(), (unsigned long long)player.address,
                        (unsigned long long)local_player.address);
                continue;
            }

            if (cfg->aimTeamCheck)
            {
                const uintptr_t target_team = player.team().address;
                if (local_team && target_team && local_team == target_team)
                {
                    ++team_skips;
                    if (log_player)
                        DebugConsole::PrintThrottled(100 + i, 1500,
                            "player[%d] '%s' skipped: same team=0x%llX", i, player_name.c_str(),
                            (unsigned long long)target_team);
                    continue;
                }
            }

            auto character = player.character();
            if (!character)
            {
                ++no_char;
                if (log_player)
                    DebugConsole::PrintThrottled(100 + i, 1500,
                        "player[%d] '%s' skipped: no character modelPtr=0x%llX modelOff=0x%llX detectedModelOff=0x%llX",
                        i, player_name.c_str(),
                        (unsigned long long)player.get<uintptr_t>(off::Player::ModelInstance),
                        (unsigned long long)off::Player::ModelInstance,
                        (unsigned long long)sdk::detail::player_model_offset());
                continue;
            }

            auto target_root = character.root();
            if (!target_root)
            {
                ++no_root;
                if (log_player)
                    DebugConsole::PrintThrottled(100 + i, 1500,
                        "player[%d] '%s' skipped: no HumanoidRootPart model=0x%llX children=%d",
                        i, player_name.c_str(), (unsigned long long)character.address,
                        (int)character.children().size());
                continue;
            }

            auto humanoid = character.humanoid();
            const float health = humanoid ? humanoid.health() : 0.0f;
            if (!humanoid || !(health > 0.0f))
            {
                ++dead;
                if (log_player)
                    DebugConsole::PrintThrottled(100 + i, 1500,
                        "player[%d] '%s' skipped: dead or no humanoid humanoid=0x%llX health=%.1f",
                        i, player_name.c_str(), (unsigned long long)humanoid.address, health);
                continue;
            }

            const sdk::Vector3 target_position = target_root.position();
            const float dx = target_position.x - local_position.x;
            const float dy = target_position.y - local_position.y;
            const float dz = target_position.z - local_position.z;
            const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
            if (distance > cfg->targetMaxDistance)
            {
                ++far_skips;
                if (log_player)
                    DebugConsole::PrintThrottled(100 + i, 1500,
                        "player[%d] '%s' skipped: too far dist=%.1f max=%.1f",
                        i, player_name.c_str(), distance, cfg->targetMaxDistance);
                continue;
            }

            auto aim_part = GetBestAimPart(character);
            if (!aim_part)
            {
                ++no_part;
                if (log_player)
                    DebugConsole::PrintThrottled(100 + i, 1500,
                        "player[%d] '%s' skipped: no aim part model=0x%llX children=%d",
                        i, player_name.c_str(), (unsigned long long)character.address,
                        (int)character.children().size());
                continue;
            }

            const sdk::Vector3 world = aim_part.position();
            auto screen = projection.Project(
                roblox::Vec3{ world.x, world.y, world.z }, width, height);
            if (!screen)
            {
                ++offscreen;
                if (log_player)
                    DebugConsole::PrintThrottled(100 + i, 1500,
                        "player[%d] '%s' skipped: offscreen proj=%s world=(%.1f,%.1f,%.1f) part='%s'",
                        i, player_name.c_str(), roblox::ViewMatrix::KindName(projection.kind),
                        world.x, world.y, world.z, aim_part.name().c_str());
                continue;
            }

            const float fov_dx = screen->x - screen_width * 0.5f;
            const float fov_dy = screen->y - screen_height * 0.5f;
            const float fov_distance = std::sqrt(fov_dx * fov_dx + fov_dy * fov_dy);
            if (fov_distance > fov_radius)
            {
                ++fov_skips;
                if (log_player)
                    DebugConsole::PrintThrottled(100 + i, 1500,
                        "player[%d] '%s' skipped: outside aim FOV fovDist=%.1f max=%.1f screen=(%.1f,%.1f)",
                        i, player_name.c_str(), fov_distance, fov_radius, screen->x, screen->y);
                continue;
            }

            out.push_back({
                player, character, aim_part, world, *screen,
                distance, fov_distance, health
            });
            ++accepted;
            if (log_player)
                DebugConsole::PrintThrottled(100 + i, 1500,
                    "player[%d] '%s' candidate accepted part='%s' screen=(%.1f,%.1f) dist=%.1f fovDist=%.1f hp=%.1f",
                    i, player_name.c_str(), aim_part.name().c_str(), screen->x, screen->y,
                    distance, fov_distance, health);
        }

        DebugConsole::PrintThrottled(15, 1000,
            "gather: total=%d accepted=%d self=%d team=%d noChar=%d noRoot=%d dead=%d far=%d noPart=%d offscreen=%d fov=%d proj=%s fov=%.1f fovSrc=%d childShift=%d modelOff=0x%llX localPos=(%.1f,%.1f,%.1f) local='%s'",
            total, accepted, self_skips, team_skips, no_char, no_root, dead, far_skips,
            no_part, offscreen, fov_skips, roblox::ViewMatrix::KindName(projection.kind),
            projection.fov, projection.fov_source, sdk::detail::child_pointer_shift(),
            (unsigned long long)sdk::detail::player_model_offset(),
            local_position.x, local_position.y, local_position.z, local_player.name().c_str());

        return out;
    }

    bool Aimbot::ValidateTarget(const Target& t) const
    {
        if (!t.player || !t.character || !t.aim_part)
            return false;

        auto humanoid = t.character.humanoid();
        if (!humanoid || humanoid.health() <= 0.0f)
            return false;

        auto data_model = sdk::DataModel::get_current();
        if (!data_model)
            return false;

        auto players_service = data_model.players();
        if (!players_service)
            return false;

        auto local_player = players_service.local_player();
        if (!local_player)
            return false;

        auto local_root = local_player.character().root();
        if (!local_root)
            return false;

        const sdk::Vector3 local_position = local_root.position();
        const float dx = t.world_pos.x - local_position.x;
        const float dy = t.world_pos.y - local_position.y;
        const float dz = t.world_pos.z - local_position.z;
        if (std::sqrt(dx * dx + dy * dy + dz * dz) > cfg->targetMaxDistance)
            return false;

        auto projection_view = projection;
        if (projection_view.kind == roblox::ViewMatrix::ViewProjection::Kind::None)
        {
            projection_view = roblox::ViewMatrix::BuildViewProjection(
                mem.handle, mem.base, data_model.workspace().camera(), local_player,
                static_cast<float>(screen_width), static_cast<float>(screen_height));
        }

        auto screen = projection_view.Project(
            roblox::Vec3{ t.world_pos.x, t.world_pos.y, t.world_pos.z },
            static_cast<float>(screen_width), static_cast<float>(screen_height));
        if (!screen)
            return false;

        const float fov_dx = screen->x - screen_width * 0.5f;
        const float fov_dy = screen->y - screen_height * 0.5f;
        if (std::sqrt(fov_dx * fov_dx + fov_dy * fov_dy) > cfg->aimFov)
            return false;

        if (cfg->aimTeamCheck)
        {
            const uintptr_t local_team = local_player.team().address;
            const uintptr_t target_team = t.player.team().address;
            if (local_team && target_team && local_team == target_team)
                return false;
        }

        return true;
    }

    std::optional<Target> Aimbot::SelectTarget()
    {
        auto candidates = GatherCandidates();
        if (candidates.empty())
        {
            DebugConsole::PrintThrottled(16, 1000, "select: no candidates");
            return std::nullopt;
        }

        if (cfg->stickyTarget && sticky_target)
        {
            auto it = std::find_if(candidates.begin(), candidates.end(),
                [&](const Target& t) { return t.player.address == sticky_target->player.address; });
            if (it != candidates.end() && ValidateTarget(*it))
            {
                DebugConsole::PrintThrottled(17, 500,
                    "select: sticky target='%s' screen=(%.1f,%.1f) dist=%.1f fovDist=%.1f hp=%.1f",
                    it->player.name().c_str(), it->screen_pos.x, it->screen_pos.y,
                    it->distance_3d, it->fov_distance, it->health);
                return *it;
            }
            sticky_target.reset();
        }

        switch (static_cast<TargetPriority>(cfg->targetPriority))
        {
        case TargetPriority::Crosshair:
            std::sort(candidates.begin(), candidates.end(),
                [](const Target& a, const Target& b) { return a.fov_distance < b.fov_distance; });
            break;
        case TargetPriority::Distance:
            std::sort(candidates.begin(), candidates.end(),
                [](const Target& a, const Target& b) { return a.distance_3d < b.distance_3d; });
            break;
        case TargetPriority::Health:
            std::sort(candidates.begin(), candidates.end(),
                [](const Target& a, const Target& b) { return a.health < b.health; });
            break;
        }

        sticky_target = candidates.front();
        const auto& chosen = candidates.front();
        DebugConsole::PrintThrottled(18, 500,
            "select: target='%s' part='%s' screen=(%.1f,%.1f) dist=%.1f fovDist=%.1f hp=%.1f candidates=%d proj=%s",
            chosen.player.name().c_str(), chosen.aim_part.name().c_str(),
            chosen.screen_pos.x, chosen.screen_pos.y, chosen.distance_3d,
            chosen.fov_distance, chosen.health, (int)candidates.size(),
            roblox::ViewMatrix::KindName(projection.kind));
        return chosen;
    }

    bool Aimbot::IsR15(const sdk::Character& character) const
    {
        return static_cast<bool>(character.part("UpperTorso"));
    }

    sdk::Part Aimbot::GetBestAimPart(const sdk::Character& character) const
    {
        uint32_t mask = cfg->aimBone;
        if (mask == 0)
            mask = (1u << AimPoints::Head);

        const bool r15 = IsR15(character);
        std::vector<std::pair<float, sdk::Part>> scored;

        auto try_part = [&](std::string_view name, int bone_index) {
            if (!(mask & (1u << bone_index)))
                return;
            auto part = character.part(name);
            if (part)
                scored.emplace_back(GetBonePriority(bone_index), part);
        };

        if (r15)
        {
            try_part("Head", AimPoints::Head);
            try_part("Head", AimPoints::Neck);
            try_part("UpperTorso", AimPoints::Chest);
            try_part("HumanoidRootPart", AimPoints::Center);
            try_part("LowerTorso", AimPoints::Pelvis);
            try_part("LeftUpperArm", AimPoints::LeftArm);
            try_part("RightUpperArm", AimPoints::RightArm);
            try_part("LeftHand", AimPoints::LeftHand);
            try_part("RightHand", AimPoints::RightHand);
            try_part("LeftUpperLeg", AimPoints::LeftLeg);
            try_part("RightUpperLeg", AimPoints::RightLeg);
            try_part("LeftFoot", AimPoints::LeftFoot);
            try_part("RightFoot", AimPoints::RightFoot);
        }
        else
        {
            try_part("Head", AimPoints::Head);
            try_part("Head", AimPoints::Neck);
            try_part("Torso", AimPoints::Chest);
            try_part("HumanoidRootPart", AimPoints::Center);
            try_part("Left Arm", AimPoints::LeftArm);
            try_part("Right Arm", AimPoints::RightArm);
            try_part("Left Leg", AimPoints::LeftLeg);
            try_part("Right Leg", AimPoints::RightLeg);
        }

        if (scored.empty())
            return {};

        std::sort(scored.begin(), scored.end(),
            [](const auto& a, const auto& b) { return a.first < b.first; });
        return scored.front().second;
    }

    float Aimbot::GetBonePriority(int bone_index) const
    {
        switch (bone_index)
        {
        case AimPoints::Head: return 0.0f;
        case AimPoints::Neck: return 1.0f;
        case AimPoints::Chest: return 2.0f;
        case AimPoints::Center: return 3.0f;
        case AimPoints::Pelvis: return 4.0f;
        case AimPoints::LeftArm: return 5.0f;
        case AimPoints::RightArm: return 6.0f;
        case AimPoints::LeftHand: return 7.0f;
        case AimPoints::RightHand: return 8.0f;
        case AimPoints::LeftLeg: return 9.0f;
        case AimPoints::RightLeg: return 10.0f;
        case AimPoints::LeftFoot: return 11.0f;
        case AimPoints::RightFoot: return 12.0f;
        default: return 100.0f;
        }
    }

    void Aimbot::AimAt(const Target& target)
    {
        roblox::Vec2 delta = CalculateDelta(target.screen_pos);
        const roblox::Vec2 raw_delta = delta;
        ApplySmoothing(delta);
        ApplyHumanizer(delta);
        if (std::fabs(delta.x) < 0.75f)
            delta.x = 0.0f;
        if (std::fabs(delta.y) < 0.75f)
            delta.y = 0.0f;
        const LONG move_x = static_cast<LONG>(std::lround(delta.x));
        const LONG move_y = static_cast<LONG>(std::lround(delta.y));
        SetLastError(0);
        const bool sent = mouse::MoveRel(move_x, move_y);
        const DWORD err = sent ? 0 : GetLastError();
        POINT cursor{};
        GetCursorPos(&cursor);
        DebugConsole::PrintThrottled(19, 500,
            "aim: target='%s' raw=(%.2f,%.2f) smoothed=(%.2f,%.2f) send=(%ld,%ld) result=%s err=%lu cursor=(%ld,%ld)",
            target.player.name().c_str(), raw_delta.x, raw_delta.y, delta.x, delta.y,
            move_x, move_y, sent ? "ok" : "FAILED", err, cursor.x, cursor.y);
    }

    roblox::Vec2 Aimbot::CalculateDelta(const roblox::Vec2& target) const
    {
        return roblox::Vec2{
            target.x - screen_width * 0.5f,
            target.y - screen_height * 0.5f
        };
    }

    void Aimbot::ApplySmoothing(roblox::Vec2& delta) const
    {
        constexpr float max_step = 0.65f;
        const float smooth = std::max(1.0f, cfg->aimSmoothness);
        float factor = 1.0f;
        switch (static_cast<AimType>(cfg->aimType))
        {
        case AimType::Linear:
            factor = 1.0f / smooth;
            break;
        case AimType::Exponential:
            factor = std::exp(-smooth * 0.1f);
            break;
        case AimType::Smooth:
            factor = 1.0f / (1.0f + smooth * 0.05f);
            break;
        }
        factor = std::min(factor, max_step);
        delta.x *= factor;
        delta.y *= factor;
    }

    void Aimbot::ApplyHumanizer(roblox::Vec2& delta)
    {
        if (!cfg->humanizerEnabled)
            return;

        const float magnitude = std::sqrt(delta.x * delta.x + delta.y * delta.y);
        if (magnitude <= 1.0f)
            return;

        const uint64_t now = GetTickCount64();
        const float t = static_cast<float>(now % 600000ULL) * 0.001f;

        if (cfg->humanizerJitter > 0.0f && magnitude > 4.0f)
        {
            const float scale = std::min(1.0f, magnitude / 80.0f);
            const float amplitude = cfg->humanizerJitter * 0.2f * scale;
            const float sway_x = std::sin(t * 2.3f) * 0.6f + std::sin(t * 4.7f + 1.1f) * 0.4f;
            const float sway_y = std::cos(t * 2.9f) * 0.6f + std::sin(t * 5.3f + 0.7f) * 0.4f;
            delta.x += sway_x * amplitude;
            delta.y += sway_y * amplitude;
        }

        static std::mt19937 rng(static_cast<unsigned>(GetTickCount64()));
        if (cfg->humanizerOvershoot > 0.0f && magnitude > 24.0f &&
            now - last_overshoot_tick > 450)
        {
            std::uniform_real_distribution<float> chance(0.0f, 100.0f);
            if (chance(rng) < cfg->humanizerOvershoot)
            {
                const float factor = 1.0f + (cfg->humanizerOvershoot / 100.0f);
                delta.x *= factor;
                delta.y *= factor;
                last_overshoot_tick = now;
            }
        }
    }
}
