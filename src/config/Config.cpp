#include "Config.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <stdexcept>

namespace fs = std::filesystem;

namespace
{
    enum class FieldType { Bool, Int, UInt, Float, Color };

    struct Field
    {
        const char* name;
        FieldType   type;
        void*       ptr;
    };

    // Declarative field table — the single source of truth for persistence.
    // Adding a setting = add the member to AppConfig + one line here.
    std::vector<Field> MakeFields(AppConfig& c)
    {
        std::vector<Field> f;
        auto B = [&](const char* n, bool* p)        { f.push_back({ n, FieldType::Bool, p }); };
        auto I = [&](const char* n, int* p)         { f.push_back({ n, FieldType::Int, p }); };
        auto U = [&](const char* n, uint32_t* p)    { f.push_back({ n, FieldType::UInt, p }); };
        auto F = [&](const char* n, float* p)       { f.push_back({ n, FieldType::Float, p }); };
        auto C = [&](const char* n, float* p)       { f.push_back({ n, FieldType::Color, p }); };

        B("aimAssist", &c.aimAssist);        F("aimFov", &c.aimFov);
        F("aimSmoothness", &c.aimSmoothness); U("aimBone", &c.aimBone);
        I("aimType", &c.aimType);            I("aimKey", &c.aimKey);
        B("aimVisibleCheck", &c.aimVisibleCheck); B("aimTeamCheck", &c.aimTeamCheck);
        B("triggerEnabled", &c.triggerEnabled); F("triggerDelay", &c.triggerDelay);
        F("triggerChance", &c.triggerChance); I("triggerKey", &c.triggerKey);
        B("triggerVisible", &c.triggerVisible);   I("triggerMode", &c.triggerMode);
        B("silentAim", &c.silentAim);              F("silentAimFov", &c.silentAimFov);
        F("silentAimChance", &c.silentAimChance);  I("silentAimKey", &c.silentAimKey);
        B("silentAimVisible", &c.silentAimVisible);
        B("humanizerEnabled", &c.humanizerEnabled); I("humanizerPreset", &c.humanizerPreset);
        F("humanizerSmoothing", &c.humanizerSmoothing); F("humanizerJitter", &c.humanizerJitter);
        F("humanizerVariance", &c.humanizerVariance); F("humanizerOvershoot", &c.humanizerOvershoot);
        F("humanizerBreakRate", &c.humanizerBreakRate); B("humanizerFatigue", &c.humanizerFatigue);
        I("targetPriority", &c.targetPriority);  U("targetFilters", &c.targetFilters);
        B("stickyTarget", &c.stickyTarget);      F("targetMaxDistance", &c.targetMaxDistance);
        B("recoilControl", &c.recoilControl);    F("recoilHorizontal", &c.recoilHorizontal);
        I("recoilKey", &c.recoilKey);
        F("recoilVertical", &c.recoilVertical);  B("recoilHumanized", &c.recoilHumanized);
        F("recoilRandomize", &c.recoilRandomize);

        B("espBoxes", &c.espBoxes);          I("espBoxStyle", &c.espBoxStyle);
        I("espKey", &c.espKey);
        B("espBoxOutline", &c.espBoxOutline); C("espBoxColor", c.espBoxColor);
        B("espHealthBar", &c.espHealthBar);  C("espHealthColor", c.espHealthColor);
        B("espNames", &c.espNames);          B("espDistance", &c.espDistance);
        B("espWeapon", &c.espWeapon);        F("espMaxDistance", &c.espMaxDistance);
        B("espSkeleton", &c.espSkeleton);    C("espSkeletonColor", c.espSkeletonColor);
        B("espTracers", &c.espTracers);      C("espTracerColor", c.espTracerColor);
        I("espTracerOrigin", &c.espTracerOrigin);
        B("chamsEnabled", &c.chamsEnabled);  C("chamsColor", c.chamsColor);
        I("chamsMaterial", &c.chamsMaterial);
        B("lootEnabled", &c.lootEnabled);    U("lootFilters", &c.lootFilters);
        B("vehicleEsp", &c.vehicleEsp);      B("airdropEsp", &c.airdropEsp);
        C("lootColor", c.lootColor);         F("lootMaxDistance", &c.lootMaxDistance);
        B("fovCircle", &c.fovCircle);        F("fovCircleRadius", &c.fovCircleRadius);
        C("fovCircleColor", c.fovCircleColor);
        B("crosshairEnabled", &c.crosshairEnabled); I("crosshairStyle", &c.crosshairStyle);
        C("crosshairColor", c.crosshairColor);
        B("hitMarker", &c.hitMarker);        I("hitMarkerSound", &c.hitMarkerSound);
        B("damageNumbers", &c.damageNumbers); B("offscreenArrows", &c.offscreenArrows);
        F("arrowDistance", &c.arrowDistance);
        B("watermark", &c.watermark);        B("fpsCounter", &c.fpsCounter);

        B("speedEnabled", &c.speedEnabled);  F("speedMultiplier", &c.speedMultiplier);
        I("speedKey", &c.speedKey);
        B("flightEnabled", &c.flightEnabled); F("flightSpeed", &c.flightSpeed);
        I("flightKey", &c.flightKey);        B("noClip", &c.noClip);
        I("noClipKey", &c.noClipKey);        B("infiniteJump", &c.infiniteJump);
        I("jumpKey", &c.jumpKey);
        F("jumpPower", &c.jumpPower);        B("gravityEnabled", &c.gravityEnabled);
        F("gravityScale", &c.gravityScale);  F("airControl", &c.airControl);
        B("slideEnabled", &c.slideEnabled);  F("slidePower", &c.slidePower);
        I("slideKey", &c.slideKey);
        B("ladderClimb", &c.ladderClimb);    I("ladderKey", &c.ladderKey);    B("swimSpeedEnabled", &c.swimSpeedEnabled);
        F("swimSpeed", &c.swimSpeed);
        B("animationSpeedEnabled", &c.animationSpeedEnabled); F("animationSpeed", &c.animationSpeed);
        B("emoteLoop", &c.emoteLoop);        I("emoteStyle", &c.emoteStyle);

        B("autoLoot", &c.autoLoot);          B("instantLoot", &c.instantLoot);
        I("lootKey", &c.lootKey);            B("autoPickup", &c.autoPickup);
        I("pickupPriority", &c.pickupPriority);
        B("antiAfk", &c.antiAfk);            F("afkInterval", &c.afkInterval);
        B("autoRespawn", &c.autoRespawn);    B("debugOverlay", &c.debugOverlay);
        B("autoHeal", &c.autoHeal);          F("healThreshold", &c.healThreshold);
        I("healKey", &c.healKey);            B("autoReload", &c.autoReload);
        I("reloadKey", &c.reloadKey);
        B("autoSprint", &c.autoSprint);      B("developerConsole", &c.developerConsole);

        // One persisted entry per bindable row ("hotkey.<id>"), so a new
        // bindable row only needs an entry in Bindings.hpp.
        for (int i = 0; i < Bind::Count; ++i)
            I(Bind::FieldName((Bind::Slot)i), &c.hotkeys[i]);

        I("currentTab", &c.currentTab);      I("themeVariant", &c.themeVariant);
        B("animationsEnabled", &c.animationsEnabled); F("uiAnimationSpeed", &c.uiAnimationSpeed);
        B("compactMode", &c.compactMode);    B("tooltipsEnabled", &c.tooltipsEnabled);
        B("notificationsEnabled", &c.notificationsEnabled);
        I("notificationPosition", &c.notificationPosition);
        B("keybindHud", &c.keybindHud);
        B("streamerMode", &c.streamerMode);  B("vsyncEnabled", &c.vsyncEnabled);
        B("previewOpen", &c.previewOpen);
        B("streamProof", &c.streamProof);    B("alwaysOnTop", &c.alwaysOnTop);
        I("targetFps", &c.targetFps);        I("language", &c.language);
        F("menuScale", &c.menuScale);
        return f;
    }

