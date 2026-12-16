#include "PreviewWindow.hpp"

#include "Theme.hpp"

#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstring>

// Second top-level window, drawn with plain GDI: no second ImGui context or
// swapchain needed, and it can never affect the main render loop. It mirrors
// the ESP settings as a live sandbox scene.

namespace UI::Preview
{
    namespace
    {
        HWND s_hwnd = nullptr;
        HWND s_main = nullptr;
        bool s_visible = false;

        constexpr int kWidth = 230;
        constexpr int kGap = 10;

        WNDPROC s_mainProc = nullptr;

        HFONT s_fSmall = nullptr;
        HFONT s_fSemi = nullptr;
        HFONT s_fTitle = nullptr;

        AppConfig s_cfg; // copy of the working config used for painting

        const wchar_t* kClass = L"agentlol_preview";

        // Keeps the same rounded corners as the main window.
        void ApplyRegion(HWND hwnd)
        {
            RECT rc;
            GetClientRect(hwnd, &rc);
            if (rc.right <= 0 || rc.bottom <= 0)
                return;
            HRGN region = CreateRoundRectRgn(0, 0, rc.right + 1, rc.bottom + 1, 22, 22);
            SetWindowRgn(hwnd, region, TRUE); // window owns the region now
        }

        // Glue the preview to the main window: called synchronously from the
        // main window's WM_WINDOWPOSCHANGED, so both move in the same tick.
        void SyncToMain()
        {
            if (!s_hwnd || !s_main)
                return;
            RECT mr;
            GetWindowRect(s_main, &mr);
            SetWindowPos(s_hwnd, s_main, mr.right + kGap, mr.top, kWidth,
                         mr.bottom - mr.top, SWP_NOACTIVATE);
        }

        LRESULT CALLBACK MainSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
        {
            if (msg == WM_WINDOWPOSCHANGED)
                SyncToMain();
            return CallWindowProcW(s_mainProc, hwnd, msg, wParam, lParam);
        }

        COLORREF Ref(ImU32 c) { return RGB((c >> 0) & 0xFF, (c >> 8) & 0xFF, (c >> 16) & 0xFF); }

        ImU32 FromF(const float c[4])
        {
            return IM_COL32((int)std::clamp(c[0], 0.0f, 1.0f) * 255,
                            (int)std::clamp(c[1], 0.0f, 1.0f) * 255,
                            (int)std::clamp(c[2], 0.0f, 1.0f) * 255,
                            (int)std::clamp(c[3], 0.0f, 1.0f) * 255);
        }

        // Linear blend of two colors (GDI has no alpha fills).
        COLORREF Mix(COLORREF a, COLORREF b, float t)
        {
            auto ch = [&](int shift) {
                float x = (float)((a >> shift) & 0xFF);
                float y = (float)((b >> shift) & 0xFF);
                return std::clamp((int)(x * t + y * (1.0f - t)), 0, 255);
            };
            return RGB(ch(0), ch(8), ch(16));
        }

        void Fill(HDC dc, int x0, int y0, int x1, int y1, COLORREF c)
        {
            RECT r{ x0, y0, x1, y1 };
            HBRUSH b = CreateSolidBrush(c);
            ::FillRect(dc, &r, b);
            DeleteObject(b);
        }

        void Frame(HDC dc, int x0, int y0, int x1, int y1, COLORREF c, int thick = 1)
        {
            HPEN pen = CreatePen(PS_SOLID, thick, c);
            HGDIOBJ op = SelectObject(dc, pen);
            HGDIOBJ ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
            Rectangle(dc, x0, y0, x1, y1);
            SelectObject(dc, ob);
            SelectObject(dc, op);
            DeleteObject(pen);
        }

        void Line(HDC dc, int x0, int y0, int x1, int y1, COLORREF c, int thick = 1)
        {
            HPEN pen = CreatePen(PS_SOLID, thick, c);
            HGDIOBJ op = SelectObject(dc, pen);
            MoveToEx(dc, x0, y0, nullptr);
            LineTo(dc, x1, y1);
            SelectObject(dc, op);
            DeleteObject(pen);
        }

