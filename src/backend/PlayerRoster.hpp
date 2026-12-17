#pragma once

#include <cstddef>
#include <string>
#include <vector>

// Shared player roster.
//
// The backend owns the data: it calls Add() / Remove() / Clear() when the
// game reports players joining or leaving the server. The Players tab only
// reads All() and renders whatever is currently in the list.
//
// The list is plain global state (same thread as the UI loop) - call the
// mutators from the backend's Poll()/game-update path on the UI thread.
namespace PlayerRoster
{
    struct Entry
    {
        std::string name;
        std::string team;
        std::string weapon;
        float health = 100.0f;
        float armor = 0.0f;
        float distance = 0.0f;
        int   ping = 0;
    };

    // --- Backend API -----------------------------------------------------
    void Add(const Entry& entry);
    void Add(Entry&& entry);
    bool Remove(const std::string& name); // removes the first player with that name
    bool RemoveAt(std::size_t index);
    void Clear();

    // --- UI access ---------------------------------------------------------
    const std::vector<Entry>& All();
    std::size_t Count();
}
