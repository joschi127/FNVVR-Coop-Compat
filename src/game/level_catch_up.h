// FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat), based on New Vegas Co-op by Zyrcxies
// (https://github.com/Zyrcxies/NewVegasCoop). Licence: see LICENSE (same licence as New Vegas Co-op).

#pragma once

#include "coop/level_catch_up.h"

#include <cstdint>

namespace game
{
    class Progress;

    // Level catch-up (docs/behaviour.md, bLevelCatchUp), host and guests alike: tells the others our level and, when
    // someone is above it, gives us the XP for one level at a time in quiet moments
    class LevelCatchUp
    {
    public:
        void Update(Progress& progress, uint32_t now, bool on);

    private:
        const char* Blocker() const;

        coop::LevelCatchUp m_steps;
        uint32_t m_nextLook = 0;
        int m_told = 0;  // the target the player was told about
        bool m_toldStuck = false;
        const char* m_lastBlocker = nullptr;
    };
}
