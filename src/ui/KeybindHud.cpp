#include "KeybindHud.hpp"

#include "Theme.hpp"
#include "imgui.h"

#include "Components.hpp"

#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <cstring>

// Small GDI companion window: a passive, draggable card listing the
// keybinds. Always on top (WS_EX_TOPMOST); rows are grey while idle and
// light up white while the key is held down.
// It appears only when at least one keybind is set, and the user
// can drag it to place it wherever they want (it does not follow the
// main menu). Dragging uses the same mechanism as the main menu: the
// card reports itself as a caption (WM_NCHITTEST -> HTCAPTION) so the
// OS runs its native move loop.

namespace UI::KeybindHud
{
    namespace
    {
        COLORREF Ref(ImU32 c) { return RGB((c >> 0) & 0xFF, (c >> 8) & 0xFF, (c >> 16) & 0xFF); }

        HWND s_hwnd = nullptr;
        HWND s_main = nullptr;
        bool s_visible = false;
        uint64_t s_lastHash = 0; // repaint only when the rows change
        bool s_wasDown[16] = {}; // previous held state per keybind (edge detect)
        bool s_wasDownBinds[Bind::Count] = {}; // same, for the inline toggle keybinds

        HFONT s_fSmall = nullptr;
        HFONT s_fSemi = nullptr;

        struct Row
        {
            char label[40];
            char key[24];
            bool active;  // key currently held
            bool enabled; // feature switched on
        };
        constexpr int kMaxRows = 32;
        Row s_rows[kMaxRows];
        int s_rowCount = 0;

        const wchar_t* kClass = L"agentlol_bindhud";
        constexpr int kWidth = 196;
        constexpr int kRowH = 18;
        constexpr int kPad = 10;
        constexpr int kToggleW = 22;
        constexpr int kToggleH = 11;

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

