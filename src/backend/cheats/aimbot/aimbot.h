#pragma once

#include "../../memory/memory.hpp"
#include "../../cheats/sdk.hpp"
#include "../../../config/Config.hpp"
#include "../../../config/AimPoints.hpp"
#include "../helper.hpp"
#include <optional>
#include <vector>
#include <string_view>

namespace aimbot
{
    struct Target
    {
        sdk::Player player;
        sdk::Character character;
        sdk::Part aim_part;
        sdk::Vector3 world_pos;
        roblox::Vec2 screen_pos;
        float distance_3d;
        float fov_distance;
        float health;
    };

    enum class AimType : int { Linear = 0, Exponential = 1, Smooth = 2 };
    enum class TargetPriority : int { Crosshair = 0, Distance = 1, Health = 2 };

    class Aimbot
    {
    public:
        explicit Aimbot(memory_t& mem, const AppConfig& cfg, int screen_width, int screen_height);

        void Update();
        void SetConfig(const AppConfig& cfg);
        void SetScreenDimensions(int width, int height);

    private:
        std::optional<Target> SelectTarget();
        std::vector<Target> GatherCandidates();
        bool ValidateTarget(const Target& t) const;
        sdk::Part GetBestAimPart(const sdk::Character& character) const;
        float GetBonePriority(int bone_idx) const;
        bool IsR15(const sdk::Character& character) const;

        void AimAt(const Target& target);
        roblox::Vec2 CalculateDelta(const roblox::Vec2& target) const;
        void ApplySmoothing(roblox::Vec2& delta) const;
        void ApplyHumanizer(roblox::Vec2& delta);

        memory_t& mem;
        const AppConfig* cfg;
        int screen_width;
        int screen_height;
        std::optional<Target> sticky_target;
        uint64_t last_shot_time;
        uint64_t last_overshoot_tick = 0;
        roblox::ViewMatrix::ViewProjection projection;
    };
}