    std::string FormatModified(const fs::path& path)
    {
        std::error_code ec;
        auto t = fs::last_write_time(path, ec);
        if (ec)
            return "—";
        // file_clock -> system_clock conversion (C++17 compatible approach)
        auto sys = std::chrono::system_clock::now() +
            std::chrono::duration_cast<std::chrono::system_clock::duration>(
                t - fs::file_time_type::clock::now());
        std::time_t tt = std::chrono::system_clock::to_time_t(sys);
        std::tm tm{};
        localtime_s(&tm, &tt);
        char buf[32];
        std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", &tm);
        return buf;
    }

    std::string Trim(const std::string& s)
    {
        size_t a = s.find_first_not_of(" \t\r\n");
        if (a == std::string::npos) return "";
        size_t b = s.find_last_not_of(" \t\r\n");
        return s.substr(a, b - a + 1);
    }

    std::string FormatFloat(float value)
    {
        std::ostringstream stream;
        stream.imbue(std::locale::classic());
        stream << std::setprecision(std::numeric_limits<float>::max_digits10) << value;
        return stream.str();
    }

    float ParseFloat(const std::string& text)
    {
        std::istringstream stream(text);
        stream.imbue(std::locale::classic());
        float value = 0.0f;
        stream >> value;
        if (stream.fail())
            throw std::runtime_error("invalid float");
        return value;
    }
} // namespace

