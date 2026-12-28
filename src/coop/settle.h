// FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat), based on New Vegas Co-op by Zyrcxies (https://github.com/Zyrcxies/NewVegasCoop). Reusing this code? See LICENSE: credit and the same license are required.

#pragma once

#include <cstdint>

#include "coop/clock.h"

namespace coop
{
    // FNVVR-Coop-Compat: the game settles after a load or a door: a load wait doesn't slow the world and the player isn't
    // moved to follow the group until then. That is from the first frame of the player's door fade until kGraceMs after
    // the change of place. The grace also runs from the fade's end: the fade out ends one frame before the game moves the
    // player, and a world slowed in that frame hung the game (its physics had a whole frame to catch up in steps 10000
    // times smaller, too small to change its clock). A fade over kLongestFadeMs (another mod's) stops counting.
    // An open menu counts too, with the grace after it: menus fade in and out with the game's time, so in a slowed world
    // a message box or the barter menu stayed invisible over a blurred picture (headset session h31, run c129).
    // The fade idea is from Mojave Together 5.0.3 and 5.0.4 (Alatvian).
    class Settle
    {
    public:
        static constexpr uint32_t kGraceMs = 1500, kLongestFadeMs = 5000;

        void Restart(uint32_t now) { m_until = now + kGraceMs; }

        // Call once a frame or more; space 0: our place isn't known.
        bool Settling(uint32_t now, uint32_t space, bool fading, bool menu = false)
        {
            if (menu)
                Restart(now);
            if (space && space != m_space)
            {
                m_space = space;
                Restart(now);
            }
            if (fading)
            {
                if (!m_fading)
                    m_fadeSince = now;
                m_fading = true;
                m_fadeTooLong = m_fadeTooLong || now - m_fadeSince >= kLongestFadeMs;
                if (!m_fadeTooLong)
                    return true;
            }
            else if (m_fading)
            {
                if (!m_fadeTooLong)
                    Restart(now);
                m_fading = m_fadeTooLong = false;
            }
            return menu || !IsDue(now, m_until);
        }
        bool FadeTooLong() const { return m_fadeTooLong; }

    private:
        uint32_t m_space = 0, m_until = 0, m_fadeSince = 0;
        bool m_fading = false, m_fadeTooLong = false;
    };
}
