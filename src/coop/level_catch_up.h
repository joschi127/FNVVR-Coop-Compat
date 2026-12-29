// FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat), based on New Vegas Co-op by Zyrcxies
// (https://github.com/Zyrcxies/NewVegasCoop). Licence: see LICENSE (same licence as New Vegas Co-op).

#pragma once

#include <cstdint>

namespace coop
{
    // Level catch-up (docs/behaviour.md, bLevelCatchUp): a player below another player's level gets the XP for exactly
    // one level at a time, in quiet moments, until the levels are equal, so every level up (its menu, a perk every
    // second level, another plugin that fills the menu in) happens on its own. No game code here.
    class LevelCatchUp
    {
    public:
        static constexpr uint32_t kSettleMs = 15000;  // after joining or loading, before the first level
        static constexpr uint32_t kQuietMs = 3000;    // this long without a menu, combat, ... before each level
        static constexpr uint32_t kBetweenMs = 8000;  // after a level, so its menu and messages can come and go
        static constexpr uint32_t kRiseMs = 30000;    // XP given, still the same level after this long: give up (the menu comes after ~9 s)
        static constexpr int32_t kMaxStep = 1000000;  // more XP than this for one level is a misreading

        // We are in a co-op game with the world loaded and running (true every frame while so). Levels heard before
        // that don't count: a host that just loaded an older save may be below the level it last told.
        void Ready(bool ready, uint32_t now)
        {
            if (ready == m_ready)
                return;
            *this = LevelCatchUp();
            m_ready = ready;
            m_readySince = now;
        }
        bool IsReady() const { return m_ready; }

        // Whether a level heard at that time still counts
        bool Counts(uint32_t heardAt) const { return m_ready && static_cast<int32_t>(heardAt - m_readySince) > 0; }

        // The XP to give now (0: none). quiet: nothing is going on; level, xp: ours; nextXp: the XP at which the next
        // level starts; target: the highest level of the others that counts (0: none)
        int32_t Step(uint32_t now, bool quiet, int level, int32_t xp, int32_t nextXp, int target)
        {
            if (!m_ready || level < 1)
                return 0;
            if (level != m_level)
            {
                // Risen (by our XP or on its own), or the first look
                if (m_level)
                    m_nextAt = now + kBetweenMs;
                m_level = level;
                m_given = m_stuck = false;
            }
            if (!quiet)
            {
                m_quiet = false;
                return 0;
            }
            if (!m_quiet)
            {
                m_quiet = true;
                m_quietSince = now;
            }
            if (target <= level || m_stuck || now - m_readySince < kSettleMs || now - m_quietSince < kQuietMs)
                return 0;
            if (m_given)
            {
                m_stuck = now - m_givenAt >= kRiseMs;
                return 0;
            }
            if (m_nextAt && static_cast<int32_t>(now - m_nextAt) < 0)
                return 0;
            // Nothing missing: a level up from other XP is about to come, or the numbers make no sense; Stuck() if the
            // level doesn't rise in time
            m_given = true;
            m_givenAt = now;
            if (xp < 0 || nextXp <= xp || nextXp - xp > kMaxStep)
                return 0;
            return nextXp - xp;
        }

        // The game didn't rise a level with the XP (its highest level) or its XP numbers make no sense: nothing more is
        // given at this level until the next load or join
        bool Stuck() const { return m_stuck; }

    private:
        bool m_ready = false, m_quiet = false, m_given = false, m_stuck = false;
        uint32_t m_readySince = 0, m_quietSince = 0, m_givenAt = 0, m_nextAt = 0;
        int m_level = 0;
    };
}
