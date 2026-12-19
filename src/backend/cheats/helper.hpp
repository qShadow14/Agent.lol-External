#pragma once
#include "../memory/memory.hpp"
#include "../offsets.hpp"
#include "./sdk.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <utility>
#include <windows.h>

namespace off = ::rbxoffsets;

namespace roblox
{
    struct Vec2 { float x, y; };
    struct Vec3 { float x, y, z; };

    inline Vec3 operator+(const Vec3& a, const Vec3& b)
    {
        return Vec3{ a.x + b.x, a.y + b.y, a.z + b.z };
    }

    inline Vec3 operator*(const Vec3& a, float scale)
    {
        return Vec3{ a.x * scale, a.y * scale, a.z * scale };
    }

    using RViewMatrix = std::array<float, 16>;

    namespace ViewMatrix
    {
        inline bool FiniteVec(const Vec3& v)
        {
            return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
        }

        inline float Length(const Vec3& v)
        {
            return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
        }

        inline std::optional<Vec2> ProjectRows(const Vec3& p, const RViewMatrix& m,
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

        inline std::optional<Vec2> ProjectColumns(const Vec3& p, const RViewMatrix& m,
                                                  float width, float height)
        {
            constexpr float MinW = 0.001f;

            if (!(width > 0.f) || !(height > 0.f))
                return std::nullopt;

            const float x = m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12];
            const float y = m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13];
            const float w = m[3] * p.x + m[7] * p.y + m[11] * p.z + m[15];
            if (!std::isfinite(w) || w < MinW)
                return std::nullopt;

            const Vec2 out{
                (1.f + x / w) * width * 0.5f,
                (1.f - y / w) * height * 0.5f
            };
            if (!std::isfinite(out.x) || !std::isfinite(out.y))
                return std::nullopt;

            return out;
        }

        inline std::optional<Vec2> WorldToScreen(const Vec3& p, const RViewMatrix& m,
                                                 float width, float height)
        {
            return ProjectRows(p, m, width, height);
        }

        inline std::optional<RViewMatrix> ReadViewMatrix(HANDLE process, std::uintptr_t, std::uintptr_t base)
        {
            const auto read = [process](std::uintptr_t address, void* out, SIZE_T size) {
                SIZE_T n = 0;
                return ReadProcessMemory(process, reinterpret_cast<LPCVOID>(address),
                                         out, size, &n) && n == size;
            };

            std::uintptr_t engine = 0;
            if (!read(base + off::VisualEngine::Pointer, &engine, sizeof engine) || !engine)
                return std::nullopt;

            RViewMatrix m{};
            if (!read(engine + off::VisualEngine::ViewMatrix, m.data(), sizeof m))
                return std::nullopt;

            if (!std::all_of(m.begin(), m.end(), [](float v) { return std::isfinite(v); }))
                return std::nullopt;

            return m;
        }

        struct ViewProjection
        {
            enum class Kind { None, MatrixRows, MatrixColumns, Camera };

            Kind kind = Kind::None;
            RViewMatrix matrix{};
            Vec3 camera_position{};
            Vec3 camera_right{};
            Vec3 camera_up{};
            Vec3 camera_forward{};
            float fov = 70.0f;
            int fov_source = 0;
            std::uintptr_t engine = 0;
            std::uintptr_t engine_pointer_offset = 0;
            std::uintptr_t matrix_offset = 0;
            bool camera_ready = false;
            int child_shift = -1;

            std::optional<Vec2> ProjectWithCamera(const Vec3& p, float width, float height) const
            {
                if (!(width > 0.f) || !(height > 0.f))
                    return std::nullopt;

                const float dx = p.x - camera_position.x;
                const float dy = p.y - camera_position.y;
                const float dz = p.z - camera_position.z;
                const float x = dx * camera_right.x + dy * camera_right.y + dz * camera_right.z;
                const float y = dx * camera_up.x + dy * camera_up.y + dz * camera_up.z;
                const float z = dx * camera_forward.x + dy * camera_forward.y + dz * camera_forward.z;
                if (!std::isfinite(z) || z <= 0.05f)
                    return std::nullopt;

                const float tan_half = std::tan(fov * 3.14159265358979323846f / 360.f);
                if (!(tan_half > 0.f))
                    return std::nullopt;

                const float aspect = width / height;
                const float x_ndc = (x / z) / (tan_half * aspect);
                const float y_ndc = (y / z) / tan_half;
                const Vec2 out{
                    (1.f + x_ndc) * width * 0.5f,
                    (1.f - y_ndc) * height * 0.5f
                };
                if (!std::isfinite(out.x) || !std::isfinite(out.y))
                    return std::nullopt;
                return out;
            }