bool* FeatureForSlot(AppConfig& c, Bind::Slot slot)
{
    switch (slot)
    {
#define AGENTLOL_BIND_FEATURE(slotName, id, label, member) case Bind::slotName: return &c.member;
        AGENTLOL_BINDS(AGENTLOL_BIND_FEATURE)
#undef AGENTLOL_BIND_FEATURE
    default:
        return nullptr;
    }
}

bool ConfigsEqual(const AppConfig& a, const AppConfig& b)
{
    AppConfig left = a;
    AppConfig right = b;
    const std::vector<Field> left_fields = MakeFields(left);
    const std::vector<Field> right_fields = MakeFields(right);
    if (left_fields.size() != right_fields.size())
        return false;

    for (size_t i = 0; i < left_fields.size(); ++i)
    {
        const Field& l = left_fields[i];
        const Field& r = right_fields[i];
        switch (l.type)
        {
        case FieldType::Bool:
            if (*static_cast<bool*>(l.ptr) != *static_cast<bool*>(r.ptr))
                return false;
            break;
        case FieldType::Int:
            if (*static_cast<int*>(l.ptr) != *static_cast<int*>(r.ptr))
                return false;
            break;
        case FieldType::UInt:
            if (*static_cast<uint32_t*>(l.ptr) != *static_cast<uint32_t*>(r.ptr))
                return false;
            break;
        case FieldType::Float:
            if (*static_cast<float*>(l.ptr) != *static_cast<float*>(r.ptr))
                return false;
            break;
        case FieldType::Color:
        {
            const float* lc = static_cast<float*>(l.ptr);
            const float* rc = static_cast<float*>(r.ptr);
            for (int j = 0; j < 4; ++j)
                if (lc[j] != rc[j])
                    return false;
            break;
        }
        }
    }
    return true;
}

std::string ConfigManager::SanitizeName(const std::string& raw){
    std::string s = Trim(raw);
    std::string out;
    for (char ch : s)
    {
        unsigned char u = static_cast<unsigned char>(ch);
        if (u < 32 || ch == '<' || ch == '>' || ch == ':' || ch == '"' ||
            ch == '/' || ch == '\\' || ch == '|' || ch == '?' || ch == '*')
            continue;
        out.push_back(ch);
    }
    out = Trim(out);
    if (out.size() > 40)
        out.resize(40);
    return out;
}

void ConfigManager::Initialize(const std::string& configDir)
{
    m_dir = configDir;
    std::error_code ec;
    fs::create_directories(m_dir, ec);

    std::vector<fs::path> files;
    if (fs::exists(m_dir))
    {
        for (auto& entry : fs::directory_iterator(m_dir, ec))
            if (entry.path().extension() == ".cfg")
                files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end());

    for (const auto& path : files)
    {
        NamedConfig cfg;
        if (LoadFromFile(path.string(), cfg))
        {
            cfg.modified = FormatModified(path);
            m_configs.push_back(std::move(cfg));
        }
    }

    if (m_configs.empty())
    {
        NamedConfig def;
        def.name = "default";
        def.modified = "—";
        m_configs.push_back(def);
        SaveToFile(m_configs.back());
    }

    // Prefer the "default" config on first launch if present.
    m_active = 0;
    for (int i = 0; i < (int)m_configs.size(); ++i)
        if (m_configs[i].name == "default") { m_active = i; break; }

    m_working = m_configs[m_active].data;
}

const std::string& ConfigManager::ActiveName() const
{
    static const std::string empty_name;
    if (m_active < 0 || m_active >= (int)m_configs.size())
        return empty_name;
    return m_configs[m_active].name;
}

std::string ConfigManager::PathFor(const std::string& name) const
{
    return (fs::path(m_dir) / (name + ".cfg")).string();
}

bool ConfigManager::SaveActive()
{
    if (m_active < 0 || m_active >= (int)m_configs.size())
        return false;
    m_configs[m_active].data = m_working;
    bool ok = SaveToFile(m_configs[m_active]);
    if (ok)
        m_configs[m_active].modified = FormatModified(PathFor(m_configs[m_active].name));
    return ok;
}

bool ConfigManager::SwitchTo(int index)
{
    if (index < 0 || index >= (int)m_configs.size())
        return false;
    // Reload from disk so external edits are picked up; fall back to memory.
    NamedConfig disk;
    if (LoadFromFile(PathFor(m_configs[index].name), disk))
        m_configs[index].data = disk.data;
    m_active = index;
    m_working = m_configs[index].data;
    return true;
}

bool ConfigManager::Create(const std::string& rawName)
{
    std::string name = SanitizeName(rawName);
    if (name.empty())
        return false;
    for (auto& c : m_configs)
        if (c.name == name)
            return false;

    NamedConfig cfg;
    cfg.name = name;
    cfg.data = m_working;
    cfg.modified = "—";
    m_configs.push_back(cfg);
    int idx = (int)m_configs.size() - 1;
    if (SaveToFile(m_configs[idx]))
        m_configs[idx].modified = FormatModified(PathFor(name));
    m_active = idx;
    return true;
}

