#include "AuthOverlay.hpp"

#include "Animation.hpp"
#include "Components.hpp"
#include "Logo.hpp"
#include "Theme.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

namespace UI::Auth
{
    namespace
    {
        enum class AuthMode { SignIn, SignUp };

        bool     s_loggedIn = false;
        AuthMode s_mode = AuthMode::SignIn;
        char     s_email[128] = "";
        char     s_pass[64] = "";
        char     s_confirm[64] = "";
        char     s_error[160] = "";
        char     s_user[64] = "guest";
        char     s_pendingUser[64] = "";
        bool     s_pendingSignup = false;

        // Mock handshake: any auth attempt "loads" for a moment while the
        // skeleton placeholder is shown, then signs in.
        bool  s_authenticating = false;
        float s_authEnd = -1.0f;
        constexpr float kAuthDelay = 3.0f;

        ImU32 WithA(ImU32 c, float a)
        {
            ImVec4 v = ImGui::ColorConvertU32ToFloat4((c >> 24) == 0 ? (c | 0xFF000000u) : c);
            v.w *= std::clamp(a, 0.0f, 1.0f);
            return ImGui::ColorConvertFloat4ToU32(v);
        }

        bool EndsWithNoCase(const std::string& s, const char* suffix)
        {
            size_t n = std::strlen(suffix);
            if (s.size() < n)
                return false;
            for (size_t i = 0; i < n; ++i)
            {
                char a = (char)std::tolower((unsigned char)s[s.size() - n + i]);
                char b = (char)std::tolower((unsigned char)suffix[i]);
                if (a != b)
                    return false;
            }
            return true;
        }

        void BeginAuthenticating(const char* user, bool signup)
        {
            s_authenticating = true;
            s_authEnd = (float)ImGui::GetTime() + kAuthDelay;
            std::snprintf(s_pendingUser, sizeof(s_pendingUser), "%s", user);
            s_pendingSignup = signup;
        }

        // Mock auth: any password works, the address must be a gmail and,
        // when signing up, both passwords have to match.
        void AttemptEmailAuth()
        {
            std::string email = s_email;
            while (!email.empty() && std::isspace((unsigned char)email.front()))
                email.erase(email.begin());
            while (!email.empty() && std::isspace((unsigned char)email.back()))
                email.pop_back();

            const bool signup = s_mode == AuthMode::SignUp;

            if (email.size() <= 10 || !EndsWithNoCase(email, "@gmail.com"))
            {
                std::snprintf(s_error, sizeof(s_error),
                              "Use a @gmail.com address, e.g. test@gmail.com");
                return;
            }
            if (s_pass[0] == '\0')
            {
                std::snprintf(s_error, sizeof(s_error), "Enter a password.");
                return;
            }
            if (signup && std::strcmp(s_pass, s_confirm) != 0)
            {
                std::snprintf(s_error, sizeof(s_error), "Passwords do not match.");
                return;
            }

            s_error[0] = 0;
            std::string name = email.substr(0, email.find('@'));
            BeginAuthenticating(name.c_str(), signup);
        }

        // ---- Skeleton loading -------------------------------------------
        // Monochrome placeholder blocks with a highlight that sweeps across,
        // shown while the mock handshake runs instead of a spinner.
        void SkeletonBlock(ImDrawList* dl, ImVec2 pos, ImVec2 size, float alpha, float t,
                           float radius = 3.0f)
        {
            if (size.x <= 0.0f || size.y <= 0.0f)
                return;
            const Theme::Palette& p = Theme::GetPalette();
            const ImU32 edge = WithA(p.elevatedBg, alpha);
            const ImU32 peak = WithA(p.hoverBg, alpha);
            dl->AddRectFilled(pos, pos + size, edge, radius);

            if (!UI::Anim::Enabled)
                return;

            const float band = std::min(size.x * 0.55f, 110.0f);
            const float travel = size.x + band * 2.0f;
            const float x = std::fmod(t * 150.0f, travel) - band;
            const float xc = x + band * 0.5f;
            const float a0 = std::max(x, 0.0f), a1 = std::min(xc, size.x);
            const float b0 = std::max(xc, 0.0f), b1 = std::min(x + band, size.x);
            dl->PushClipRect(pos, pos + size, true);
            if (a1 > a0)
                dl->AddRectFilledMultiColor(ImVec2(pos.x + a0, pos.y), ImVec2(pos.x + a1, pos.y + size.y),
                                           edge, peak, peak, edge);
            if (b1 > b0)
                dl->AddRectFilledMultiColor(ImVec2(pos.x + b0, pos.y), ImVec2(pos.x + b1, pos.y + size.y),
                                           peak, edge, edge, peak);
            dl->PopClipRect();
        }

