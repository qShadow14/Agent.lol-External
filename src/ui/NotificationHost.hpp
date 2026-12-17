#pragma once

#include "Components.hpp"

// Desktop toast host: notifications are drawn in their own click-through,
// always-on-top companion window at a corner of the primary screen instead of
// inside the app window. Each toast slides in from the nearest screen edge.
namespace UI::NotificationHost
{
    // Corner of the primary monitor's work area, matching the Settings
    // dropdown: 0 = Top Right, 1 = Bottom Right, 2 = Top Left, 3 = Bottom Left.
    enum Corner
    {
        TopRight = 0,
        BottomRight,
        TopLeft,
        BottomLeft,
    };

    void Initialize();
    void Push(const char* title, const char* message, NotificationType type = NotificationType::Info);
    // Expires old toasts, animates them, repositions the window for `corner`
    // and repaints. Called once per frame from the main loop.
    void Update(int corner = TopRight);
    void Shutdown();
}