bool ConfigManager::Rename(int index, const std::string& rawName)
{
    if (index < 0 || index >= (int)m_configs.size())
        return false;
    std::string name = SanitizeName(rawName);
    if (name.empty() || name == m_configs[index].name)
        return false;
    for (int i = 0; i < (int)m_configs.size(); ++i)
        if (i != index && m_configs[i].name == name)
            return false;

    const std::string old_name = m_configs[index].name;
    const std::string oldPath = PathFor(old_name);
    m_configs[index].name = name;
    if (index == m_active)
        m_configs[index].data = m_working;
    const bool ok = SaveToFile(m_configs[index]);
    if (!ok)
    {
        m_configs[index].name = old_name;
        return false;
    }
    std::error_code ec;
    fs::remove(oldPath, ec);
    m_configs[index].modified = FormatModified(PathFor(name));
    return true;
}

bool ConfigManager::Delete(int index)
{
    if (index < 0 || index >= (int)m_configs.size() || m_configs.size() <= 1)
        return false;
    std::string path = PathFor(m_configs[index].name);
    std::error_code ec;
    fs::remove(path, ec);
    m_configs.erase(m_configs.begin() + index);
    if (m_active >= (int)m_configs.size())
        m_active = (int)m_configs.size() - 1;
    else if (m_active > index)
        m_active -= 1;
    m_working = m_configs[m_active].data;
    return true;
}

bool ConfigManager::SaveToFile(const NamedConfig& cfg) const
{
    std::error_code ec;
    fs::create_directories(m_dir, ec);
    std::ofstream out(PathFor(cfg.name), std::ios::trunc);
    if (!out)
        return false;

    out << "# agent.lol configuration\n";
    out << "name=" << cfg.name << "\n";

    AppConfig copy = cfg.data;
    for (const Field& f : MakeFields(copy))
    {
        out << f.name << "=";
        switch (f.type)
        {
        case FieldType::Bool:  out << (*static_cast<bool*>(f.ptr) ? 1 : 0); break;
        case FieldType::Int:   out << *static_cast<int*>(f.ptr); break;
        case FieldType::UInt:  out << *static_cast<uint32_t*>(f.ptr); break;
        case FieldType::Float: out << FormatFloat(*static_cast<float*>(f.ptr)); break;
        case FieldType::Color:
        {
            float* c = static_cast<float*>(f.ptr);
            out << FormatFloat(c[0]) << "," << FormatFloat(c[1]) << ","
                << FormatFloat(c[2]) << "," << FormatFloat(c[3]);
            break;
        }
        }
        out << "\n";
    }
    return static_cast<bool>(out);
}

bool ConfigManager::LoadFromFile(const std::string& path, NamedConfig& out) const
{
    std::ifstream in(path);
    if (!in)
        return false;

    out = NamedConfig{};
    std::string line;
    // First pass reads name=..., second applies values via field table.
    std::vector<std::pair<std::string, std::string>> kv;
    while (std::getline(in, line))
    {
        line = Trim(line);
        if (line.empty() || line[0] == '#')
            continue;
        size_t eq = line.find('=');
        if (eq == std::string::npos)
            continue;
        kv.emplace_back(line.substr(0, eq), Trim(line.substr(eq + 1)));
    }

    for (auto& [k, v] : kv)
        if (k == "name")
            out.name = v;
    if (out.name.empty())
        out.name = fs::path(path).stem().string();

    for (const Field& f : MakeFields(out.data))
    {
        for (auto& [k, v] : kv)
        {
            if (k != f.name)
                continue;
            try
            {
                switch (f.type)
                {
                case FieldType::Bool:  *static_cast<bool*>(f.ptr) = (v == "1" || v == "true"); break;
                case FieldType::Int:   *static_cast<int*>(f.ptr) = std::stoi(v); break;
                case FieldType::UInt:  *static_cast<uint32_t*>(f.ptr) = static_cast<uint32_t>(std::stoul(v)); break;
                case FieldType::Float: *static_cast<float*>(f.ptr) = ParseFloat(v); break;
                case FieldType::Color:
                {
                    float* c = static_cast<float*>(f.ptr);
                    float vals[4] = { 1, 1, 1, 1 };
                    std::stringstream ss(v);
                    std::string part;
                    int i = 0;
                    while (std::getline(ss, part, ',') && i < 4)
                        vals[i++] = ParseFloat(part);
                    for (int j = 0; j < 4; ++j)
                        c[j] = vals[j];
                    break;
                }
                }
            }
            catch (...) { /* keep default */ }
            break;
        }
    }
    return true;
}
