#include "Window.hpp"

#include "backends/imgui_impl_dx11.h"
#include "backends/imgui_impl_win32.h"
#include "resource.h"

#include <windowsx.h>
#include <d3d11.h>
#include <dxgi.h>
#include <tchar.h>
#include <vector>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "dwmapi.lib")

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace WindowChrome
{
    namespace
    {
        constexpr int kMaxDragRects = 6;
        ImRect g_dragRects[kMaxDragRects];
        int    g_dragCount = 0;
    }

    void ResetDragRects() { g_dragCount = 0; }

    void AddDragRect(const ImRect& rect)
    {
        if (g_dragCount < kMaxDragRects)
            g_dragRects[g_dragCount++] = rect;
    }

    bool HitTestDrag(const POINT& pt)
    {
        for (int i = 0; i < g_dragCount; ++i)
        {
            const ImRect& r = g_dragRects[i];
            if (pt.x >= r.Min.x && pt.x < r.Max.x && pt.y >= r.Min.y && pt.y < r.Max.y)
                return true;
        }
        return false;
    }

    LRESULT HitTest(const HWND hwnd, LPARAM, const POINT& screenPoint)
    {
        RECT rc;
        GetWindowRect(hwnd, &rc);
        const int border = 7;
        const int x = screenPoint.x - rc.left;
        const int y = screenPoint.y - rc.top;
        const int w = rc.right - rc.left;
        const int h = rc.bottom - rc.top;

        bool left   = x < border;
        bool right  = x >= w - border;
        bool top    = y < border;
        bool bottom = y >= h - border;

        if (top && left)    return HTTOPLEFT;
        if (top && right)   return HTTOPRIGHT;
        if (bottom && left) return HTBOTTOMLEFT;
        if (bottom && right) return HTBOTTOMRIGHT;
        if (left)   return HTLEFT;
        if (right)  return HTRIGHT;
        if (top)    return HTTOP;
        if (bottom) return HTBOTTOM;

        // Drag rects are registered in client coordinates (ImGui space), so
        // convert the screen-space hit point before testing.
        POINT clientPt{ screenPoint.x - rc.left, screenPoint.y - rc.top };
        if (HitTestDrag(clientPt))
            return HTCAPTION;
        return HTCLIENT;
    }
}

struct Window::Impl
{
    ID3D11Device*           device = nullptr;
    ID3D11DeviceContext*    context = nullptr;
    IDXGISwapChain*         swapChain = nullptr;
    ID3D11RenderTargetView* mainRTV = nullptr;
};

bool Window::Create(int width, int height, const wchar_t* title)
{
    m_width = (unsigned)width;
    m_height = (unsigned)height;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_CLASSDC;
    wc.lpfnWndProc = &Window::WndProc;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.lpszClassName = L"agentlol_external";
    wc.hIcon = (HICON)LoadImageW(wc.hInstance, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON,
                                0, 0, LR_DEFAULTSIZE | LR_SHARED);
    wc.hIconSm = (HICON)LoadImageW(wc.hInstance, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON,
                                  GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);
    RegisterClassExW(&wc);

    // Center on screen.
    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    int x = (screenW - width) / 2;
    int y = (screenH - height) / 2;

    m_hwnd = CreateWindowExW(0, wc.lpszClassName, title, WS_POPUP,
                             x, y, width, height,
                             nullptr, nullptr, wc.hInstance, nullptr);
    if (!m_hwnd)
        return false;

    SetWindowLongPtr(m_hwnd, GWLP_USERDATA, (LONG_PTR)this);
    ShowWindow(m_hwnd, SW_SHOW);
    UpdateWindow(m_hwnd);
    ApplyRoundedRegion((unsigned)width, (unsigned)height);

    if (!CreateDeviceD3D())
        return false;

    ImGui_ImplWin32_Init(m_hwnd);
    ImGui_ImplDX11_Init(m_impl->device, m_impl->context);
    return true;
}

void Window::Destroy()
{
    if (m_impl)
    {
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        CleanupDeviceD3D();
        delete m_impl;
        m_impl = nullptr;
    }
    if (m_hwnd)
    {
        DestroyWindow(m_hwnd);
        m_hwnd = nullptr;
    }
    UnregisterClassW(L"agentlol_external", GetModuleHandle(nullptr));
}

bool Window::CreateDeviceD3D()
{
    m_impl = new Impl();

    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 2;
    sd.BufferDesc.Width = m_width;
    sd.BufferDesc.Height = m_height;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = m_hwnd;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    UINT createFlags = 0;
    D3D_FEATURE_LEVEL featureLevels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
    D3D_FEATURE_LEVEL obtained;

    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createFlags,
        featureLevels, ARRAYSIZE(featureLevels), D3D11_SDK_VERSION,
        &sd, &m_impl->swapChain, &m_impl->device, &obtained, &m_impl->context);
    if (FAILED(hr))
        return false;

    ID3D11Texture2D* backBuffer = nullptr;
    hr = m_impl->swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer));
    if (FAILED(hr))
        return false;
    hr = m_impl->device->CreateRenderTargetView(backBuffer, nullptr, &m_impl->mainRTV);
    backBuffer->Release();
    return SUCCEEDED(hr);
}

