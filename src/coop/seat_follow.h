// FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat), based on New Vegas Co-op by Zyrcxies
// (https://github.com/Zyrcxies/NewVegasCoop). Licence: see LICENSE (same licence as New Vegas Co-op).

#pragma once

#include <cstdint>

namespace coop
{
    // A guest's copy of an NPC that sits on the host (docs/behaviour.md, "NPCs that sit"). A sitting NPC's place is
    // inside its chair; steering a copy that doesn't sit to that place made it stand on the chair. So near the seat
    // the copy's legs are let go and it is asked to sit in the same furniture; sitting, it is left alone. These are
    // the pure decisions; the game side is game::Npcs.
    constexpr float kSeatReach = 200;               // our copy this near the host's seated place: sit, don't steer
    constexpr float kSeatFurnitureReach = 128;      // furniture this near the host's seated place is the seat
    constexpr uint32_t kSeatTryEveryMs = 2000;
    constexpr uint32_t kSeatTries = 3;              // per time the host's NPC sits down

    enum class SeatDo
    {
        Steer,  // copy it as usual (the host's NPC doesn't sit, or ours is too far from the seat)
        Sit,    // let go of its legs and ask it to sit in the furniture at the host's seated place
        Leave,  // let go of its legs and leave it where it is (sits, is sitting down, or ran out of tries)
    };

    // GetSitting: 0 not sitting, 1 wants to sit, 2 sitting down, 3 sitting, 4 wants to stand up
    inline bool SeatedOrSitting(int sitting) { return sitting >= 1 && sitting <= 4; }

    struct SeatFollow
    {
        uint32_t tries = 0;
        uint32_t nextTry = 0;
        bool saidGaveUp = false;

        // hostSits: the host's NPC sits; oursSitting: GetSitting of our copy; off: our copy's distance from the
        // host's NPC (game units)
        SeatDo Step(bool hostSits, int oursSitting, float off, uint32_t now)
        {
            if (!hostSits)
            {
                tries = 0;
                nextTry = 0;
                saidGaveUp = false;
                return SeatDo::Steer;
            }
            if (off > kSeatReach)
                return SeatDo::Steer;
            if (SeatedOrSitting(oursSitting))
                return SeatDo::Leave;
            if (tries >= kSeatTries || (nextTry && static_cast<int32_t>(now - nextTry) < 0))
                return SeatDo::Leave;
            ++tries;
            nextTry = now + kSeatTryEveryMs;
            if (!nextTry)
                nextTry = 1;
            return SeatDo::Sit;
        }

        // True once per time the host's NPC sits, when all tries are used and ours (after the last wait) doesn't sit
        bool GaveUp(int oursSitting, uint32_t now)
        {
            if (saidGaveUp || tries < kSeatTries || SeatedOrSitting(oursSitting) ||
                static_cast<int32_t>(now - nextTry) < 0)
                return false;
            saidGaveUp = true;
            return true;
        }
    };
}
