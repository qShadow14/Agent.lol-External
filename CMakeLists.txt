cmake_minimum_required(VERSION 3.20)
project(agent-lol-external CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# ---------------------------------------------------------------------------
# Dear ImGui (vendored in external/imgui, Win32 + DirectX 11 backends)
# ---------------------------------------------------------------------------
set(IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/external/imgui)
if(NOT EXISTS ${IMGUI_DIR}/imgui.h)
    message(FATAL_ERROR "Dear ImGui not found in external/imgui. Run: git clone --depth 1 --branch v1.91.9b https://github.com/ocornut/imgui.git external/imgui")
endif()

add_library(imgui STATIC
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_win32.cpp
    ${IMGUI_DIR}/backends/imgui_impl_dx11.cpp
)
target_include_directories(imgui PUBLIC ${IMGUI_DIR} ${IMGUI_DIR}/backends)
target_compile_definitions(imgui PUBLIC IMGUI_DEFINE_MATH_OPERATORS)
target_link_libraries(imgui PUBLIC d3d11 dxgi dwmapi)

if(WIN32)
    enable_language(ASM_MASM)
endif()

# ---------------------------------------------------------------------------
# agent.lol external (frontend only — see src/backend for the backend seam)
# ---------------------------------------------------------------------------
set(SOURCES
    src/main.cpp
    src/application/Application.cpp
    src/application/Window.cpp
    src/ui/Theme.cpp
    src/ui/Animation.cpp
    src/ui/Logo.cpp
    src/ui/Icons.cpp
    src/ui/Navigation.cpp
    src/ui/AuthOverlay.cpp
    src/ui/GlbModel.cpp
    src/ui/PreviewWindow.cpp
    src/ui/KeybindHud.cpp
    src/ui/NotificationHost.cpp
    src/ui/Renderer.cpp
    src/ui/Components/Toggle.cpp
    src/ui/Components/Slider.cpp
    src/ui/Components/Dropdown.cpp
    src/ui/Components/Keybind.cpp
    src/ui/Components/ColorPicker.cpp
    src/ui/Components/Button.cpp
    src/ui/Components/Section.cpp
    src/ui/Components/Spinner.cpp
    src/ui/Components/Notification.cpp
    src/pages/Home.cpp
    src/pages/Combat.cpp
    src/pages/Visuals.cpp
    src/pages/Movement.cpp
    src/pages/Player.cpp
    src/pages/Misc.cpp
    src/pages/Settings.cpp
    src/pages/Configurations.cpp
    src/config/Config.cpp
    src/backend/BackendInterface.cpp
    src/backend/DebugConsole.cpp
    src/backend/PlayerRoster.cpp
    src/backend/cheats/aimbot/aimbot.cpp
    src/backend/memory/memory.cpp
    src/backend/memory/syscalls.asm
)

# Embed the application icon (generated from assets/logo-64.svg).
if(WIN32)
    enable_language(RC)
    list(APPEND SOURCES resources/app.rc)
endif()

add_executable(agent-lol-external WIN32 ${SOURCES})
target_compile_options(agent-lol-external PRIVATE /utf-8)
target_include_directories(agent-lol-external PRIVATE src resources ${IMGUI_DIR} ${IMGUI_DIR}/backends)
target_link_libraries(agent-lol-external PRIVATE imgui)
target_compile_definitions(agent-lol-external PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)

set_target_properties(agent-lol-external PROPERTIES
    OUTPUT_NAME "agent-lol-external"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/build/$<CONFIG>"
)

# Ship the supplied SVG brand assets next to the executable.
add_custom_command(TARGET agent-lol-external POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/assets
            $<TARGET_FILE_DIR:agent-lol-external>/assets
    COMMENT "Copying brand assets next to executable")
