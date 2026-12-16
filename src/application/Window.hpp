#pragma once

#include "imgui.h"
#include "imgui_internal.h"
#include <windows.h>

// Borderless Win32 window + DirectX 11 swapchain hosting Dear ImGui.
// Custom chrome (drag regions, resize borders, rounded corners) is handled
// here; the ImGui renderer only registers rects it wants to be draggable.
namespace WindowChrome
{
    // Screen-space rects treated as HTCAPTION (drag to move). Cleared at the
    // start of every frame by BeginFrame(); populated by Renderer/Navigation.
    void ResetDragRects();
    void AddDragRect(const ImRect& rect);

    bool HitTestDrag(const POINT& screenPoint);                    // for WM_NCHITTEST
    LRESULT HitTest(const HWND hwnd, LPARAM lParam, const POINT& screenPoint);
}

class Window
{
public:
    bool Create(int width, int height, const wchar_t* title);
    void Destroy();

    HWND Hwnd() const { return m_hwnd; }
    bool ShouldClose() const { return m_shouldClose; }
    void RequestClose() { m_shouldClose = true; }
    void Minimize() { ShowWindow(m_hwnd, SW_MINIMIZE); }

    // Returns false when the swapchain needs recreating after a resize.
    bool BeginFrame();
    void EndFrame(bool vsync);
    void OnResize(unsigned width, unsigned height);

    // Hides the window from screen capture (OBS, Discord, ...) when enabled.
    void SetStreamProof(bool on);
    // Keeps the window above all others.
    void SetAlwaysOnTop(bool on);

    // Frame/present sizing helpers for ImGui backends.
    unsigned Width() const { return m_width; }
    unsigned Height() const { return m_height; }

    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

private:
    bool CreateDeviceD3D();
    void CleanupDeviceD3D();
    void ApplyRoundedRegion(unsigned width, unsigned height);

    HWND     m_hwnd = nullptr;
    unsigned m_width = 700;
    unsigned m_height = 500;
    bool     m_shouldClose = false;

    struct Impl;
    Impl* m_impl = nullptr;
};