            std::optional<Vec2> Project(const Vec3& p, float width, float height) const
            {
                if (kind == Kind::MatrixRows)
                    return ProjectRows(p, matrix, width, height);
                if (kind == Kind::MatrixColumns)
                    return ProjectColumns(p, matrix, width, height);
                if (kind == Kind::Camera)
                    return ProjectWithCamera(p, width, height);
                return std::nullopt;
            }
        };

        inline const char* KindName(ViewProjection::Kind kind)
        {
            switch (kind)
            {
            case ViewProjection::Kind::MatrixRows: return "engine-rows";
            case ViewProjection::Kind::MatrixColumns: return "engine-columns";
            case ViewProjection::Kind::Camera: return "camera-cframe";
            default: return "none";
            }
        }

        inline bool ReadEngineMatrix(HANDLE process, std::uintptr_t base,
                                     std::uintptr_t pointer_offset, std::uintptr_t matrix_offset,
                                     RViewMatrix& out, std::uintptr_t& engine_out)
        {
            const auto read = [process](std::uintptr_t address, void* buf, SIZE_T size) {
                SIZE_T done = 0;
                return ReadProcessMemory(process, reinterpret_cast<LPCVOID>(address), buf, size, &done) && done == size;
            };

            std::uintptr_t engine = 0;
            if (!read(base + pointer_offset, &engine, sizeof engine) || !sdk::valid(engine))
                return false;

            RViewMatrix matrix{};
            if (!read(engine + matrix_offset, matrix.data(), sizeof matrix))
                return false;
            if (!std::all_of(matrix.begin(), matrix.end(), [](float v) { return std::isfinite(v); }))
                return false;

            bool nonzero = false;
            for (float v : matrix)
            {
                if (v != 0.f)
                {
                    nonzero = true;
                    break;
                }
            }
            if (!nonzero)
                return false;

            out = matrix;
            engine_out = engine;
            return true;
        }

