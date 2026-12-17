#include "NotificationHost.hpp"

#include "Theme.hpp"

#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <deque>
#include <vector>

// Companion toast window. Like the keybind HUD it is a plain GDI popup, but it
// is click-through (WS_EX_TRANSPARENT), never activates (WS_EX_NOACTIVATE) and
// sits in a corner of the primary monitor's work area, so notifications show
// on the desktop even while the game (or any other app) has focus.
// Transparency uses a layered color key - the one magic color is never drawn.
// Toasts slide in from the screen edge they are anchored to (right corners
// slide in from the right, left corners from the left) and slide back out.

namespace UI::NotificationHost
{
    namespace
    {
        COLORREF Ref(ImU32 c) { return RGB((c >> 0) & 0xFF, (c >> 8) & 0xFF, (c >> 16) & 0xFF); }

        struct Toast
        {
            char             title[64];
            char             message[256];
            NotificationType type = NotificationType::Info;
            ULONGLONG        bornAt = 0;
            ULONGLONG        expireAt = 0;
        };

        struct Placed
        {
            const Toast* toast;
            int          y;
            int          h;
        };

        HWND s_hwnd = nullptr;
        HFONT s_fTitle = nullptr;
        HFONT s_fBody = nullptr;
        std::deque<Toast> s_toasts; // newest at the front
        bool s_visible = false;
        bool s_dirty = true;
        int  s_titleH = 0;
        int  s_corner = TopRight;

        const wchar_t* kClass = L"agentlol_notify";
        constexpr int kWidth = 300;
        constexpr int kMargin = 16;      // distance from the screen edge
        constexpr int kCardPadX = 16;
        constexpr int kCardPadY = 11;
        constexpr int kGap = 8;
        constexpr int kMaxVisible = 5;
        constexpr ULONGLONG kHoldMs = 3600;
        constexpr ULONGLONG kInMs = 240;
        constexpr ULONGLONG kOutMs = 200;
        constexpr COLORREF kTransparent = RGB(255, 0, 255);

        bool AnchoredRight() { return s_corner == TopRight || s_corner == BottomRight; }
        bool AnchoredTop() { return s_corner == TopRight || s_corner == TopLeft; }

        float EaseOutCubic(float t)
        {
            const float u = 1.0f - t;
            return 1.0f - u * u * u;
        }
        float EaseInCubic(float t) { return t * t * t; }

        // Horizontal offset of a toast from its resting spot: starts a full
        // card width off-screen, lands at 0, and leaves the same way.
        int SlideOffset(const Toast& t, ULONGLONG now)
        {
            const float in = EaseOutCubic(
                std::clamp((float)(now - t.bornAt) / (float)kInMs, 0.0f, 1.0f));
            const float out = now > t.expireAt
                                  ? EaseInCubic(std::clamp((float)(now - t.expireAt) / (float)kOutMs, 0.0f, 1.0f))
                                  : 0.0f;
            const float shown = in * (1.0f - out);
            const int dist = (int)((float)kWidth * (1.0f - shown));
            return AnchoredRight() ? dist : -dist;
        }

        void Fill(HDC dc, int x0, int y0, int x1, int y1, COLORREF c)
        {
            RECT r{ x0, y0, x1, y1 };
            HBRUSH b = CreateSolidBrush(c);
            ::FillRect(dc, &r, b);
            DeleteObject(b);
        }

        void RoundFill(HDC dc, const RECT& r, int radius, COLORREF fill, COLORREF border)
        {
            HBRUSH b = CreateSolidBrush(fill);
            HPEN pen = CreatePen(PS_SOLID, 1, border);
            HGDIOBJ ob = SelectObject(dc, b);
            HGDIOBJ op = SelectObject(dc, pen);
            RoundRect(dc, r.left, r.top, r.right, r.bottom, radius, radius);
            SelectObject(dc, ob);
            SelectObject(dc, op);
            DeleteObject(b);
            DeleteObject(pen);
        }

