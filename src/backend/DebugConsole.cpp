#include "DebugConsole.hpp"

#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <unordered_map>

namespace
{
    std::mutex g_consoleMutex;
    std::unordered_map<int, unsigned long long> g_lastPrint;
    bool g_initialized = false;
    bool g_ownsConsole = false;

    void WriteLine(const char* format, va_list args)
    {
        std::printf("[agent.lol] ");
        std::vprintf(format, args);
        std::printf("\n");
        std::fflush(stdout);
    }
}

namespace DebugConsole
{
    void Initialize()
    {
        if (g_initialized)
            return;

        g_initialized = true;

        if (!GetConsoleWindow() && AllocConsole())
            g_ownsConsole = true;

        FILE* out = nullptr;
        FILE* err = nullptr;
        FILE* in = nullptr;
        freopen_s(&out, "CONOUT$", "w", stdout);
        freopen_s(&err, "CONOUT$", "w", stderr);
        freopen_s(&in, "CONIN$", "r", stdin);

        SetConsoleOutputCP(CP_UTF8);
        SetConsoleTitleW(L"agent.lol debug console");

        HWND console = GetConsoleWindow();
        if (console)
        {
            if (g_ownsConsole)
            {
                HMENU menu = GetSystemMenu(console, FALSE);
                if (menu)
                    DeleteMenu(menu, SC_CLOSE, MF_BYCOMMAND);
                SetWindowPos(console, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
            }
        }

        Print("console initialized");
    }

    void Shutdown()
    {
        if (!g_initialized)
            return;

        std::fflush(stdout);
        g_initialized = false;

        if (g_ownsConsole)
        {
            FreeConsole();
            g_ownsConsole = false;
        }
    }

    bool IsActive()
    {
        return g_initialized;
    }

    void Print(const char* format, ...)
    {
        if (!g_initialized)
            return;

        std::lock_guard<std::mutex> lock(g_consoleMutex);
        va_list args;
        va_start(args, format);
        WriteLine(format, args);
        va_end(args);
    }

    void PrintThrottled(int channel, unsigned interval_ms, const char* format, ...)
    {
        if (!g_initialized)
            return;

        std::lock_guard<std::mutex> lock(g_consoleMutex);
        const unsigned long long now = GetTickCount64();
        auto it = g_lastPrint.find(channel);
        if (it != g_lastPrint.end() && now - it->second < interval_ms)
            return;
        g_lastPrint[channel] = now;

        va_list args;
        va_start(args, format);
        WriteLine(format, args);
        va_end(args);
    }
}
