#pragma once

namespace DebugConsole
{
    void Initialize();
    void Shutdown();
    bool IsActive();
    void Print(const char* format, ...);
    void PrintThrottled(int channel, unsigned interval_ms, const char* format, ...);
}