void Window::CleanupDeviceD3D()
{
    if (!m_impl)
        return;
    if (m_impl->mainRTV)    { m_impl->mainRTV->Release(); m_impl->mainRTV = nullptr; }
    if (m_impl->swapChain)  { m_impl->swapChain->Release(); m_impl->swapChain = nullptr; }
    if (m_impl->context)    { m_impl->context->Release(); m_impl->context = nullptr; }
    if (m_impl->device)     { m_impl->device->Release(); m_impl->device = nullptr; }
}

void Window::ApplyRoundedRegion(unsigned width, unsigned height)
{
    if (!m_hwnd)
        return;
    HRGN region = CreateRoundRectRgn(0, 0, (int)width + 1, (int)height + 1, 22, 22);
    SetWindowRgn(m_hwnd, region, TRUE);
}

void Window::OnResize(unsigned width, unsigned height)
{
    if (!m_impl || !m_impl->swapChain || width == 0 || height == 0)
        return;
    if (m_impl->mainRTV)
    {
        m_impl->mainRTV->Release();
        m_impl->mainRTV = nullptr;
    }
    HRESULT hr = m_impl->swapChain->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0);
    m_width = width;
    m_height = height;
    if (FAILED(hr))
        return;
    ID3D11Texture2D* backBuffer = nullptr;
    if (SUCCEEDED(m_impl->swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer))))
    {
        m_impl->device->CreateRenderTargetView(backBuffer, nullptr, &m_impl->mainRTV);
        backBuffer->Release();
    }
    ApplyRoundedRegion(width, height);
}

bool Window::BeginFrame()
{
    if (!m_impl || !m_impl->mainRTV)
        return false;
    // Recreate the render target if the swapchain was resized behind us.
    return true;
}

void Window::EndFrame(bool vsync)
{
    if (!m_impl || !m_impl->swapChain)
        return;
    ImGui::Render();
    const float clear[4] = { 0.035f, 0.035f, 0.035f, 1.0f }; // #090909
    m_impl->context->OMSetRenderTargets(1, &m_impl->mainRTV, nullptr);
    m_impl->context->ClearRenderTargetView(m_impl->mainRTV, clear);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

    HRESULT hr = m_impl->swapChain->Present(vsync ? 1 : 0, 0);
    if (hr == DXGI_STATUS_OCCLUDED)
        Sleep(10);
}

void Window::SetStreamProof(bool on)
{
#ifndef WDA_EXCLUDEFROMCAPTURE
#define WDA_EXCLUDEFROMCAPTURE 0x00000011
#endif
    // WDA_EXCLUDEFROMCAPTURE (Win10 2004+) hides the window from capture
    // software while it stays visible on a normal display.
    SetWindowDisplayAffinity(m_hwnd, on ? WDA_EXCLUDEFROMCAPTURE : WDA_NONE);
}

void Window::SetAlwaysOnTop(bool on)
{
    SetWindowPos(m_hwnd, on ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

LRESULT CALLBACK Window::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    // ImGui's default wheel step is 5 text lines per notch, which scrolls far
    // too fast in this compact window. Feed a dampened wheel delta ourselves
    // instead of letting the backend translate the raw message.
    if ((msg == WM_MOUSEWHEEL || msg == WM_MOUSEHWHEEL) && ImGui::GetCurrentContext())
    {
        constexpr float kWheelSensitivity = 0.4f;
        float delta = (float)GET_WHEEL_DELTA_WPARAM(wParam) / (float)WHEEL_DELTA * kWheelSensitivity;
        if (msg == WM_MOUSEWHEEL)
            ImGui::GetIO().AddMouseWheelEvent(0.0f, delta);
        else
            ImGui::GetIO().AddMouseWheelEvent(-delta, 0.0f);
        return 0;
    }

    if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam))
        return true;

    switch (msg)
    {
    case WM_NCHITTEST:
    {
        POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        return WindowChrome::HitTest(hwnd, lParam, pt);
    }
    case WM_GETMINMAXINFO:
    {
        MINMAXINFO* mmi = (MINMAXINFO*)lParam;
        mmi->ptMinTrackSize.x = 650;
        mmi->ptMinTrackSize.y = 450;
        return 0;
    }
    case WM_SIZE:
    {
        if (wParam != SIZE_MINIMIZED)
        {
            Window* self = (Window*)GetWindowLongPtr(hwnd, GWLP_USERDATA);
            if (self)
                self->OnResize((unsigned)LOWORD(lParam), (unsigned)HIWORD(lParam));
        }
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}
