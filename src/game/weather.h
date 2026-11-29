// FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat), based on New Vegas Co-op by Zyrcxies
// (https://github.com/Zyrcxies/NewVegasCoop). Licence: see LICENSE (same licence as New Vegas Co-op).

#pragma once

#include "coop/coop.h"
#include "net/protocol.h"

#include <cstdint>

namespace game
{
    // Weather sync (docs/behaviour.md): the host sends its sky's weather; a guest outdoors in the same worldspace
    // takes it with the game's ForceWeather or SetWeather as an override, given back to the region (released) when
    // co-op ends, a save loads, on the main menu, or when the setting is turned off.
    class Weather
    {
    public:
        // worldReady: the world is loaded and no save is loading
        void Update(coop::Coop& coop, uint32_t now, bool on, bool worldReady);
        // Releases our override if the sky still has it
        void Release(const char* why);

    private:
        void Send(coop::Coop& coop, uint32_t now);
        void Follow(coop::Coop& coop, uint32_t now);

        uint32_t m_nextLook = 0, m_lastSent = 0;
        uint32_t m_sentSpace = 0, m_sentWeather = 0, m_sentFrom = 0;
        net::WeatherState m_host;
        bool m_pending = false;
        uint32_t m_nextApply = 0, m_applied = 0, m_appliedAt = 0;
        uint32_t m_override = 0;  // the weather we set as the sky's override, 0: none
        bool m_logged = false;
    };
}
