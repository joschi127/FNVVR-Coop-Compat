// New Vegas Co-op by Zyrcxies (https://github.com/Zyrcxies/NewVegasCoop). Reusing this code? See LICENSE: credit and the same license are required.
// Modified in FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat): ShouldSwapRerolled.

#pragma once

#include <cstdint>

namespace coop
{
    enum class RollMatch { Unknown, Same, Different };

    inline RollMatch CompareRolls(uint32_t hostRoll, uint32_t ourRoll)
    {
        if (!hostRoll || !ourRoll)
            return RollMatch::Unknown;
        return hostRoll == ourRoll ? RollMatch::Same : RollMatch::Different;
    }

    // FNVVR-Coop-Compat: whether a guest switches its own reference off for a copy of the host's roll when the two
    // rolled differently. Creatures and anonymous spawners (an NPC with no name of its own that takes its base data,
    // factions, AI packages and script from its levelled list) do. A placed NPC with its own name, factions, packages
    // or script that uses its list only for its looks (the Gomorrah cashier) keeps its own roll: the copy, made from
    // the bare roll, lost its name, its factions and its dialogue. Idea from Mojave Together 5.1.1 (Alatvian).
    // Template flags (TESActorBaseData::templateFlags): 0x04 factions, 0x20 AI packages, 0x80 base data, 0x200 script.
    constexpr uint16_t kAnonymousSpawnerTemplate = 0x0004 | 0x0020 | 0x0080 | 0x0200;
    inline bool ShouldSwapRerolled(bool npc, uint16_t templateFlags, bool ownName)
    {
        return !npc || ((templateFlags & kAnonymousSpawnerTemplate) == kAnonymousSpawnerTemplate && !ownName);
    }

    struct CopyRecipe
    {
        uint32_t from = 0;
        uint32_t withRoll = 0;
    };
    inline CopyRecipe MakeCopyFrom(uint32_t base, uint32_t hostRoll, bool baseTakesFromList)
    {
        if (!hostRoll)
            return {base, 0};
        if (base && baseTakesFromList)
            return {base, hostRoll};
        return {hostRoll, 0};
    }
}
