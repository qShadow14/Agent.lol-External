#include "KeybindHud.hpp"

#include "Theme.hpp"
#include "imgui.h"

#include <windows.h>
#include <windowsx.h>
#include <algorithm>
#include <cstdio>
#include <cstring>

// Small GDI companion window: a passive, draggable card listing the
// keybinds. Always on top (WS_EX_TOPMOST); rows are grey while idle and
// light up white while the key is held down.

namespace UI::KeybindHud
{
    namespace
    {
        COLORREF Ref(ImU32 c) { return RGB((c >> 0) & 0xFF, (c >> 8) & 0xFF, (c >> 16) & 0xFF); }

        HWND s_hwnd = nullptr;
        HWND s_main = nullptr;
        bool s_visible = false;

        // Drag state for the keybind HUD window.
        POINT s_mousePos{ 0, 0 };
        bool s_dragging = false;
        bool s_userMoved = false; // once dragged, stop auto-following the menu

        HFONT s_fSmall = nullptr;
        HFONT s_fSemi = nullptr;

        struct Row
        {
            char label[40];
            char key[24];
            bool active;
        };
        Row s_rows[16];
        int s_rowCount = 0;

        const wchar_t* kClass = L"agentlol_bindhud";
        constexpr int kWidth = 168;
        constexpr int kRowH = 18;
        constexpr int kPad = 10;

        void ApplyRegion(HWND hwnd)
        {
            RECT rc;
            GetClientRect(hwnd, &rc);
            if (rc.right <= 0 || rc.bottom <= 0)
                return;
            HRGN region = CreateRoundRectRgn(0, 0, rc.right + 1, rc.bottom + 1, 22, 22);
            SetWindowRgn(hwnd, region, TRUE);
        }

        void Fill(HDC dc, int x0, int y0, int x1, int y1, COLORREF c)
        {
            RECT r{ x0, y0, x1, y1 };
            HBRUSH b = CreateSolidBrush(c);
            ::FillRect(dc, &r, b);
            DeleteObject(b);
        }

        void Dot(HDC dc, int cx, int cy, int r, COLORREF c)
        {
            HBRUSH b = CreateSolidBrush(c);
            HGDIOBJ ob = SelectObject(dc, b);
            HGDIOBJ op = SelectObject(dc, GetStockObject(NULL_PEN));
            Ellipse(dc, cx - r, cy - r, cx + r, cy + r);
            SelectObject(dc, ob);
            SelectObject(dc, op);
            DeleteObject(b);
        }

        void Text(HDC dc, HFONT font, int x, int y, COLORREF c, const char* str)
        {
            HGDIOBJ of = SelectObject(dc, font);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, c);
            ::TextOutA(dc, x, y, str, (int)std::strlen(str));
            SelectObject(dc, of);
        }

        int TextWidth(HDC dc, HFONT font, const char* str)
        {
            HGDIOBJ of = SelectObject(dc, font);
            SIZE sz{};
            GetTextExtentPoint32A(dc, str, (int)std::strlen(str), &sz);
            SelectObject(dc, of);
            return sz.cx;
        }

        void DrawScene(HDC dc, int w, int h)
        {
            const Theme::Palette& p = Theme::GetPalette();
            Fill(dc, 0, 0, w, h, Ref(p.windowBg));

            Text(dc, s_fSemi, kPad, 8, Ref(p.textSecondary), "KEYBINDS");

            int y = 30;
            for (int i = 0; i < s_rowCount; ++i)
            {
                const Row& r = s_rows[i];
                const COLORREF col = r.active ? RGB(255, 255, 255) : RGB(150, 150, 150);
                Dot(dc, kPad + 3, y + 7, 2, col);
                Text(dc, s_fSmall, kPad + 11, y, col, r.label);
                const int tw = TextWidth(dc, s_fSmall, r.key);
                Text(dc, s_fSmall, w - kPad - tw, y, col, r.key);
                y += kRowH;
            }
        }

        void Paint(HDC target, int w, int h)
        {
            if (w <= 0 || h <= 0)
                return;
            HDC mem = CreateCompatibleDC(target);
            HBITMAP bmp = CreateCompatibleBitmap(target, w, h);
            HGDIOBJ old = SelectObject(mem, bmp);
            DrawScene(mem, w, h);
            BitBlt(target, 0, 0, w, h, mem, 0, 0, SRCCOPY);
            SelectObject(mem, old);
            DeleteObject(bmp);
            DeleteDC(mem);
        }

        LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
        {
            switch (msg)
            {
            case WM_ERASEBKGND:
                return 1;
            case WM_SIZE:
                ApplyRegion(hwnd);
                return 0;
            case WM_PAINT:
            {
                PAINTSTRUCT ps;
                HDC dc = BeginPaint(hwnd, &ps);
                RECT rc;
                GetClientRect(hwnd, &rc);
                Paint(dc, rc.right, rc.bottom);
                EndPaint(hwnd, &ps);
                return 0;
            }
            case WM_LBUTTONDOWN:
            {
                POINT pt;
                pt.x = GET_X_LPARAM(lParam);
                pt.y = GET_Y_LPARAM(lParam);
                s_mousePos = pt;
                s_dragging = true;
                SetCapture(hwnd);
                return 0;
            }
            case WM_MOUSEMOVE:
            {
                if (s_dragging)
                {
                    POINT pt;
                    pt.x = GET_X_LPARAM(lParam);
                    pt.y = GET_Y_LPARAM(lParam);
                    const int dx = pt.x - s_mousePos.x;
                    const int dy = pt.y - s_mousePos.y;
                    if (dx != 0 || dy != 0)
                    {
                        RECT rc;
                        GetWindowRect(hwnd, &rc);
                        SetWindowPos(hwnd, s_main, rc.left + dx, rc.top + dy,
                                     rc.right - rc.left, rc.bottom - rc.top,
                                     SWP_NOZORDER | SWP_NOACTIVATE);
                        s_userMoved = true;
                    }
                    s_mousePos = pt;
                }
                return 0;
            }
            case WM_LBUTTONUP:
            {
                if (s_dragging)
                {
                    ReleaseCapture();
                    s_dragging = false;
                }
                return 0;
            }
            default:
                break;
            }
            return DefWindowProcW(hwnd, msg, wParam, lParam);
        }

