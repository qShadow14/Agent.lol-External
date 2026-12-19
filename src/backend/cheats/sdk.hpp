#pragma once

#include <windows.h>
#include "../memory/memory.hpp"
#include "../offsets.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace sdk {

namespace off = ::rbxoffsets;

namespace mem {
    inline memory_t* ctx = nullptr;

    template <typename T>
    T read(uintptr_t address) { return ctx ? ctx->read<T>(address) : T{}; }
    inline bool read_buffer(uintptr_t address, void* buf, size_t size) {
        return ctx && ctx->read_buffer(address, buf, size);
    }
    inline uintptr_t base() { return ctx ? static_cast<uintptr_t>(ctx->base) : 0; }
}

inline void init(memory_t& m) { mem::ctx = &m; }
inline void shutdown() { mem::ctx = nullptr; }

inline bool valid(uintptr_t p) { return p > 0x10000 && p < 0x7FFFFFFFFFFF; }

struct Vector2 { float x{}, y{}; };
struct Vector3 { float x{}, y{}, z{}; };
struct Matrix3 { float m[9]{}; };
struct Color3  { float r{}, g{}, b{}; };

inline std::string read_string(uintptr_t address) {
    if (!valid(address)) return {};
    const auto size = mem::read<uint64_t>(address + 0x10);
    const auto cap  = mem::read<uint64_t>(address + 0x18);
    if (size == 0 || size > 4096 || cap < size) return {};
    const uintptr_t data = cap > 15 ? mem::read<uintptr_t>(address) : address;
    if (!valid(data)) return {};

    std::string out(static_cast<size_t>(size), '\0');
    if (!mem::read_buffer(data, out.data(), out.size())) return {};
    return out;
}

namespace detail {
    inline int& child_pointer_shift() { static int value = -1; return value; }
    inline uintptr_t& player_model_offset() { static uintptr_t value = 0; return value; }
    inline uintptr_t& player_team_offset() { static uintptr_t value = 0; return value; }
    inline uint64_t& last_model_scan() { static uint64_t value = 0; return value; }
    inline uint64_t& last_team_scan() { static uint64_t value = 0; return value; }

    inline bool instance_has_identity(uintptr_t address) {
        if (!valid(address)) return false;
        const auto desc = mem::read<uintptr_t>(address + off::Instance::ClassDescriptor);
        if (valid(desc)) {
            const auto cls = read_string(mem::read<uintptr_t>(desc + off::Instance::ClassName));
            if (!cls.empty()) return true;
        }
        const auto container = mem::read<uintptr_t>(address + off::Instance::NameContainer);
        if (valid(container)) {
            const auto name = read_string(container + off::Instance::Name);
            if (!name.empty()) return true;
        }
        return false;
    }
}

class Instance {
public:
    uintptr_t address{};

    Instance() = default;
    explicit Instance(uintptr_t addr) : address(addr) {}

    explicit operator bool() const { return valid(address); }
    bool operator==(const Instance& o) const { return address == o.address; }

    template <typename T>
    T get(uintptr_t offset) const {
        return valid(address) ? mem::read<T>(address + offset) : T{};
    }

    template <typename T>
    T as() const { return T(address); }

    std::string name() const {
        const auto container = get<uintptr_t>(off::Instance::NameContainer);
        return valid(container) ? read_string(container + off::Instance::Name) : "";
    }

    std::string class_name() const {
        const auto desc = get<uintptr_t>(off::Instance::ClassDescriptor);
        if (!valid(desc)) return {};
        return read_string(mem::read<uintptr_t>(desc + off::Instance::ClassName));
    }

    Instance parent() const { return Instance(get<uintptr_t>(off::Instance::Parent)); }

    std::vector<Instance> children() const {
        std::vector<Instance> out;
        const auto list = get<uintptr_t>(off::Instance::ChildrenStart);
        if (!valid(list)) return out;

        const auto begin = mem::read<uintptr_t>(list);
        const auto end   = mem::read<uintptr_t>(list + off::Instance::ChildrenEnd);
        constexpr uintptr_t stride = off::Instance::ChildrenStride;
        if (!valid(begin) || end < begin || (end - begin) / stride > 200000) return out;

        const auto count = (end - begin) / stride;
        if (count == 0) return out;

        int shift = detail::child_pointer_shift();
        if (shift < 0) {
            size_t best_hits = 0;
            const size_t probes = count < 8 ? static_cast<size_t>(count) : 8;
            for (int candidate : { 0, 8 }) {
                size_t hits = 0;
                for (size_t i = 0; i < probes; ++i) {
                    const auto entry = begin + i * stride + static_cast<uintptr_t>(candidate);
                    if (detail::instance_has_identity(mem::read<uintptr_t>(entry)))
                        ++hits;
                }
                if (hits > best_hits) {
                    best_hits = hits;
                    shift = candidate;
                }
            }
            if (shift < 0) return out;
            detail::child_pointer_shift() = shift;
        }

        out.reserve(static_cast<size_t>(count));
        for (auto it = begin; it < end; it += stride) {
            Instance child(mem::read<uintptr_t>(it + static_cast<uintptr_t>(shift)));
            if (child) out.push_back(child);
        }
        return out;
    }