        // Placeholder of the main window layout, so signing in reads as the
        // dashboard loading in rather than a generic spinner.
        void DrawAppSkeleton(ImDrawList* dl, ImVec2 size, float alpha)
        {
            const Theme::Palette& p = Theme::GetPalette();
            const float t = (float)ImGui::GetTime();
            auto block = [&](float x, float y, float w, float h, float r = 3.0f) {
                SkeletonBlock(dl, ImVec2(x, y), ImVec2(w, h), alpha, t, r);
            };

            // Top bar: brand, nav pills, window controls.
            block(14, 15, 26, 26, 6);
            block(50, 17, 56, 10);
            block(50, 31, 84, 7);
            const int navCount = 8;
            const float pillW = 26.0f, gap = 14.0f;
            const float total = navCount * pillW + (navCount - 1) * gap;
            const float nx = (size.x - total) * 0.5f;
            for (int i = 0; i < navCount; ++i)
                block(nx + i * (pillW + gap), 21, pillW, 13, 6);
            block(size.x - 130, 20, 30, 16, 4);
            block(size.x - 86, 20, 30, 16, 4);
            dl->AddLine(ImVec2(0, 56.5f), ImVec2(size.x, 56.5f), WithA(p.border, alpha));

            // Page header.
            block(14, 64, 110, 13, 4);
            block(14, 84, 170, 7);
            block(size.x - 84, 64, 70, 20, 10);

            // Two content columns.
            const float colW = (size.x - 28.0f - 16.0f) * 0.5f;
            for (int c = 0; c < 2; ++c)
            {
                const float cx = 14.0f + c * (colW + 16.0f);
                float y = 112.0f;
                block(cx, y, 84, 9);
                block(cx + 90, y + 1, 56, 6);
                y += 18.0f;
                block(cx, y, colW, 58, 6);
                y += 66.0f;
                for (int r = 0; r < 3; ++r)
                {
                    block(cx, y, colW * 0.55f, 7);
                    block(cx + colW - 36.0f, y, 36, 7);
                    y += 16.0f;
                }
                y += 10.0f;
                block(cx, y, 70, 9);
                y += 18.0f;
                block(cx, y, colW, 32, 6);
                block(cx, y + 40.0f, colW, 32, 6);
            }
        }
    }

    bool IsLoggedIn() { return s_loggedIn; }
    const char* CurrentUser() { return s_user; }

    void LogOut()
    {
        s_loggedIn = false;
        s_authenticating = false;
        s_authEnd = -1.0f;
        s_error[0] = 0;
        s_confirm[0] = 0;
    }

