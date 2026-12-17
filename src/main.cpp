#include "application/Application.hpp"
#include <windows.h>

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
    Application app;
    if (!app.Initialize())
        return 1;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    int result = app.Run();
    app.Shutdown();
    return result;
}
