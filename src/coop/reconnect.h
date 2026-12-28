// New Vegas Co-op by Zyrcxies (https://github.com/Zyrcxies/NewVegasCoop). Reusing this code? See LICENSE: credit and the same license are required.
// Added in FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat): a quick reconnect replaces the old
// connection. Idea from Mojave Together 1.0.0 (Alatvian).

#pragma once

#include <string>

namespace coop
{
    // FNVVR-Coop-Compat: whether a player being welcomed (name, from: the address, or the Steam name for Steam) is the
    // same player as one the host still has a connection for. A player whose game crashed or who left and joined again
    // within ENet's or Steam's timeout came back while the old connection was still open, and both were in the game
    // (a second character standing still). Same name and same origin only; an empty one never matches.
    inline bool IsReconnectOf(const std::string& oldName, const std::string& oldFrom, const std::string& newName,
        const std::string& newFrom)
    {
        return !newName.empty() && !newFrom.empty() && oldName == newName && oldFrom == newFrom;
    }
}