        void Circle(HDC dc, int cx, int cy, int r, COLORREF c, int thick = 1, bool filled = false)
        {
            HPEN pen = CreatePen(PS_SOLID, thick, c);
            HGDIOBJ op = SelectObject(dc, pen);
            HGDIOBJ ob = SelectObject(dc, filled ? (HGDIOBJ)CreateSolidBrush(c) : GetStockObject(NULL_BRUSH));
            Ellipse(dc, cx - r, cy - r, cx + r, cy + r);
            if (filled)
                DeleteObject(ob);
            SelectObject(dc, ob);
            SelectObject(dc, op);
            DeleteObject(pen);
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

        // ---- Sandbox scene ------------------------------------------------
        // Gray blocky R6-style stand-in, drawn with a simple 3D face.
        void Character(HDC dc, int cx, int feetY, int H)
        {
            const COLORREF face = RGB(130, 130, 130);
            const COLORREF side = RGB(92, 92, 92);
            const COLORREF top = RGB(165, 165, 165);
            const int depth = std::max(2, H / 24);

            auto block = [&](int x0, int y0, int x1, int y1) {
                POINT sidePts[4] = { { x1, y0 }, { x1 + depth, y0 - depth },
                                    { x1 + depth, y1 - depth }, { x1, y1 } };
                POINT topPts[4] = { { x0, y0 }, { x1, y0 },
                                   { x1 + depth, y0 - depth }, { x0 + depth, y0 - depth } };
                HGDIOBJ op = SelectObject(dc, GetStockObject(NULL_PEN));
                HBRUSH sb = CreateSolidBrush(side);
                HGDIOBJ ob = SelectObject(dc, sb);
                Polygon(dc, sidePts, 4);
                HBRUSH tb = CreateSolidBrush(top);
                SelectObject(dc, tb);
                Polygon(dc, topPts, 4);
                SelectObject(dc, ob);
                SelectObject(dc, op);
                DeleteObject(sb);
                DeleteObject(tb);
                Fill(dc, x0, y0, x1, y1, face);
            };

            const int headH = (int)(H * 0.18f);
            const int torsoH = (int)(H * 0.30f);
            const int legH = (int)(H * 0.40f);
            const int torsoW = (int)(H * 0.20f);
            const int armW = (int)(H * 0.075f);
            const int legW = (int)(H * 0.085f);

            const int legsTop = feetY - legH;
            const int torsoTop = legsTop - torsoH;
            const int headTop = torsoTop - headH - H / 50;

            block(cx - legW - 1, legsTop, cx - 1, feetY);
            block(cx + 1, legsTop, cx + legW + 1, feetY);
            block(cx - torsoW / 2, torsoTop, cx + torsoW / 2, legsTop);
            block(cx - torsoW / 2 - armW, torsoTop + H / 60, cx - torsoW / 2, legsTop - H / 40);
            block(cx + torsoW / 2, torsoTop + H / 60, cx + torsoW / 2 + armW, legsTop - H / 40);
            block(cx - headH / 2, headTop, cx + headH / 2, headTop + headH);
        }

        void Skeleton(HDC dc, int cx, int feetY, int H, COLORREF c)
        {
            const int headY = feetY - (int)(H * 0.90f);
            const int neckY = feetY - (int)(H * 0.72f);
            const int hipY = feetY - (int)(H * 0.42f);
            const int kneeY = feetY - (int)(H * 0.20f);
            const int sw = (int)(H * 0.11f);

            Circle(dc, cx, headY, (int)(H * 0.07f), c);
            Line(dc, cx, neckY, cx, hipY, c);
            Line(dc, cx - sw, neckY + H / 33, cx + sw, neckY + H / 33, c);
            Line(dc, cx - sw, neckY + H / 33, cx - sw, hipY - H / 20, c);
            Line(dc, cx + sw, neckY + H / 33, cx + sw, hipY - H / 20, c);
            Line(dc, cx - H / 20, hipY, cx + H / 20, hipY, c);
            Line(dc, cx - H / 20, hipY, cx - H / 17, kneeY, c);
            Line(dc, cx - H / 17, kneeY, cx - H / 14, feetY, c);
            Line(dc, cx + H / 20, hipY, cx + H / 17, kneeY, c);
            Line(dc, cx + H / 17, kneeY, cx + H / 14, feetY, c);
        }

        void CornerBox(HDC dc, int x0, int y0, int x1, int y1, COLORREF c)
        {
            const int cl = (int)((x1 - x0) * 0.32f);
            const int ct = (int)((y1 - y0) * 0.18f);
            Line(dc, x0, y0, x0 + cl, y0, c, 2);
            Line(dc, x0, y0, x0, y0 + ct, c, 2);
            Line(dc, x1, y0, x1 - cl, y0, c, 2);
            Line(dc, x1, y0, x1, y0 + ct, c, 2);
            Line(dc, x0, y1, x0 + cl, y1, c, 2);
            Line(dc, x0, y1, x0, y1 - ct, c, 2);
            Line(dc, x1, y1, x1 - cl, y1, c, 2);
            Line(dc, x1, y1, x1, y1 - ct, c, 2);
        }

        void DrawScene(HDC dc, int w, int h)
        {
            const AppConfig& cfg = s_cfg;
            const Theme::Palette& p = Theme::GetPalette();

            Fill(dc, 0, 0, w, h, Ref(p.windowBg));
            Text(dc, s_fTitle, 12, 5, Ref(p.text), "Preview");
            Text(dc, s_fSmall, 12, 26, Ref(p.textSecondary), "ESP sandbox - app only");

            RECT sc{ 10, 44, w - 10, h - 10 };
            {
                HBRUSH bg = CreateSolidBrush(Ref(p.panelBg));
                HPEN bp = CreatePen(PS_SOLID, 1, Ref(p.border));
                HGDIOBJ ob = SelectObject(dc, bg);
                HGDIOBJ op = SelectObject(dc, bp);
                RoundRect(dc, sc.left, sc.top, sc.right, sc.bottom, 8, 8);
                SelectObject(dc, ob);
                SelectObject(dc, op);
                DeleteObject(bg);
                DeleteObject(bp);
            }

            const int sw = sc.right - sc.left;
            const int sh = sc.bottom - sc.top;

            const float distance = 24.0f;
            const float health = 62.0f;
            const char* name = "NovaZaid";
            const char* weapon = "SMG";

            const int H = std::min((int)(sh * 0.62f), 200);
            const int cx = sc.left + sw / 2 - H / 48; // centred (offset half the 3D depth)

            // Ground line sits under the feet, with the character centred in
            // the scene vertically.
            const int groundY = sc.top + sh / 2 + H / 2;
            Line(dc, sc.left + 8, groundY, sc.right - 8, groundY, Ref(p.border));

            const int feetY = groundY - 3;
            const bool inRange = distance <= cfg.espMaxDistance;

            const int bx0 = cx - (int)(H * 0.30f);
            const int bx1 = cx + (int)(H * 0.30f);
            const int by0 = feetY - H - 6;
            const int by1 = feetY + 2;

            // Tracer (behind everything).
            if (cfg.espTracers && inRange)
            {
                int fromY = sc.bottom;
                if (cfg.espTracerOrigin == 1) fromY = (sc.top + sc.bottom) / 2;
                else if (cfg.espTracerOrigin == 2) fromY = sc.top;
                Line(dc, sc.left + sw / 2, fromY, cx, groundY,
                     Mix(Ref(0xFFFFFFFF), Ref(p.panelBg), 0.35f));
            }

            // Chams wash behind the character.
            if (cfg.chamsEnabled && inRange)
            {
                COLORREF ch = Ref(FromF(cfg.chamsColor));
                if (cfg.chamsMaterial == 2) // wireframe
                    Frame(dc, bx0, by0, bx1, by1, ch, 2);
                else
                {
                    float glow = cfg.chamsMaterial == 1 ? 0.22f : 0.45f;
                    Fill(dc, bx0 - 4, by0 - 4, bx1 + 4, by1 + 4, Mix(ch, Ref(p.panelBg), glow * 0.4f));
                    Fill(dc, bx0, by0, bx1, by1, Mix(ch, Ref(p.panelBg), glow));
                }
            }

            Character(dc, cx, feetY, H);

            if (cfg.espSkeleton && inRange)
                Skeleton(dc, cx, feetY, H, RGB(235, 235, 235));

            // Box styles.
            if (cfg.espBoxes && inRange)
            {
                COLORREF bc = Ref(FromF(cfg.espBoxColor));
                if (cfg.espBoxStyle == 0) // 2D
                {
                    if (cfg.espBoxOutline)
                        Frame(dc, bx0 - 1, by0 - 1, bx1 + 1, by1 + 1, RGB(10, 10, 10), 2);
                    Frame(dc, bx0, by0, bx1, by1, bc);
                }
                else if (cfg.espBoxStyle == 1) // 3D
                {
                    const int off = std::max(3, H / 22);
                    Frame(dc, bx0, by0, bx1, by1, bc);
                    Frame(dc, bx0 + off, by0 - off, bx1 + off, by1 - off, bc);
                    Line(dc, bx0, by0, bx0 + off, by0 - off, bc);
                    Line(dc, bx1, by0, bx1 + off, by0 - off, bc);
                    Line(dc, bx0, by1, bx0 + off, by1 - off, bc);
                    Line(dc, bx1, by1, bx1 + off, by1 - off, bc);
                }
                else
                {
                    CornerBox(dc, bx0, by0, bx1, by1, bc);
                }
            }

            // Health bar.
            if (cfg.espHealthBar && inRange)
            {
                const int bh = (int)((by1 - by0) * (health / 100.0f));
                Fill(dc, bx0 - 7, by0, bx0 - 4, by1, RGB(15, 15, 15));
                Fill(dc, bx0 - 7, by1 - bh, bx0 - 4, by1, Ref(FromF(cfg.espHealthColor)));
            }

            // Labels.
            char buf[64];
            int labelY = by0 - 16;
            if (cfg.espDistance && inRange)
            {
                std::snprintf(buf, sizeof(buf), "%.1f m", distance);
                Text(dc, s_fSmall, cx - TextWidth(dc, s_fSmall, buf) / 2, labelY,
                     Ref(p.textSecondary), buf);
                labelY -= 13;
            }
            if (cfg.espNames && inRange)
                Text(dc, s_fSmall, cx - TextWidth(dc, s_fSmall, name) / 2, labelY, Ref(p.text), name);
            if (cfg.espWeapon && inRange)
                Text(dc, s_fSmall, cx - TextWidth(dc, s_fSmall, weapon) / 2, by1 + 4,
                     Ref(p.textSecondary), weapon);

            if (cfg.damageNumbers && inRange)
                Text(dc, s_fSmall, cx + (int)(H * 0.18f), by0 + (int)(H * 0.22f),
                     RGB(235, 235, 235), "37");

            // Crosshair + FOV circle at the scene centre.
            const int ccx = sc.left + sw / 2;
            const int ccy = sc.top + sh / 2;
            if (cfg.fovCircle)
            {
                int r = std::clamp((int)(cfg.fovCircleRadius * 0.35f), 8,
                                   std::min(sw, sh) / 2 - 4);
                Circle(dc, ccx, ccy, r, Mix(Ref(FromF(cfg.fovCircleColor)), Ref(p.windowBg), 0.8f));
            }
            if (cfg.crosshairEnabled)
            {
                COLORREF cc = Ref(FromF(cfg.crosshairColor));
                if (cfg.crosshairStyle == 0) // cross
                {
                    Line(dc, ccx - 7, ccy, ccx - 2, ccy, cc);
                    Line(dc, ccx + 2, ccy, ccx + 7, ccy, cc);
                    Line(dc, ccx, ccy - 7, ccx, ccy - 2, cc);
                    Line(dc, ccx, ccy + 2, ccx, ccy + 7, cc);
                }
                else if (cfg.crosshairStyle == 1) // dot
                    Circle(dc, ccx, ccy, 2, cc, 1, true);
                else
                    Circle(dc, ccx, ccy, 6, cc);
            }
            if (cfg.hitMarker)
            {
                COLORREF hm = RGB(255, 255, 255);
                Line(dc, ccx + 4, ccy + 4, ccx + 9, ccy + 9, hm);
                Line(dc, ccx - 4, ccy + 4, ccx - 9, ccy + 9, hm);
                Line(dc, ccx + 4, ccy - 4, ccx + 9, ccy - 9, hm);
                Line(dc, ccx - 4, ccy - 4, ccx - 9, ccy - 9, hm);
            }

            // Loot marker on the ground.
            if (cfg.lootEnabled && inRange)
            {
                COLORREF lc = Ref(FromF(cfg.lootColor));
                const int lx = sc.left + 16;
                Frame(dc, lx, groundY - 10, lx + 10, groundY, lc);
                Text(dc, s_fSmall, lx + 14, groundY - 14, lc, "Ammo");
            }

            if (!inRange)
                Text(dc, s_fSmall, sc.left + 10, sc.top + 8, Ref(p.textDisabled), "Out of range");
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
            case WM_CLOSE:
                ShowWindow(hwnd, SW_HIDE);
                s_visible = false;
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
            default:
                break;
            }
            return DefWindowProcW(hwnd, msg, wParam, lParam);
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
        s_hwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, kClass,
                                L"agent.lol preview", WS_POPUP,
                                mr.right + kGap, mr.top, kWidth, mr.bottom - mr.top,
                                nullptr, nullptr, wc.hInstance, nullptr);
        if (!s_hwnd)
            return;
        ApplyRegion(s_hwnd);

