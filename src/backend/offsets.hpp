#pragma once
#include <cstdint>

namespace rbxoffsets {

namespace VisualEngine {
    inline constexpr uintptr_t Pointer = 0x8158b80;
    inline constexpr uintptr_t ViewMatrix = 0x150;
    inline constexpr uintptr_t FakeDataModel = 0x1d8;
    inline constexpr uintptr_t Dimensions = 0x0;
}

namespace FakeDataModel {
    inline constexpr uintptr_t Pointer = 0x940d350;
    inline constexpr uintptr_t RealDataModel = 0x1f8;
}

namespace DataModel {
    inline constexpr uintptr_t PlaceId = 0x1a8;
    inline constexpr uintptr_t GameId = 0x1a0;
    inline constexpr uintptr_t CreatorId = 0x198;
}

namespace Workspace {
    inline constexpr uintptr_t DistributedGameTime = 0x4f0;
    inline constexpr uintptr_t CurrentCamera = 0x4d0;
}

namespace Lighting {
    inline constexpr uintptr_t Brightness = 0x104;
    inline constexpr uintptr_t FogStart = 0x11c;
    inline constexpr uintptr_t FogEnd = 0x118;
    inline constexpr uintptr_t Ambient = 0xb8;
    inline constexpr uintptr_t FogColor = 0xdc;
}

namespace Camera {
    inline constexpr uintptr_t Position = 0xe4;
    inline constexpr uintptr_t Rotation = 0xc0;
    inline constexpr uintptr_t CFrame = 0xc0;
    inline constexpr uintptr_t FieldOfView = 0x128;
}

namespace Players {
    inline constexpr uintptr_t LocalPlayer = 0x118;
    inline constexpr uintptr_t RespawnTime = 0x138;
}

namespace Player {
    inline constexpr uintptr_t LocalPlayer = 0x118;
    inline constexpr uintptr_t UserId = 0x2d8;
    inline constexpr uintptr_t HealthDisplayDistance = 0x3d0;
    inline constexpr uintptr_t NameDisplayDistance = 0x3e0;
    inline constexpr uintptr_t ModelInstance = 0x2d0;
    inline constexpr uintptr_t Team = 0x2a0;
    inline constexpr uintptr_t AccountAge = 0x394;
    inline constexpr uintptr_t MinZoomDistance = 0x3a4;
    inline constexpr uintptr_t MaxZoomDistance = 0x3a0;
    inline constexpr uintptr_t CameraFieldOfView = 0x39c;
    inline constexpr uintptr_t TeamColor = 0x3ec;
}

namespace Humanoid {
    inline constexpr uintptr_t MaxHealth = 0x1a0;
    inline constexpr uintptr_t Health = 0x184;
    inline constexpr uintptr_t Walkspeed = 0x1c8;
    inline constexpr uintptr_t WalkSpeed = 0x1c8;
    inline constexpr uintptr_t JumpPower = 0x19c;
    inline constexpr uintptr_t JumpHeight = 0x198;
    inline constexpr uintptr_t MaxSlopeAngle = 0x1a4;
    inline constexpr uintptr_t HealthDisplayDistance = 0x17c;
    inline constexpr uintptr_t NameDisplayDistance = 0x1a8;
    inline constexpr uintptr_t MoveDirection = 0x134;
    inline constexpr uintptr_t Jump = 0x1d4;
    inline constexpr uintptr_t Sit = 0x1d7;
    inline constexpr uintptr_t PlatformStand = 0x1d5;
    inline constexpr uintptr_t HipHeight = 0x188;
}

namespace Instance {
    inline constexpr uintptr_t NameContainer = 0x68;
    inline constexpr uintptr_t Name = 0x0;
    inline constexpr uintptr_t ChildrenStart = 0x70;
    inline constexpr uintptr_t ChildrenEnd = 0x8;
    inline constexpr uintptr_t ChildrenStride = 0x10;
    inline constexpr uintptr_t Parent = 0x60;
    inline constexpr uintptr_t ClassDescriptor = 0x18;
    inline constexpr uintptr_t ClassName = 0x8;
}

namespace Primitive {
    inline constexpr uintptr_t Validate = 0x6;
    inline constexpr uintptr_t Position = 0xd4;
    inline constexpr uintptr_t Rotation = 0xb0;
    inline constexpr uintptr_t Size = 0x1c4;
}

namespace BasePart {
    inline constexpr uintptr_t Primitive = 0x178;
    inline constexpr uintptr_t Transparency = 0x118;
}

}