        int MeasureCardHeight(HDC dc, const Toast& t)
        {
            RECT body{ 0, 0, kWidth - kCardPadX - 12, 0 };
            HGDIOBJ of = SelectObject(dc, s_fBody);
            DrawTextA(dc, t.message, -1, &body, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
            SelectObject(dc, of);
            return kCardPadY + s_titleH + 4 + (body.bottom - body.top) + kCardPadY;
        }

        // Fills `out` with the resting position of every toast and returns the
        // total stack height. Newest sits closest to the anchored corner.
        int BuildLayout(HDC dc, std::vector<Placed>& out)
        {
            const bool top = AnchoredTop();
            int total = 0;
            for (const Toast& t : s_toasts)
                total += MeasureCardHeight(dc, t) + kGap;
            if (!s_toasts.empty())
                total -= kGap;

            int y = top ? 0 : total;
            for (const Toast& t : s_toasts)
            {
                const int h = MeasureCardHeight(dc, t);
                if (top)
                {
                    out.push_back({ &t, y, h });
                    y += h + kGap;
                }
                else
                {
                    y -= h;
                    out.push_back({ &t, y, h });
                    y -= kGap;
                }
            }
            return total;
        }

        void DrawScene(HDC dc, int w, int h, ULONGLONG now)
        {
            const Theme::Palette& pal = Theme::GetPalette();
            Fill(dc, 0, 0, w, h, kTransparent);

            std::vector<Placed> placed;
            BuildLayout(dc, placed);

            for (const Placed& slot : placed)
            {
                const Toast& t = *slot.toast;
                const int dx = SlideOffset(t, now);
                RECT card{ dx, slot.y, dx + w, slot.y + slot.h };
                RoundFill(dc, card, 16, Ref(pal.panelBg), Ref(pal.border));

                // Left accent bar (monochrome; grey for warnings).
                RECT bar{ card.left + 1, card.top + 10, card.left + 4, card.bottom - 10 };
                HBRUSH ab = CreateSolidBrush(t.type == NotificationType::Warning
                                                 ? RGB(154, 154, 154)
                                                 : RGB(255, 255, 255));
                ::FillRect(dc, &bar, ab);
                DeleteObject(ab);

                HGDIOBJ of = SelectObject(dc, s_fTitle);
                SetBkMode(dc, TRANSPARENT);
                SetTextColor(dc, Ref(pal.text));
                RECT titleRect{ card.left + kCardPadX, card.top + kCardPadY,
                                card.right - 12, card.top + kCardPadY + s_titleH };
                DrawTextA(dc, t.title, -1, &titleRect, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
                SelectObject(dc, of);

                of = SelectObject(dc, s_fBody);
                SetBkMode(dc, TRANSPARENT);
                SetTextColor(dc, Ref(pal.textSecondary));
                RECT body{ card.left + kCardPadX, titleRect.bottom + 4,
                           card.right - 12, card.bottom - kCardPadY };
                DrawTextA(dc, t.message, -1, &body, DT_WORDBREAK | DT_NOPREFIX);
                SelectObject(dc, of);
            }
        }

        void Paint(HDC target, int w, int h, ULONGLONG now)
        {
            if (w <= 0 || h <= 0)
                return;
            HDC mem = CreateCompatibleDC(target);
            HBITMAP bmp = CreateCompatibleBitmap(target, w, h);
            HGDIOBJ old = SelectObject(mem, bmp);
            DrawScene(mem, w, h, now);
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
            case WM_NCHITTEST:
                return HTTRANSPARENT; // never steal clicks from the game/desktop
            case WM_PAINT:
            {
                PAINTSTRUCT ps;
                HDC dc = BeginPaint(hwnd, &ps);
                RECT rc;
                GetClientRect(hwnd, &rc);
                Paint(dc, rc.right, rc.bottom, GetTickCount64());
                EndPaint(hwnd, &ps);
                return 0;
            }
            default:
                break;
            }
            return DefWindowProcW(hwnd, msg, wParam, lParam);
        }
    }