        inline ViewProjection BuildViewProjection(HANDLE process, std::uintptr_t base,
                                                  const sdk::Camera& camera, const sdk::Player& local_player,
                                                  float width, float height)
        {
            ViewProjection vp;
            vp.engine = sdk::mem::read<std::uintptr_t>(base + off::VisualEngine::Pointer);
            vp.engine_pointer_offset = off::VisualEngine::Pointer;
            vp.matrix_offset = off::VisualEngine::ViewMatrix;
            vp.child_shift = sdk::detail::child_pointer_shift();

            if (camera && sdk::valid(camera.address))
            {
                const auto pos = camera.position();
                const auto rot = camera.rotation();
                const Vec3 right{ rot.m[0], rot.m[3], rot.m[6] };
                const Vec3 up{ rot.m[1], rot.m[4], rot.m[7] };
                const Vec3 forward{ -rot.m[2], -rot.m[5], -rot.m[8] };
                const Vec3 position{ pos.x, pos.y, pos.z };
                const float right_len = Length(right);
                const float up_len = Length(up);
                const float forward_len = Length(forward);
                if (FiniteVec(position) && FiniteVec(right) && FiniteVec(up) && FiniteVec(forward) &&
                    right_len > 0.5f && right_len < 1.5f &&
                    up_len > 0.5f && up_len < 1.5f &&
                    forward_len > 0.5f && forward_len < 1.5f)
                {
                    vp.camera_position = position;
                    vp.camera_right = right;
                    vp.camera_up = up;
                    vp.camera_forward = forward;
                    vp.camera_ready = true;
                }
            }

            constexpr float radians_to_degrees = 57.29577951308232f;
            const float camera_fov = camera ? camera.get<float>(off::Camera::FieldOfView) : 0.f;
            if (std::isfinite(camera_fov) && camera_fov >= 10.f && camera_fov <= 150.f)
            {
                vp.fov = camera_fov;
                vp.fov_source = 1;
            }
            else if (std::isfinite(camera_fov) && camera_fov >= 0.1f && camera_fov <= 3.0f)
            {
                vp.fov = camera_fov * radians_to_degrees;
                vp.fov_source = 1;
            }
            else
            {
                const float player_fov = local_player ? local_player.get<float>(off::Player::CameraFieldOfView) : 0.f;
                if (std::isfinite(player_fov) && player_fov >= 10.f && player_fov <= 150.f)
                {
                    vp.fov = player_fov;
                    vp.fov_source = 2;
                }
                else
                {
                    vp.fov = 70.f;
                    vp.fov_source = 3;
                }
            }

            static bool resolved = false;
            static ViewProjection::Kind cached_kind = ViewProjection::Kind::None;
            static std::uintptr_t cached_pointer_offset = 0;
            static std::uintptr_t cached_matrix_offset = 0;

            if (!resolved)
            {
                resolved = true;
                const std::uintptr_t pointer_candidates[] = {
                    off::VisualEngine::Pointer, 0x8158b80u, 0x8896b98u
                };
                const std::uintptr_t matrix_candidates[] = {
                    off::VisualEngine::ViewMatrix, 0x150u, 0x170u, 0x130u
                };
                const float center_x = width * 0.5f;
                const float center_y = height * 0.5f;
                const float tol_x = std::max(12.f, width * 0.03f);
                const float tol_y = std::max(12.f, height * 0.03f);

                const auto project_kind = [&](ViewProjection::Kind kind, const RViewMatrix& m, const Vec3& pt) {
                    if (kind == ViewProjection::Kind::MatrixColumns)
                        return ProjectColumns(pt, m, width, height);
                    return ProjectRows(pt, m, width, height);
                };
                const auto valid_kind = [&](ViewProjection::Kind kind, const RViewMatrix& m) {
                    if (!vp.camera_ready)
                        return kind == ViewProjection::Kind::MatrixRows;
                    const auto center = project_kind(kind, m, vp.camera_position + vp.camera_forward * 10.f);
                    if (!center ||
                        std::fabs(center->x - center_x) > tol_x ||
                        std::fabs(center->y - center_y) > tol_y)
                        return false;
                    const auto right_pt = project_kind(kind, m,
                        vp.camera_position + vp.camera_forward * 10.f + vp.camera_right * 2.f);
                    if (!right_pt || right_pt->x <= center_x + 1.f)
                        return false;
                    const auto up_pt = project_kind(kind, m,
                        vp.camera_position + vp.camera_forward * 10.f + vp.camera_up * 2.f);
                    if (!up_pt || up_pt->y >= center_y - 1.f)
                        return false;
                    return true;
                };

                for (std::uintptr_t pointer_offset : pointer_candidates)
                {
                    for (std::uintptr_t matrix_offset : matrix_candidates)
                    {
                        RViewMatrix matrix{};
                        std::uintptr_t engine = 0;
                        if (!ReadEngineMatrix(process, base, pointer_offset, matrix_offset, matrix, engine))
                            continue;
                        const ViewProjection::Kind kinds[] = {
                            ViewProjection::Kind::MatrixRows, ViewProjection::Kind::MatrixColumns
                        };
                        for (ViewProjection::Kind kind : kinds)
                        {
                            if (valid_kind(kind, matrix))
                            {
                                cached_kind = kind;
                                cached_pointer_offset = pointer_offset;
                                cached_matrix_offset = matrix_offset;
                                vp.engine = engine;
                                break;
                            }
                        }
                        if (cached_kind != ViewProjection::Kind::None)
                            break;
                    }
                    if (cached_kind != ViewProjection::Kind::None)
                        break;
                }
            }

            if (cached_kind != ViewProjection::Kind::None)
            {
                RViewMatrix matrix{};
                std::uintptr_t engine = 0;
                if (ReadEngineMatrix(process, base, cached_pointer_offset, cached_matrix_offset, matrix, engine))
                {
                    vp.kind = cached_kind;
                    vp.matrix = matrix;
                    vp.engine = engine;
                    vp.engine_pointer_offset = cached_pointer_offset;
                    vp.matrix_offset = cached_matrix_offset;
                    return vp;
                }
            }

            if (vp.camera_ready)
            {
                vp.kind = ViewProjection::Kind::Camera;
                if (cached_pointer_offset)
                    vp.engine_pointer_offset = cached_pointer_offset;
                if (cached_matrix_offset)
                    vp.matrix_offset = cached_matrix_offset;
            }

            return vp;
        }
    }

    namespace Players
    {
        inline std::vector<sdk::Player> getPlayers() { return sdk::get_players(); }

        inline sdk::Player getLplr()
        {
            return sdk::DataModel::get_current().players().local_player();
        }

        inline sdk::Player findPlr(std::string_view name)
        {
            return sdk::DataModel::get_current().players().find(name);
        }

        inline sdk::Character getChar(const sdk::Player& p) { return p.character(); }

        inline sdk::Character getLocalChar()
        {
            return getLplr().character();
        }

        inline sdk::Part getLocalRoot()
        {
            return getLocalChar().root();
        }

        inline sdk::Part getLocalHead()
        {
            return getLocalChar().head();
        }

        inline sdk::Humanoid getLocalHumanoid()
        {
            return getLocalChar().humanoid();
        }

        inline std::vector<std::pair<sdk::Player, sdk::Character>> getAllChars()
        {
            std::vector<std::pair<sdk::Player, sdk::Character>> out;
            for (auto& p : getPlayers()) out.emplace_back(p, p.character());
            return out;
        }

        inline std::vector<sdk::Character> getAllCharModels()
        {
            std::vector<sdk::Character> out;
            for (auto& p : getPlayers())
            {
                auto c = p.character();
                if (c) out.push_back(c);
            }
            return out;
        }

        inline std::optional<float> distanceTo(const sdk::Player& target)
        {
            auto lr = getLocalRoot();
            auto tr = target.character().root();
            if (!lr || !tr) return std::nullopt;

            const auto a = lr.position();
            const auto b = tr.position();
            const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
            return std::sqrt(dx * dx + dy * dy + dz * dz);
        }

        template <typename Pred>
        inline std::vector<sdk::Player> filter(Pred&& pred)
        {
            std::vector<sdk::Player> out;
            for (auto& p : getPlayers()) if (pred(p)) out.push_back(p);
            return out;
        }

        inline std::vector<sdk::Player> nearby(float radius)
        {
            std::vector<sdk::Player> out;
            auto lr = getLocalRoot();
            if (!lr) return out;
            const auto origin = lr.position();

            for (auto& p : getPlayers())
            {
                auto tr = p.character().root();
                if (!tr) continue;
                const auto t = tr.position();
                const float dx = origin.x - t.x, dy = origin.y - t.y, dz = origin.z - t.z;
                if (dx * dx + dy * dy + dz * dz <= radius * radius) out.push_back(p);
            }
            return out;
        }
    }
}

namespace mouse
{
    inline void MoveAbs(int x, int y)
    {
        SetCursorPos(x, y);
    }

    inline bool MoveRel(LONG dx, LONG dy)
    {
        INPUT in{};
        in.type = INPUT_MOUSE;
        in.mi.dx = dx;
        in.mi.dy = dy;
        in.mi.dwFlags = MOUSEEVENTF_MOVE;
        return SendInput(1, &in, sizeof(INPUT)) == 1;
    }

    inline void LeftClick()
    {
        INPUT inputs[2] = {};
        inputs[0].type = INPUT_MOUSE;
        inputs[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
        inputs[1].type = INPUT_MOUSE;
        inputs[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
        SendInput(2, inputs, sizeof(INPUT));
    }
}
