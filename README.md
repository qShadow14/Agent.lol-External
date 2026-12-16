# agent.lol — external frontend

Premium, compact (700×500, min 650×450) black-and-white desktop UI built with
C++17, Dear ImGui (Win32 + DirectX 11) and CMake. The executable is
`agent-lol-external.exe`.

This is a **frontend-only** project: all settings are mock state with
placeholder callbacks. The UI stays fully functional with no backend attached.

## Build

Requires Windows 10/11, Visual Studio 2022/2026 (MSVC) and CMake 3.20+.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64   # or "Visual Studio 18 2026"
cmake --build build --config Release
.\build\Release\agent-lol-external.exe
```

Assets in `assets/` (the supplied `logo-64.svg` / `logo-32.svg`) are copied
next to the executable by a post-build step, and named configurations are
stored in a `configs/` folder beside the exe.

## Architecture

| Area | Responsibility |
| --- | --- |
| `src/application/` | Borderless Win32 window, DX11 device, main loop, custom chrome hit-testing |
| `src/ui/Theme.*` | Single source of truth for the monochrome palette, metrics and fonts |
| `src/ui/Animation.*` | Centralized damping/easing engine used by every widget |
| `src/ui/Components/` | Reusable primitives: `Toggle`, `Slider`, `Dropdown`, `MultiDropdown`, `Keybind`, `ColorPicker`, `Button`, sections/tabs, notifications, tooltips |
| `src/ui/Navigation.*` | Sidebar: brand mark, animated selection indicator, hand-drawn tab icons, privacy-aware account footer |
| `src/ui/Renderer.*` | Frame shell: sidebar + header + content dispatch, preference sync |
| `src/pages/` | One render function per tab (`RenderCombatTab`, …) composed only from components |
| `src/config/` | `AppConfig` settings model + `ConfigManager` (create/rename/delete/switch, `configs/*.cfg` persistence) |
| `src/backend/` | `IBackend` seam with a mock implementation — swap in a real backend without touching pages/components |

Brand logos are rendered from the original SVG path data (`src/ui/Logo.*`),
preserving the supplied artwork and proportions — no redrawn substitutes.

## Extending the UI

Add a setting to `AppConfig` (+ one line in the serialization table in
`Config.cpp`), then use a component in a page:

```cpp
UI::Toggle("Example setting", &cfg.example);
UI::Slider("Example value", &cfg.value, 0.0f, 100.0f);
UI::Dropdown("Example selection", &cfg.selection, { "Low", "Medium", "High" });
```

Every component supports descriptions (tooltips), disabled state, hover and
press animations through the shared animation engine.