    void Initialize()
    {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = &WndProc;
        wc.hInstance = GetModuleHandle(nullptr);
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.lpszClassName = kClass;
        RegisterClassExW(&wc);

        s_hwnd = CreateWindowExW(
            WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST |
                WS_EX_TRANSPARENT | WS_EX_LAYERED,
            kClass, L"agent.lol notifications", WS_POPUP,
            0, 0, kWidth, 100, nullptr, nullptr, wc.hInstance, nullptr);
        if (!s_hwnd)
            return;

        SetLayeredWindowAttributes(s_hwnd, kTransparent, 0, LWA_COLORKEY);

        s_fTitle = CreateFontA(-13, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                               OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                               DEFAULT_PITCH | FF_DONTCARE, "Segoe UI");
        s_fBody = CreateFontA(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                              OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                              DEFAULT_PITCH | FF_DONTCARE, "Segoe UI");

        HDC dc = GetDC(s_hwnd);
        HGDIOBJ of = SelectObject(dc, s_fTitle);
        SIZE sz{};
        GetTextExtentPoint32A(dc, "Ag", 2, &sz);
        s_titleH = sz.cy;
        SelectObject(dc, of);
        ReleaseDC(s_hwnd, dc);
    }

    void Push(const char* title, const char* message, NotificationType type)
    {
        if (!s_hwnd)
            return;
        Toast t;
        std::snprintf(t.title, sizeof(t.title), "%s", title ? title : "");
        std::snprintf(t.message, sizeof(t.message), "%s", message ? message : "");
        t.type = type;
        t.bornAt = GetTickCount64();
        t.expireAt = t.bornAt + kHoldMs;
        s_toasts.push_front(t);
        while (s_toasts.size() > kMaxVisible)
            s_toasts.pop_back();
        s_dirty = true;
    }

    void Update(int corner)
    {
        if (!s_hwnd)
            return;

        s_corner = std::clamp(corner, (int)TopRight, (int)BottomLeft);
        const ULONGLONG now = GetTickCount64();

        bool animating = false;
        for (const Toast& t : s_toasts)
            if (now < t.bornAt + kInMs || now > t.expireAt)
                animating = true;

        const size_t before = s_toasts.size();
        s_toasts.erase(std::remove_if(s_toasts.begin(), s_toasts.end(),
                                     [now](const Toast& t) { return now >= t.expireAt + kOutMs; }),
                       s_toasts.end());
        if (s_toasts.size() != before)
            s_dirty = true;

        HDC dc = GetDC(s_hwnd);
        std::vector<Placed> placed;
        const int h = BuildLayout(dc, placed);
        ReleaseDC(s_hwnd, dc);

        if (h <= 0)
        {
            if (s_visible)
            {
                ShowWindow(s_hwnd, SW_HIDE);
                s_visible = false;
            }
            return;
        }

        RECT work{};
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
        const int x = AnchoredRight() ? work.right - kWidth - kMargin : work.left + kMargin;
        const int y = AnchoredTop() ? work.top + kMargin : work.bottom - h - kMargin;

        RECT wr{};
        GetWindowRect(s_hwnd, &wr);
        if (wr.left != x || wr.top != y ||
            wr.right - wr.left != kWidth || wr.bottom - wr.top != h)
        {
            SetWindowPos(s_hwnd, HWND_TOPMOST, x, y, kWidth, h, SWP_NOACTIVATE);
            s_dirty = true;
        }
        if (!s_visible)
        {
            ShowWindow(s_hwnd, SW_SHOWNOACTIVATE);
            s_visible = true;
            s_dirty = true;
        }
        // Repaint every frame while a toast is sliding; otherwise only when
        // the contents or geometry changed.
        if (s_dirty || animating)
        {
            s_dirty = false;
            InvalidateRect(s_hwnd, nullptr, FALSE);
            UpdateWindow(s_hwnd);
        }
    }

    void Shutdown()
    {
        s_toasts.clear();
        if (s_hwnd)
        {
            DestroyWindow(s_hwnd);
            s_hwnd = nullptr;
        }
        if (s_fTitle) { DeleteObject(s_fTitle); s_fTitle = nullptr; }
        if (s_fBody) { DeleteObject(s_fBody); s_fBody = nullptr; }
        UnregisterClassW(kClass, GetModuleHandle(nullptr));
    }
}
