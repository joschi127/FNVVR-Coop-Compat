// FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat), based on New Vegas Co-op by Zyrcxies
// (https://github.com/Zyrcxies/NewVegasCoop). Licence: see LICENSE (same licence as New Vegas Co-op).

#pragma once

#include <cstdint>

namespace coop
{
    // Holding a friend's talk partner (docs/behaviour.md, bHoldTalkPartner): the host's game runs every NPC, so when
    // a guest talks with one, the host restrains it (no AI routine) until the talk ends; else its schedule walks it
    // away on both PCs while the guest's dialogue is still open. These are the pure decisions; the game side is
    // game::TalkHold.
    constexpr uint32_t kTalkHoldMostMs = 5 * 60 * 1000;  // safety: let go after this long in any case
    constexpr int kLifeStateRestrained = 5;

    struct TalkHoldFacts
    {
        const char* off = nullptr;  // why holding is off now (setting off, co-op stopped, no world), nullptr: on
        uint32_t partner = 0;       // the NPC a friend (not us) talks with, 0: no friend talks
        bool savePoint = false;     // the host may save now (pause or sleep/wait menu, a save we start)
        uint32_t held = 0;          // the NPC we hold, 0: none
        bool heldLoaded = false, heldAlive = false, heldInCombat = false, heldRestrained = false;
        uint32_t heldFor = 0;       // ms since we started holding it
    };

    struct TalkHoldLetGoStep
    {
        const char* why = nullptr;  // why we let go of the NPC we hold now; nullptr: keep holding (or none held)
        bool leaveAlone = false;    // and don't hold it again in this conversation
    };

    inline TalkHoldLetGoStep TalkHoldLetGo(const TalkHoldFacts& f)
    {
        if (!f.held)
            return {};
        if (f.off)
            return {f.off};
        if (!f.partner)
            return {"the conversation ended"};
        if (f.partner != f.held)
            return {"the friend talks with someone else now"};
        if (!f.heldLoaded)
            return {"no longer loaded"};
        if (!f.heldAlive)
            return {"dead"};
        if (!f.heldRestrained)
            return {"no longer restrained: someone else let go", true};
        if (f.heldInCombat)
            return {"in combat"};
        if (f.savePoint)
            return {"the host may save"};
        if (f.heldFor >= kTalkHoldMostMs)
            return {"held for 5 minutes", true};
        return {};
    }

    // Whether to try holding the friend's partner now. leftAlone: an NPC we don't touch in this conversation (it was
    // restrained by someone else, or we held it for the longest time already)
    inline bool TalkHoldWants(const TalkHoldFacts& f, uint32_t leftAlone)
    {
        return !f.off && f.partner && !f.held && !f.savePoint && f.partner != leftAlone;
    }
}
