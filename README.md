# agent.lol — external frontend

Premium, compact (700×500, min 650×450) black-and-white desktop UI built with
C++17, Dear ImGui (Win32 + DirectX 11) and CMake. The executable is
`agent-lol-external.exe`.

The UI is separate from an attachable backend layer. The backend opens a
handle to `RobloxPlayerBeta.exe`, reads game memory through direct syscalls
with ntdll fallbacks, lists players in the roster, and runs aim assist when
its key is held. Nothing is injected into the Roblox process; input is moved
with `SendInput`.

## Build

Requires Windows 10/11, Visual Studio 2022/2026 (MSVC) and CMake 3.20+.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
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
| `src/ui/Navigation.*` | Top navigation bar: brand mark, animated selection indicator, Lucide tab icons |
| `src/ui/Renderer.*` | Frame shell: header + content dispatch, preference sync, setting-change notifications |
| `src/pages/` | One render function per tab (`RenderCombatTab`, …) composed only from components |
| `src/config/` | `AppConfig` settings model + `ConfigManager` (create/rename/delete/switch, `configs/*.cfg` persistence) |
| `src/backend/` | `IBackend` seam with the native `Backend`: Roblox attach, player roster, aimbot, mouse input |
| `src/backend/cheats/` | `sdk` object-graph wrappers, view-matrix projection, target selection and aim logic |
| `src/backend/memory/` | Process discovery, syscall numbers resolved at runtime, direct syscall stubs with ntdll fallback |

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

Bindable rows are declared in `src/config/Bindings.hpp`; each entry creates
the hotkey slot, its persisted `hotkey.<id>` field and the overlay label.
