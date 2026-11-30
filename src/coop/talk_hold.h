// FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat), based on New Vegas Co-op by Zyrcxies
// (https://github.com/Zyrcxies/NewVegasCoop). Licence: see LICENSE (same licence as New Vegas Co-op).

#pragma once

#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <string>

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

    // NPCs we let go of (or asked to hold) that may still be or yet become restrained by us: looked at again while
    // loaded, and let go. A few at most; a new one pushes out the oldest. One that isn't restrained is dropped only
    // after kTalkHoldLateMs, since SetRestrained may take effect a little later.
    constexpr int kTalkHoldToFreeMost = 4;
    constexpr uint32_t kTalkHoldLateMs = 2000;

    struct TalkHoldToFree
    {
        uint32_t refs[kTalkHoldToFreeMost] = {};
        uint32_t since[kTalkHoldToFreeMost] = {};
        int count = 0;

        // Adds ref (again: its time starts anew); returns the ref pushed out to make room, 0: none
        uint32_t Add(uint32_t ref, uint32_t now)
        {
            if (!ref)
                return 0;
            Remove(ref);
            uint32_t pushedOut = 0;
            if (count == kTalkHoldToFreeMost)
            {
                pushedOut = refs[0];
                RemoveAt(0);
            }
            refs[count] = ref;
            since[count] = now;
            ++count;
            return pushedOut;
        }
        bool Remove(uint32_t ref)
        {
            for (int i = 0; i < count; ++i)
                if (refs[i] == ref)
                {
                    RemoveAt(i);
                    return true;
                }
            return false;
        }
        void RemoveAt(int i)
        {
            for (; i + 1 < count; ++i)
            {
                refs[i] = refs[i + 1];
                since[i] = since[i + 1];
            }
            --count;
            refs[count] = 0;
            since[count] = 0;
        }
        void Clear() { *this = {}; }
        // Whether the i-th, found not restrained, is dropped now
        bool DropUnrestrained(int i, uint32_t now) const { return now - since[i] >= kTalkHoldLateMs; }
    };

    // NPCs a save holds restrained (NVCoop-held.txt next to the player's NVCoop.ini): when the game saves while we
    // hold an NPC, the save keeps it restrained, so the save's name, the ref's id within its plugin and the plugin's
    // file name are kept (one line each, tab separated, at most kHeldInSavesMost lines); when that save loads, the
    // NPC is let go again, also after the game was restarted. A line goes when its save is saved again without a hold,
    // or as the oldest when a new one doesn't fit.
    constexpr int kHeldInSavesMost = 4;

    struct HeldInSave
    {
        std::string save;
        uint32_t low = 0;      // the ref id without its plugin's load order index (low 24 bits)
        std::string plugin;    // the plugin's file name
    };

    inline std::string FormatHeldLine(const HeldInSave& h)
    {
        char id[16];
        std::snprintf(id, sizeof(id), "%06X", static_cast<unsigned>(h.low & 0x00FFFFFF));
        return h.save + "\t" + id + "\t" + h.plugin;
    }

    // false for a malformed line (it is dropped)
    inline bool ParseHeldLine(std::string line, HeldInSave& out)
    {
        while (!line.empty() && (line.back() == '\n' || line.back() == '\r'))
            line.pop_back();
        size_t a = line.find('\t');
        size_t b = a == std::string::npos ? a : line.find('\t', a + 1);
        if (a == std::string::npos || b == std::string::npos || a == 0 || b == a + 1 || b + 1 >= line.size() ||
            line.find('\t', b + 1) != std::string::npos || b - a - 1 > 6)
            return false;
        std::string hex = line.substr(a + 1, b - a - 1);
        char* end = nullptr;
        unsigned long low = std::strtoul(hex.c_str(), &end, 16);
        if (!end || *end || !low)
            return false;
        out.save = line.substr(0, a);
        out.low = static_cast<uint32_t>(low);
        out.plugin = line.substr(b + 1);
        return true;
    }

    // After a listed save loaded, its NPCs are let go the first time each is loaded, but looked for only during
    // kHeldAfterLoadMostMs of play: much later a quest may have restrained the NPC for its own reasons. Play time is
    // the time between looks, at most twice the look interval each (time without a world barely counts).
    constexpr uint32_t kHeldAfterLoadMostMs = 10 * 60 * 1000;

    inline uint32_t HeldAfterLoadPlayed(uint32_t played, uint32_t lastLook, uint32_t now, uint32_t lookEveryMs)
    {
        uint32_t step = now - lastLook;
        if (step > 2 * lookEveryMs)
            step = 2 * lookEveryMs;
        return played + step;
    }

    // Save names are file names: compared without case
    inline bool SameSave(const std::string& a, const std::string& b) { return _stricmp(a.c_str(), b.c_str()) == 0; }

    // The kept lines, at most kHeldInSavesMost, oldest first
    struct HeldInSaves
    {
        HeldInSave entries[kHeldInSavesMost];
        int count = 0;

        bool Add(const HeldInSave& h)
        {
            if (h.save.empty() || h.plugin.empty() || !h.low)
                return false;
            if (count == kHeldInSavesMost)  // the oldest goes
            {
                for (int i = 0; i + 1 < count; ++i)
                    entries[i] = entries[i + 1];
                --count;
            }
            entries[count++] = h;
            return true;
        }
        // Drops every line of this save (names compared without case, as Windows compares file names); true if one
        // was dropped
        bool DropSave(const std::string& save)
        {
            int kept = 0;
            for (int i = 0; i < count; ++i)
                if (!SameSave(entries[i].save, save))
                    entries[kept++] = entries[i];
            bool dropped = kept != count;
            for (int i = kept; i < count; ++i)
                entries[i] = {};
            count = kept;
            return dropped;
        }
    };
}
