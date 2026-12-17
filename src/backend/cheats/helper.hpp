#pragma once
#include <../memory/memory.hpp>
#include <../offsets.hpp>
#include <array>
#include <cmath>
#include <optional>
#include <windows.h>

namespace roblox
{
    struct Vec2 { float x, y; };
    struct Vec3 { float x, y, z; };
    using RViewMatrix = std::array<float, 16>;

    namespace ViewMatrix
    {
        inline std::optional<Vec2> WorldToScreen(const Vec3& p, const RViewMatrix& m,
         float width, float height)
        {
            constexpr float MinW = 0.001f;

            if (!(width > 0.f) || !(height > 0.f))
                return std::nullopt;

            const auto row = [&](int r) {
                const int i = r * 4;
                return m[i] * p.x + m[i + 1] * p.y + m[i + 2] * p.z + m[i + 3];
            };

            const float w = row(3);
            if (!std::isfinite(w) || w < MinW)
                return std::nullopt;

            const Vec2 out{
                (1.f + row(0) / w) * width * 0.5f,
                (1.f - row(1) / w) * height * 0.5f
            };
            if (!std::isfinite(out.x) || !std::isfinite(out.y))
                return std::nullopt;

            return out;
        }

        inline std::optional<RViewMatrix> ReadViewMatrix(HANDLE process, std::uintptr_t, std::uintptr_t base)
        {
            static_assert(sizeof(::ViewMatrix) == 16 * sizeof(float));
            if constexpr (Offsets::VisualEnginePointer == 0 || Offsets::ViewMatrix == 0)
                return std::nullopt;

            const auto read = [process](std::uintptr_t address, void* out, SIZE_T size) {
                SIZE_T n = 0;
                return ReadProcessMemory(process, reinterpret_cast<LPCVOID>(address),
                                        out, size, &n) && n == size;
            };

            std::uintptr_t engine = 0;
            if (!read(base + Offsets::VisualEnginePointer, &engine, sizeof engine) || !engine)
                return std::nullopt;

            ::ViewMatrix m{};
            if (!read(engine + Offsets::ViewMatrix, m.data(), sizeof m))
                return std::nullopt;

            if (!std::ranges::all_of(m, [](float v) { return std::isfinite(v); }))
                return std::nullopt;

            return m;
        }
    }
}

namespace mouse
{
    // REMINDER ⚠️: Always run this in main or everything brokes: 
    // "SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);"

    inline void MoveAbs(int x, int y)
    {
        SetCursorPos(x, y); // Simple ahh function 😭
    }

    inline void MoveRel(LONG dx, LONG dy)
    {
        INPUT in{};
        in.type = INPUT_MOUSE;
        in.mi.dx = dx;
        in.mi.dy = dy;
        in.mi.dwFlags = MOUSEEVENTF_MOVE;
        SendInput(1, &in, sizeof(INPUT));
    }

    void LeftClick() {
        INPUT inputs[2] = {};
        inputs[0].type = INPUT_MOUSE;
        inputs[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
        inputs[1].type = INPUT_MOUSE;
        inputs[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
        SendInput(2, inputs, sizeof(INPUT));
    }
}
