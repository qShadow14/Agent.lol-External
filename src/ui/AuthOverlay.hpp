#pragma once

#include "imgui.h"
#include "../config/Config.hpp"

// Frontend-only mock authentication.
//
// The login screen is drawn on top of the application and fades away once a
// session exists. There is no real auth: the Discord button simulates a
// connection and the email form signs in or signs up with any password as
// long as the address ends in "@gmail.com" (sign up also requires the two
// passwords to match). While the mock handshake runs, a skeleton placeholder
// of the dashboard is shown. Swap the attempt functions for a real backend
// later - the overlay only reads IsLoggedIn()/CurrentUser().
namespace UI::Auth
{
    bool        IsLoggedIn();
    const char* CurrentUser();

    // Ends the mock session; the login screen fades back in.
    void LogOut();

    // Call once per frame after the main UI. Draws nothing when fully signed in.
    void RenderLoginOverlay(AppConfig& cfg);
}