        // Small pill switch showing whether the feature is on: white pill
        // with a dark knob on the right when on, dark pill with a grey knob
        // on the left when off.
        void Toggle(HDC dc, int x, int y, bool on)
        {
            HBRUSH bg = CreateSolidBrush(on ? RGB(255, 255, 255) : RGB(34, 34, 34));
            HPEN pen = CreatePen(PS_SOLID, 1, on ? RGB(255, 255, 255) : RGB(85, 85, 85));
            HGDIOBJ ob = SelectObject(dc, bg);
            HGDIOBJ op = SelectObject(dc, pen);
            RoundRect(dc, x, y, x + kToggleW, y + kToggleH, kToggleH, kToggleH);
            SelectObject(dc, ob);
            SelectObject(dc, op);
            DeleteObject(bg);
            DeleteObject(pen);

            HBRUSH knob = CreateSolidBrush(on ? RGB(15, 15, 15) : RGB(120, 120, 120));
            HGDIOBJ ob2 = SelectObject(dc, knob);
            HGDIOBJ op2 = SelectObject(dc, GetStockObject(NULL_PEN));
            const int kx = on ? x + kToggleW - kToggleH + 1 : x + 1;
            Ellipse(dc, kx, y + 1, kx + kToggleH - 3, y + kToggleH - 2);
            SelectObject(dc, ob2);
            SelectObject(dc, op2);
            DeleteObject(knob);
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
                const int tw = TextWidth(dc, s_fSmall, r.key);
                const int toggleX = w - kPad - kToggleW;
                const int keyX = toggleX - 6 - tw;
                if (r.active)
                {
                    // Neon white: a dim halo around the text and dot makes
                    // the active row glow.
                    const COLORREF glow = RGB(70, 70, 70);
                    static const int ox[4] = { 1, -1, 0, 0 };
                    static const int oy[4] = { 0, 0, 1, -1 };
                    for (int g = 0; g < 4; ++g)
                    {
                        Text(dc, s_fSmall, kPad + 11 + ox[g], y + oy[g], glow, r.label);
                        Text(dc, s_fSmall, keyX + ox[g], y + oy[g], glow, r.key);
                    }
                    Dot(dc, kPad + 3, y + 7, 4, RGB(110, 110, 110)); // halo
                    Dot(dc, kPad + 3, y + 7, 2, RGB(255, 255, 255));
                    Text(dc, s_fSmall, kPad + 11, y, RGB(255, 255, 255), r.label);
                    Text(dc, s_fSmall, keyX, y, RGB(255, 255, 255), r.key);
                }
                else
                {
                    const COLORREF col = r.enabled ? RGB(225, 225, 225) : RGB(150, 150, 150);
                    Dot(dc, kPad + 3, y + 7, 2, col);
                    Text(dc, s_fSmall, kPad + 11, y, col, r.label);
                    Text(dc, s_fSmall, keyX, y, col, r.key);
                }
                Toggle(dc, toggleX, y + 2, r.enabled);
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
            // Same drag mechanism as the main menu: report the whole card as
            // a caption so Windows runs its native, smooth move loop.
            case WM_NCHITTEST:
                return HTCAPTION;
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

        // Windows virtual-key code for an ImGuiKey (0 = unknown).
        int VkForImGuiKey(int key)
        {
            if (key >= ImGuiKey_A && key <= ImGuiKey_Z)
                return 'A' + (key - ImGuiKey_A);
            if (key >= ImGuiKey_0 && key <= ImGuiKey_9)
                return '0' + (key - ImGuiKey_0);
            if (key >= ImGuiKey_F1 && key <= ImGuiKey_F24)
                return VK_F1 + (key - ImGuiKey_F1);
            if (key >= ImGuiKey_Keypad0 && key <= ImGuiKey_Keypad9)
                return VK_NUMPAD0 + (key - ImGuiKey_Keypad0);
            switch (key)
            {
            case ImGuiKey_Tab: return VK_TAB;
            case ImGuiKey_LeftArrow: return VK_LEFT;
            case ImGuiKey_RightArrow: return VK_RIGHT;
            case ImGuiKey_UpArrow: return VK_UP;
            case ImGuiKey_DownArrow: return VK_DOWN;
            case ImGuiKey_PageUp: return VK_PRIOR;
            case ImGuiKey_PageDown: return VK_NEXT;
            case ImGuiKey_Home: return VK_HOME;
            case ImGuiKey_End: return VK_END;
            case ImGuiKey_Insert: return VK_INSERT;
            case ImGuiKey_Delete: return VK_DELETE;
            case ImGuiKey_Backspace: return VK_BACK;
            case ImGuiKey_Space: return VK_SPACE;
            case ImGuiKey_Enter: return VK_RETURN;
            case ImGuiKey_Escape: return VK_ESCAPE;
            case ImGuiKey_LeftCtrl: return VK_LCONTROL;
            case ImGuiKey_LeftShift: return VK_LSHIFT;
            case ImGuiKey_LeftAlt: return VK_LMENU;
            case ImGuiKey_LeftSuper: return VK_LWIN;
            case ImGuiKey_RightCtrl: return VK_RCONTROL;
            case ImGuiKey_RightShift: return VK_RSHIFT;
            case ImGuiKey_RightAlt: return VK_RMENU;
            case ImGuiKey_RightSuper: return VK_RWIN;
            case ImGuiKey_Menu: return VK_APPS;
            case ImGuiKey_Apostrophe: return VK_OEM_7;
            case ImGuiKey_Comma: return VK_OEM_COMMA;
            case ImGuiKey_Minus: return VK_OEM_MINUS;
            case ImGuiKey_Period: return VK_OEM_PERIOD;
            case ImGuiKey_Slash: return VK_OEM_2;
            case ImGuiKey_Semicolon: return VK_OEM_1;
            case ImGuiKey_Equal: return VK_OEM_PLUS;
            case ImGuiKey_LeftBracket: return VK_OEM_4;
            case ImGuiKey_Backslash: return VK_OEM_5;
            case ImGuiKey_RightBracket: return VK_OEM_6;
            case ImGuiKey_GraveAccent: return VK_OEM_3;
            case ImGuiKey_CapsLock: return VK_CAPITAL;
            case ImGuiKey_ScrollLock: return VK_SCROLL;
            case ImGuiKey_NumLock: return VK_NUMLOCK;
            case ImGuiKey_PrintScreen: return VK_SNAPSHOT;
            case ImGuiKey_Pause: return VK_PAUSE;
            case ImGuiKey_KeypadDecimal: return VK_DECIMAL;
            case ImGuiKey_KeypadDivide: return VK_DIVIDE;
            case ImGuiKey_KeypadMultiply: return VK_MULTIPLY;
            case ImGuiKey_KeypadSubtract: return VK_SUBTRACT;
            case ImGuiKey_KeypadAdd: return VK_ADD;
            case ImGuiKey_KeypadEnter: return VK_RETURN;
            case ImGuiKey_KeypadEqual: return VK_OEM_PLUS;
            default: return 0;
            }
        }

        bool KeyDown(int key)
        {
            if (key >= 1000)
            {
                // Mouse buttons: read the physical state globally.
                static const int kVk[5] = { VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2 };
                const int idx = key - 1000;
                if (idx >= 0 && idx < 5 && (GetAsyncKeyState(kVk[idx]) & 0x8000))
                    return true;
                return idx >= 0 && idx < 5 && ImGui::IsMouseDown(idx);
            }
            if (key > 0)
            {
                // GetAsyncKeyState is global: the row lights up even while
                // another window (or the game) has focus.
                const int vk = VkForImGuiKey(key);
                if (vk && (GetAsyncKeyState(vk) & 0x8000))
                    return true;
                return ImGui::IsKeyDown((ImGuiKey)key);
            }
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

    void Update(AppConfig& cfg, bool visible, bool hotkeysEnabled)
    {
        if (!s_hwnd)
            return;

        // Every bound key, its label and the feature it toggles. Pressing a
        // bound key anywhere (game, desktop, other apps) flips the feature.
        struct Entry { const char* label; int key; bool* feature; };
        const Entry entries[] = {
            { "Aim Key", cfg.aimKey, &cfg.aimAssist },
            { "Trigger Key", cfg.triggerKey, &cfg.triggerEnabled },
            { "Silent Key", cfg.silentAimKey, &cfg.silentAim },
            { "ESP Key", cfg.espKey, &cfg.espBoxes },
            { "Speed Key", cfg.speedKey, &cfg.speedEnabled },
            { "Flight Key", cfg.flightKey, &cfg.flightEnabled },
            { "Jump Key", cfg.jumpKey, &cfg.infiniteJump },
            { "No Clip Key", cfg.noClipKey, &cfg.noClip },
            { "Recoil Key", cfg.recoilKey, &cfg.recoilControl },
            { "Loot Key", cfg.lootKey, &cfg.autoLoot },
            { "Heal Key", cfg.healKey, &cfg.autoHeal },
            { "Slide Key", cfg.slideKey, &cfg.slideEnabled },
            { "Ladder Key", cfg.ladderKey, &cfg.ladderClimb },
            { "Reload Key", cfg.reloadKey, &cfg.autoReload },
        };
        const int entryCount = (int)(sizeof(entries) / sizeof(entries[0]));

        // Hotkeys fire even while the menu is focused (pressing the bound key
        // in the menu turns the toggle on). They are only suppressed while a
        // key is being captured - so the press that binds a key doesn't also
        // fire it - and while typing in a text field.
        static bool s_wasCapturing = false;
        const bool capturingNow = UI::IsCapturingKeybind();
        const bool suppress = capturingNow || s_wasCapturing || ImGui::GetIO().WantTextInput;
        s_wasCapturing = capturingNow;
        const bool fireHotkeys = hotkeysEnabled && !suppress;

        s_rowCount = 0;
        for (int i = 0; i < entryCount; ++i)
        {
            const Entry& e = entries[i];
            const bool down = e.key != 0 && KeyDown(e.key);
            if (down && !s_wasDown[i] && fireHotkeys && e.feature)
                *e.feature = !*e.feature;
            s_wasDown[i] = down;
            if (e.key == 0 || s_rowCount >= kMaxRows)
                continue;
            Row& r = s_rows[s_rowCount++];
            std::snprintf(r.label, sizeof(r.label), "%s", e.label);
            KeyName(e.key, r.key, sizeof(r.key));
            r.active = down;
            r.enabled = e.feature ? *e.feature : false;
        }

        // Inline keybinds from the toggle rows (the little key squares).
        for (int i = 0; i < Bind::Count; ++i)
        {
            const int key = cfg.hotkeys[i];
            bool* feature = FeatureForSlot(cfg, (Bind::Slot)i);
            const bool down = key != 0 && KeyDown(key);
            if (down && !s_wasDownBinds[i] && fireHotkeys && feature)
                *feature = !*feature;
            s_wasDownBinds[i] = down;
            if (key == 0 || s_rowCount >= kMaxRows)
                continue;
            Row& r = s_rows[s_rowCount++];
            std::snprintf(r.label, sizeof(r.label), "%s", Bind::SlotLabel((Bind::Slot)i));
            KeyName(key, r.key, sizeof(r.key));
            r.active = down;
            r.enabled = feature ? *feature : false;
        }

        // The box activates only when at least one keybind is set.
        visible = visible && s_rowCount > 0;
        if (visible != s_visible)
        {
            s_visible = visible;
            ShowWindow(s_hwnd, visible ? SW_SHOWNOACTIVATE : SW_HIDE);
        }
        if (!visible)
            return;

        // The window is not glued to the menu anymore: the user can drag
        // it and place it wherever they want. Only resize it to fit the
        // rows (height follows the row count, position is user-controlled).
        {
            const int h = 30 + s_rowCount * kRowH + 8;
            RECT pr;
            GetWindowRect(s_hwnd, &pr);
            if (pr.bottom - pr.top != h)
                SetWindowPos(s_hwnd, nullptr, pr.left, pr.top, kWidth, h,
                             SWP_NOZORDER | SWP_NOACTIVATE);
        }

        // Repaint only when the visible rows actually changed (a key being
        // held flips its row between grey and white) - repainting every
        // frame made the window churn while being dragged.
        uint64_t hash = 1469598103934665603ull;
        auto mix = [&hash](const char* str) {
            for (; *str; ++str)
            {
                hash ^= (unsigned char)*str;
                hash *= 1099511628211ull;
            }
        };
        for (int i = 0; i < s_rowCount; ++i)
        {
            mix(s_rows[i].label);
            mix(s_rows[i].key);
            hash ^= s_rows[i].active ? 1ull : 0ull;
            hash *= 1099511628211ull;
            hash ^= s_rows[i].enabled ? 1ull : 0ull;
            hash *= 1099511628211ull;
        }
        if (hash != s_lastHash)
        {
            s_lastHash = hash;
            InvalidateRect(s_hwnd, nullptr, FALSE);
            UpdateWindow(s_hwnd);
        }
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