        // Follow every move/resize of the main window synchronously.
        s_mainProc = (WNDPROC)SetWindowLongPtrW(s_main, GWLP_WNDPROC, (LONG_PTR)&MainSubclassProc);

        auto makeFont = [](int px, int weight) {
            return CreateFontA(-px, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                               OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                               DEFAULT_PITCH | FF_DONTCARE, "Segoe UI");
        };
        s_fSmall = makeFont(12, FW_NORMAL);
        s_fSemi = makeFont(12, FW_SEMIBOLD);
        s_fTitle = makeFont(15, FW_SEMIBOLD);
    }

    void Update(const AppConfig& cfg, bool visible)
    {
        if (!s_hwnd)
            return;

        if (visible != s_visible)
        {
            s_visible = visible;
            ShowWindow(s_hwnd, visible ? SW_SHOWNOACTIVATE : SW_HIDE);
        }
        if (!visible)
            return;

        s_cfg = cfg;

        // Stay glued to the right edge of the main window, same height.
        // (Movement is normally handled synchronously by MainSubclassProc;
        // this catches anything else, e.g. a manual reposition.)
        RECT mr;
        GetWindowRect(s_main, &mr);
        const int x = mr.right + kGap;
        const int y = mr.top;
        const int w = kWidth;
        const int h = mr.bottom - mr.top;
        RECT pr;
        GetWindowRect(s_hwnd, &pr);
        if (pr.left != x || pr.top != y || pr.right != x + w || pr.bottom != y + h)
            SetWindowPos(s_hwnd, s_main, x, y, w, h, SWP_NOACTIVATE);

        InvalidateRect(s_hwnd, nullptr, FALSE);
        UpdateWindow(s_hwnd);
    }

    void Shutdown()
    {
        if (s_main && s_mainProc)
        {
            SetWindowLongPtrW(s_main, GWLP_WNDPROC, (LONG_PTR)s_mainProc);
            s_mainProc = nullptr;
        }
        if (s_hwnd)
        {
            DestroyWindow(s_hwnd);
            s_hwnd = nullptr;
        }
        if (s_fSmall) { DeleteObject(s_fSmall); s_fSmall = nullptr; }
        if (s_fSemi) { DeleteObject(s_fSemi); s_fSemi = nullptr; }
        if (s_fTitle) { DeleteObject(s_fTitle); s_fTitle = nullptr; }
        UnregisterClassW(kClass, GetModuleHandle(nullptr));
    }
}