        void KeyName(int key, char* out, size_t n)
        {
            if (key >= 1000)
                std::snprintf(out, n, "Mouse %d", key - 1000 + 1);
            else if (key > 0)
            {
                const char* nm = ImGui::GetKeyName((ImGuiKey)key);
                std::snprintf(out, n, "%s", nm && *nm ? nm : "?");
            }
            else
                out[0] = 0;
        }

        bool KeyDown(int key)
        {
            if (key >= 1000)
                return ImGui::IsMouseDown(key - 1000);
            if (key > 0)
                return ImGui::IsKeyDown((ImGuiKey)key);
            return false;
        }
    }

    void Initialize(void* mainHwnd)
    {
        s_main = (HWND)mainHwnd;

        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.style = CS_CLASSDC;
        wc.lpfnWndProc = &WndProc;
        wc.hInstance = GetModuleHandle(nullptr);
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.lpszClassName = kClass;
        RegisterClassExW(&wc);

        RECT mr;
        GetWindowRect(s_main, &mr);
        // Always on top (WS_EX_TOPMOST) and draggable; never focused. Left
        // of the menu when there is room, otherwise right of it.
        int x = mr.left - kWidth - 10;
        if (x < 0)
            x = mr.right + 10;
        s_hwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST,
                                kClass, L"agent.lol keybinds", WS_POPUP,
                                x, mr.top, kWidth, 100,
                                nullptr, nullptr, wc.hInstance, nullptr);
        if (!s_hwnd)
            return;
        ApplyRegion(s_hwnd);

        s_fSmall = CreateFontA(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                               OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                               DEFAULT_PITCH | FF_DONTCARE, "Segoe UI");
        s_fSemi = CreateFontA(-11, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                              OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                              DEFAULT_PITCH | FF_DONTCARE, "Segoe UI");
    }

    void Update(const AppConfig& cfg, bool visible)
    {
        if (!s_hwnd)
            return;

        // Collect every bound key.
        struct Entry { const char* label; int key; };
        const Entry entries[] = {
            { "Aim Key", cfg.aimKey },
            { "Trigger Key", cfg.triggerKey },
            { "ESP Key", cfg.espKey },
            { "Speed Key", cfg.speedKey },
            { "Flight Key", cfg.flightKey },
            { "Jump Key", cfg.jumpKey },
            { "No Clip Key", cfg.noClipKey },
            { "Recoil Key", cfg.recoilKey },
            { "Loot Key", cfg.lootKey },
            { "Heal Key", cfg.healKey },
            { "Slide Key", cfg.slideKey },
            { "Ladder Key", cfg.ladderKey },
            { "Reload Key", cfg.reloadKey },
        };
        s_rowCount = 0;
        for (const Entry& e : entries)
        {
            if (e.key == 0 || s_rowCount >= 16)
                continue;
            Row& r = s_rows[s_rowCount++];
            std::snprintf(r.label, sizeof(r.label), "%s", e.label);
            KeyName(e.key, r.key, sizeof(r.key));
            r.active = KeyDown(e.key);
        }

        visible = visible && s_rowCount > 0;
        if (visible != s_visible)
        {
            s_visible = visible;
            ShowWindow(s_hwnd, visible ? SW_SHOWNOACTIVATE : SW_HIDE);
        }
        if (!visible)
            return;

        // Follow the main window unless the user dragged this window.
        if (!s_userMoved)
        {
            RECT mr;
            GetWindowRect(s_main, &mr);
            int x = mr.left - kWidth - 10;
            if (x < 0)
                x = mr.right + 10;
            const int y = mr.top;
            const int h = 30 + s_rowCount * kRowH + 8;
            RECT pr;
            GetWindowRect(s_hwnd, &pr);
            if (pr.left != x || pr.top != y || pr.right != x + kWidth || pr.bottom != y + h)
                SetWindowPos(s_hwnd, s_main, x, y, kWidth, h, SWP_NOACTIVATE);
        }

        InvalidateRect(s_hwnd, nullptr, FALSE);
        UpdateWindow(s_hwnd);
    }

    void Shutdown()
    {
        if (s_hwnd)
        {
            DestroyWindow(s_hwnd);
            s_hwnd = nullptr;
        }
        if (s_fSmall) { DeleteObject(s_fSmall); s_fSmall = nullptr; }
        if (s_fSemi) { DeleteObject(s_fSemi); s_fSemi = nullptr; }
        UnregisterClassW(kClass, GetModuleHandle(nullptr));
    }
}