    Instance find_first_child(std::string_view target) const {
        for (auto c : children()) if (c.name() == target) return c;
        return {};
    }

    Instance find_first_child_of_class(std::string_view target) const {
        for (auto c : children()) if (c.class_name() == target) return c;
        return {};
    }

    std::vector<Instance> children_of_class(std::string_view target) const {
        std::vector<Instance> out;
        for (auto c : children()) if (c.class_name() == target) out.push_back(c);
        return out;
    }

    std::vector<Instance> descendants(size_t max = 500000) const {
        std::vector<Instance> out, stack = children();
        std::unordered_set<uintptr_t> seen;
        while (!stack.empty() && out.size() < max) {
            auto cur = stack.back();
            stack.pop_back();
            if (!seen.insert(cur.address).second) continue;
            out.push_back(cur);
            auto kids = cur.children();
            stack.insert(stack.end(), kids.begin(), kids.end());
        }
        return out;
    }

    Instance find_first_descendant(std::string_view target) const {
        for (auto d : descendants()) if (d.name() == target) return d;
        return {};
    }

    std::string full_name() const {
        std::string out = name();
        auto cur = parent();
        for (int depth = 0; cur && depth < 128; ++depth, cur = cur.parent()) {
            if (cur.class_name() == "DataModel") break;
            out = cur.name() + "." + out;
        }
        return out;
    }
};

namespace detail {
    inline bool looks_like_character(const Instance& inst) {
        if (!inst) return false;
        if (inst.class_name() != "Model") return false;
        for (auto child : inst.children()) {
            const auto cls = child.class_name();
            if (cls == "Humanoid" || cls == "HumanoidRootPart") return true;
        }
        return false;
    }

    inline uintptr_t detect_player_model_offset(const Instance& player) {
        if (player_model_offset()) return player_model_offset();
        const uint64_t now = GetTickCount64();
        if (last_model_scan() != 0 && now - last_model_scan() < 400) return 0;
        last_model_scan() = now;
        if (!player) return 0;
        for (uintptr_t offset = 0x100; offset <= 0x400; offset += 8) {
            const auto candidate = player.get<uintptr_t>(offset);
            if (!valid(candidate)) continue;
            if (looks_like_character(Instance(candidate))) {
                player_model_offset() = offset;
                return offset;
            }
        }
        return 0;
    }

    inline uintptr_t detect_player_team_offset(const Instance& player) {
        if (player_team_offset()) return player_team_offset();
        const uint64_t now = GetTickCount64();
        if (last_team_scan() != 0 && now - last_team_scan() < 500) return 0;
        last_team_scan() = now;
        if (!player) return 0;
        for (uintptr_t offset = 0x100; offset <= 0x400; offset += 8) {
            const auto candidate = player.get<uintptr_t>(offset);
            if (!valid(candidate)) continue;
            if (Instance(candidate).class_name() == "Team") {
                player_team_offset() = offset;
                return offset;
            }
        }
        return 0;
    }
}

class Part : public Instance {
public:
    using Instance::Instance;

    uintptr_t primitive() const { return get<uintptr_t>(off::BasePart::Primitive); }

    Vector3 position() const { return prim<Vector3>(off::Primitive::Position); }
    Vector3 size() const     { return prim<Vector3>(off::Primitive::Size); }
    Matrix3 rotation() const { return prim<Matrix3>(off::Primitive::Rotation); }
    float transparency() const { return get<float>(off::BasePart::Transparency); }

private:
    template <typename T>
    T prim(uintptr_t offset) const {
        const auto p = primitive();
        return valid(p) ? mem::read<T>(p + offset) : T{};
    }
};

class Humanoid : public Instance {
public:
    using Instance::Instance;

    float health() const      { return get<float>(off::Humanoid::Health); }
    float max_health() const  { return get<float>(off::Humanoid::MaxHealth); }
    float walk_speed() const  { return get<float>(off::Humanoid::Walkspeed); }
    float jump_power() const  { return get<float>(off::Humanoid::JumpPower); }
    float jump_height() const { return get<float>(off::Humanoid::JumpHeight); }
    float hip_height() const  { return get<float>(off::Humanoid::HipHeight); }
    bool sitting() const      { return get<uint8_t>(off::Humanoid::Sit) != 0; }
    Vector3 move_direction() const { return get<Vector3>(off::Humanoid::MoveDirection); }
};

class Character : public Instance {
public:
    using Instance::Instance;

    Humanoid humanoid() const { return find_first_child_of_class("Humanoid").as<Humanoid>(); }
    Part part(std::string_view n) const { return find_first_child(n).as<Part>(); }
    Part root() const { return part("HumanoidRootPart"); }
    Part head() const { return part("Head"); }

    std::vector<Part> parts() const {
        std::vector<Part> out;
        for (auto c : children()) {
            const auto cls = c.class_name();
            if (cls == "Part" || cls == "MeshPart") out.push_back(c.as<Part>());
        }
        return out;
    }
};

class Player : public Instance {
public:
    using Instance::Instance;

