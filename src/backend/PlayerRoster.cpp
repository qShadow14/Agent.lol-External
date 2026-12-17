#include "PlayerRoster.hpp"

#include <utility>

namespace PlayerRoster
{
    namespace
    {
        std::vector<Entry> g_entries;
    }

    void Add(const Entry& entry) { g_entries.push_back(entry); }
    void Add(Entry&& entry) { g_entries.push_back(std::move(entry)); }

    bool Remove(const std::string& name)
    {
        for (auto it = g_entries.begin(); it != g_entries.end(); ++it)
        {
            if (it->name == name)
            {
                g_entries.erase(it);
                return true;
            }
        }
        return false;
    }

    bool RemoveAt(std::size_t index)
    {
        if (index >= g_entries.size())
            return false;
        g_entries.erase(g_entries.begin() + (std::ptrdiff_t)index);
        return true;
    }

    void Clear() { g_entries.clear(); }

    const std::vector<Entry>& All() { return g_entries; }
    std::size_t Count() { return g_entries.size(); }
}
