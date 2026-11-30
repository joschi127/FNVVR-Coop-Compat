// FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat), based on New Vegas Co-op by Zyrcxies
// (https://github.com/Zyrcxies/NewVegasCoop). Licence: see LICENSE (same licence as New Vegas Co-op).

#pragma once

#include <cstdint>

namespace coop
{
    // A guest's copy of an NPC that sits on the host (docs/behaviour.md, "NPCs that sit"). A sitting NPC's place is
    // inside its chair; steering a copy that doesn't sit to that place made it stand on the chair. So near the seat
    // the copy's legs are let go and it is asked to sit in the same furniture; sitting there, it is left alone. While
    // it waits for the next try, and after the last one, it is held standing where it was when first asked, so its own
    // AI can't walk it away or into another chair. These are the pure decisions; the game side is game::Npcs.
    constexpr float kSeatReach = 200;               // our copy this near the host's seated place: sit, don't steer
    constexpr float kSeatFurnitureReach = 128;      // furniture this near the host's seated place is the seat
    constexpr float kSeatSameSpot = 64;             // ours seated this near the host's seated place sits in its seat
    constexpr uint32_t kSeatTryEveryMs = 7000;      // a copy standing beside the seat walks there first (~3-5 s)
    constexpr uint32_t kSeatTries = 3;              // per time the host's NPC sits down
    constexpr uint32_t kSeatSettleMs = 6000;        // after asking, its legs stay free this long to walk over and sit down

    enum class SeatDo
    {
        Steer,  // copy it as usual (the host's NPC doesn't sit, ours is too far from the seat, or sits in another one)
        Sit,    // let go of its legs and ask it to sit in the furniture at the host's seated place
        Leave,  // let go of its legs and leave it alone (sits in the host's seat, sits down near it, or was just asked)
        Hold,   // hold it standing where it was first asked (between tries and after the last one)
    };

    // GetSitting: 0 not sitting, 1 wants to sit, 2 sitting down, 3 sitting, 4 wants to stand up
    inline bool SeatedOrSitting(int sitting) { return sitting >= 1 && sitting <= 4; }

    // Ours counts as sitting where the host's NPC sits: sitting down (1, 2) near its place, or seated or standing up
    // (3, 4) at it. off: our copy's distance from the host's NPC (game units)
    inline bool InHostsSeat(int oursSitting, float off)
    {
        if (oursSitting == 1 || oursSitting == 2)
            return off <= kSeatReach;
        if (oursSitting == 3 || oursSitting == 4)
            return off <= kSeatSameSpot;
        return false;
    }

    struct SeatFollow
    {
        uint32_t tries = 0;
        uint32_t nextTry = 0;
        uint32_t askedAt = 0;
        bool saidGaveUp = false;

        // hostSits: the host's NPC sits; oursSitting: GetSitting of our copy; off: our copy's distance from the
        // host's NPC (game units)
        SeatDo Step(bool hostSits, int oursSitting, float off, uint32_t now)
        {
            if (!hostSits)
            {
                tries = 0;
                nextTry = 0;
                askedAt = 0;
                saidGaveUp = false;
                return SeatDo::Steer;
            }
            if (off > kSeatReach)
                return SeatDo::Steer;
            if (InHostsSeat(oursSitting, off))
                return SeatDo::Leave;
            if (SeatedOrSitting(oursSitting))
                return SeatDo::Steer;  // sits in another seat: copied as usual, which stands it up
            if (tries < kSeatTries && (!nextTry || static_cast<int32_t>(now - nextTry) >= 0))
            {
                ++tries;
                askedAt = now;
                nextTry = now + kSeatTryEveryMs;
                if (!nextTry)
                    nextTry = 1;
                return SeatDo::Sit;
            }
            if (tries && now - askedAt < kSeatSettleMs)
                return SeatDo::Leave;
            return SeatDo::Hold;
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