    int64_t user_id() const    { return get<int64_t>(off::Player::UserId); }
    int account_age() const    { return get<int>(off::Player::AccountAge); }
    float max_zoom() const     { return get<float>(off::Player::MaxZoomDistance); }
    float min_zoom() const     { return get<float>(off::Player::MinZoomDistance); }
    Instance model_instance() const {
        uintptr_t offset = detail::player_model_offset();
        if (!offset) {
            const uintptr_t configured = off::Player::ModelInstance;
            if (detail::looks_like_character(Instance(get<uintptr_t>(configured)))) {
                offset = configured;
                detail::player_model_offset() = offset;
            } else {
                offset = detail::detect_player_model_offset(*this);
            }
        }
        if (!offset) return {};
        return Instance(get<uintptr_t>(offset));
    }
    Character character() const { return model_instance().as<Character>(); }
    Instance team() const {
        uintptr_t offset = detail::player_team_offset();
        if (!offset) {
            const uintptr_t configured = off::Player::Team;
            const Instance direct(get<uintptr_t>(configured));
            if (direct && direct.class_name() == "Team") {
                offset = configured;
                detail::player_team_offset() = offset;
            } else {
                offset = detail::detect_player_team_offset(*this);
            }
        }
        if (!offset) return {};
        return Instance(get<uintptr_t>(offset));
    }
};

class Camera : public Instance {
public:
    using Instance::Instance;

    Vector3 position() const  { return get<Vector3>(off::Camera::Position); }
    Matrix3 rotation() const  { return get<Matrix3>(off::Camera::Rotation); }
    float fov() const         { return get<float>(off::Camera::FieldOfView); }
};

class Workspace : public Instance {
public:
    using Instance::Instance;

    Camera camera() const { return Camera(get<uintptr_t>(off::Workspace::CurrentCamera)); }
    double game_time() const { return get<double>(off::Workspace::DistributedGameTime); }
};

class Players : public Instance {
public:
    using Instance::Instance;

    std::vector<Player> get_players() const {
        std::vector<Player> out;
        for (auto c : children_of_class("Player")) out.push_back(c.as<Player>());
        return out;
    }

    Player local_player() const {
        return Player(get<uintptr_t>(off::Players::LocalPlayer));
    }

    Player find(std::string_view n) const {
        for (auto p : get_players()) if (p.name() == n) return p;
        return {};
    }
};

class Lighting : public Instance {
public:
    using Instance::Instance;

    float brightness() const { return get<float>(off::Lighting::Brightness); }
    float fog_start() const  { return get<float>(off::Lighting::FogStart); }
    float fog_end() const    { return get<float>(off::Lighting::FogEnd); }
    Color3 ambient() const   { return get<Color3>(off::Lighting::Ambient); }
    Color3 fog_color() const { return get<Color3>(off::Lighting::FogColor); }
};

class DataModel : public Instance {
public:
    using Instance::Instance;

    static DataModel get_current() {
        const auto fake = mem::read<uintptr_t>(mem::base() + off::FakeDataModel::Pointer);
        if (!valid(fake)) return {};
        return DataModel(mem::read<uintptr_t>(fake + off::FakeDataModel::RealDataModel));
    }

    int64_t place_id() const   { return get<int64_t>(off::DataModel::PlaceId); }
    int64_t game_id() const    { return get<int64_t>(off::DataModel::GameId); }
    int64_t creator_id() const { return get<int64_t>(off::DataModel::CreatorId); }

    std::vector<Instance> get_services() const { return children(); }

    Instance get_service(std::string_view cls) const { return find_first_child_of_class(cls); }

    template <typename T>
    T service(std::string_view cls) const { return get_service(cls).as<T>(); }

    Workspace workspace() const          { return service<Workspace>("Workspace"); }
    Players players() const              { return service<Players>("Players"); }
    Lighting lighting() const            { return service<Lighting>("Lighting"); }
    Instance replicated_storage() const  { return get_service("ReplicatedStorage"); }
    Instance replicated_first() const    { return get_service("ReplicatedFirst"); }
    Instance starter_gui() const         { return get_service("StarterGui"); }
    Instance starter_pack() const        { return get_service("StarterPack"); }
    Instance starter_player() const      { return get_service("StarterPlayer"); }
    Instance teams() const               { return get_service("Teams"); }
    Instance sound_service() const       { return get_service("SoundService"); }
    Instance core_gui() const            { return get_service("CoreGui"); }
    Instance text_chat_service() const   { return get_service("TextChatService"); }
    Instance user_input_service() const  { return get_service("UserInputService"); }
    Instance run_service() const         { return get_service("RunService"); }
    Instance tween_service() const       { return get_service("TweenService"); }
    Instance http_service() const        { return get_service("HttpService"); }
};

inline std::vector<Player> get_players() {
    return DataModel::get_current().players().get_players();
}

inline std::vector<Instance> get_services() {
    return DataModel::get_current().get_services();
}

inline Character get_character(const Player& player) {
    return player.character();
}

inline Character get_local_character() {
    return DataModel::get_current().players().local_player().character();
}

} // namespace sdk