    void RenderLoginOverlay(AppConfig& cfg)
    {
        (void)cfg;
        float target = s_loggedIn ? 0.0f : 1.0f;
        float alpha = Anim::GetFloat(ImGui::GetID("authFade"), target, 10.0f, target);
        if (alpha < 0.01f)
            return;

        const Theme::Palette& p = Theme::GetPalette();
        ImGuiIO& io = ImGui::GetIO();
        ImGui::SetNextWindowPos(ImVec2(0, 0), ImGuiCond_Always);
        ImGui::SetNextWindowSize(io.DisplaySize, ImGuiCond_Always);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, alpha);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImGui::ColorConvertU32ToFloat4(p.windowBg));

        ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                 ImGuiWindowFlags_NoSavedSettings |
                                 ImGuiWindowFlags_NoBringToFrontOnFocus;
        if (s_loggedIn)
            flags |= ImGuiWindowFlags_NoInputs; // can't be clicked while fading out
        ImGui::Begin("##auth", nullptr, flags);

        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 winSize = ImGui::GetWindowSize();
        const float now = (float)ImGui::GetTime();

        // Finish the mock handshake once its timer elapses.
        if (s_authenticating && now >= s_authEnd)
        {
            s_authenticating = false;
            std::snprintf(s_user, sizeof(s_user), "%s", s_pendingUser);
            s_loggedIn = true;
            s_pass[0] = 0;
            s_confirm[0] = 0;
            std::string msg = s_pendingSignup
                ? std::string("Account created. Welcome, ") + s_user + "."
                : std::string("Welcome back, ") + s_user + ".";
            UI::PushNotification(s_pendingSignup ? "Account created" : "Signed in", msg.c_str(),
                                 UI::NotificationType::Success);
        }

        // While authenticating (and while fading out) show the app skeleton.
        if (s_authenticating || s_loggedIn)
        {
            DrawAppSkeleton(dl, winSize, alpha);
            ImGui::End();
            ImGui::PopStyleColor();
            ImGui::PopStyleVar(2);
            return;
        }

        const float cx = winSize.x * 0.5f;
        const float colW = 300.0f;
        const float x0 = cx - colW * 0.5f;
        const float top = std::max(24.0f, (winSize.y - 420.0f) * 0.45f);
        const bool signup = s_mode == AuthMode::SignUp;

        // Centered text helper (draw-list based so it can be alpha-faded).
        auto centered = [&](ImFont* font, float y, const char* str, ImU32 col) {
            if (!font || !str)
                return;
            ImGui::PushFont(font);
            ImVec2 ts = ImGui::CalcTextSize(str);
            ImGui::PopFont();
            dl->AddText(font, font->FontSize, ImVec2(cx - ts.x * 0.5f, y), WithA(col, alpha), str);
        };

        // Brand.
        const float logoSize = 42.0f;
        DrawLogo(ImVec2(cx - logoSize * 0.5f, top), logoSize, alpha);
        ImFont* logoFont = Theme::FontLogo ? Theme::FontLogo : ImGui::GetFont();
        centered(logoFont, top + 48.0f, "agent.lol", p.text);
        centered(Theme::FontTitle, top + 88.0f, signup ? "Create account" : "Welcome back", p.text);
        centered(Theme::FontSmall, top + 117.0f,
                 signup ? "Sign up to get started" : "Sign in to continue", p.textSecondary);

        // Sign In / Sign Up switch.
        const float tabW = 84.0f;
        ImGui::SetCursorPos(ImVec2(cx - tabW - 5.0f, top + 142.0f));
        if (Button("Sign In##authTabIn", ImVec2(tabW, 26.0f), !signup) && signup)
        {
            s_mode = AuthMode::SignIn;
            s_error[0] = 0;
        }
        ImGui::SetCursorPos(ImVec2(cx + 5.0f, top + 142.0f));
        if (Button("Sign Up##authTabUp", ImVec2(tabW, 26.0f), signup) && !signup)
        {
            s_mode = AuthMode::SignUp;
            s_error[0] = 0;
        }

        // Discord (mock handshake -> signed in).
        ImGui::SetCursorPos(ImVec2(x0, top + 180.0f));
        if (Button("Continue with Discord", ImVec2(colW, 32.0f)))
            BeginAuthenticating("discorduser", false);

        // "or" divider.
        {
            float y = top + 224.0f;
            float lineW = (colW - 44.0f) * 0.5f;
            dl->AddLine(ImVec2(x0, y + 8.0f), ImVec2(x0 + lineW, y + 8.0f), WithA(p.border, alpha));
            dl->AddLine(ImVec2(x0 + colW - lineW, y + 8.0f), ImVec2(x0 + colW, y + 8.0f), WithA(p.border, alpha));
            centered(Theme::FontSmall, y, "or", p.textDisabled);
        }

        // Email + password (+ confirmation when signing up).
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10, 7));
        ImGui::SetCursorPos(ImVec2(x0, top + 244.0f));
        ImGui::SetNextItemWidth(colW);
        bool submitEmail = ImGui::InputTextWithHint("##email", "you@gmail.com", s_email, sizeof(s_email),
                                                   ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::SetCursorPos(ImVec2(x0, top + 278.0f));
        ImGui::SetNextItemWidth(colW);
        bool submitPass = ImGui::InputTextWithHint("##pass", "Password", s_pass, sizeof(s_pass),
                                                  ImGuiInputTextFlags_Password |
                                                  ImGuiInputTextFlags_EnterReturnsTrue);
        bool submitConfirm = false;
        if (signup)
        {
            ImGui::SetCursorPos(ImVec2(x0, top + 312.0f));
            ImGui::SetNextItemWidth(colW);
            submitConfirm = ImGui::InputTextWithHint("##confirm", "Confirm password", s_confirm,
                                                    sizeof(s_confirm),
                                                    ImGuiInputTextFlags_Password |
                                                    ImGuiInputTextFlags_EnterReturnsTrue);
        }
        ImGui::PopStyleVar(1);

        ImGui::SetCursorPos(ImVec2(x0, top + (signup ? 350.0f : 316.0f)));
        bool submit = Button(signup ? "Create Account##authSubmit" : "Sign In##authSubmit",
                             ImVec2(colW, 32.0f), true);
        if (submit || submitEmail || submitPass || submitConfirm)
            AttemptEmailAuth();

        if (s_error[0])
            centered(Theme::FontSmall, top + (signup ? 390.0f : 356.0f), s_error, p.text);

        centered(Theme::FontSmall, winSize.y - 34.0f,
                 "UI only - any password works, the email must end in @gmail.com", p.textDisabled);

        ImGui::End();
        ImGui::PopStyleColor();
        ImGui::PopStyleVar(2);
    }
}
