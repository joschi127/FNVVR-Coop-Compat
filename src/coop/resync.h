// New Vegas Co-op by Zyrcxies (https://github.com/Zyrcxies/NewVegasCoop). Reusing this code? See LICENSE: credit and the same license are required.
// FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat): new file. A guest's game set right to the host's
// ("host wins", docs/behaviour.md "Enemies on one PC only"): a copy for a host's NPC whose own reference isn't loaded
// on the guest, the guest's own enemies the host's game doesn't have where it runs them, the health of copies, and
// the guest's explosion damage that the game's hit event didn't report.

#pragma once

#include "coop/talk_hold.h"

#include <cstdint>
#include <string>
#include <vector>

namespace coop
{
    // How long a living host's NPC near us may lack its reference here before we make a copy of it, ms. Cells that
    // load as we walk bring the real one in first; this waits out a load.
    constexpr uint32_t kMissingCopyAfterMs = 2000;
    // How long one of our own enemies must be eligible (near us, inside the host's loaded area, the host's list of
    // NPCs of this place fresh, the host settled here) without the host sharing it before it is switched off here,
    // ms (the host shares its NPCs every 100 ms; a little slack for lag and for the host's game to share what it
    // just loaded).
    constexpr uint32_t kStrayHideAfterMs = 3000;
    // The host's player must have been in our place this long before anything is hidden, ms (after it arrives its
    // game loads the cells and starts sharing their actors).
    constexpr uint32_t kHostSettledMs = 3000;
    // The host's NPC list must have arrived this recently, ms (otherwise nothing is hidden: the host is loading or
    // the link stalls).
    constexpr uint32_t kHostListFreshMs = 2000;
    // Our copy's health may differ from the host's this long before it is set to the host's, ms: in-flight hits
    // need ~2 pings and the host's next NPC list.
    constexpr uint32_t kHealthMatchAfterMs = 3000;

    // A living NPC the host shares near us whose own reference isn't in our game (its cell isn't loaded here: it
    // walked elsewhere in our game, or our save has it elsewhere).
    struct MissingLook
    {
        bool hostAlive = true;
        bool samePlace = true;      // the host's NPC is in our place (same interior / same world)
        float distance = 0;         // from us to the host's NPC
        float range = 0;            // ResyncRange; 0 = off
        uint32_t missingForMs = 0;  // how long we haven't had it
        bool canMake = true;        // the host told us what to make it from
        bool roomForCopies = true;  // under the most copies we make
    };

    inline bool ShouldMakeMissing(const MissingLook& l)
    {
        return l.range > 0 && l.hostAlive && l.samePlace && l.distance <= l.range &&
            l.missingForMs >= kMissingCopyAfterMs && l.canMake && l.roomForCopies;
    }

    // One of our own actors near us that the host doesn't share (it is held still today, coop/holds.h).
    struct StrayLook
    {
        bool held = false;            // ShouldHold: unshared, enabled, alive, loaded, in our place, not a player or copy
        bool hostile = false;         // it would attack us
        bool teammate = false;        // our companion
        bool persistent = false;      // a named or quest actor (persistent reference): never hidden
        bool hostListFresh = false;   // the host's NPC list arrived lately
        bool hostListFull = false;    // the host shares as many as fit: it may simply not have room for it
        bool hostSamePlace = false;   // the host's player is in our place
        float toHost = 0;             // from the actor to the host's player
        float hostReach = 0;          // the host's loaded area around its player
        float toUs = 0;               // from the actor to us
        float range = 0;              // ResyncRange; 0 = off
        uint32_t eligibleForMs = 0;   // how long all the conditions about the host held for it (EligibleSince)
    };

    // When a condition began to hold without a break: since while it holds (now when it starts), 0 when it doesn't
    inline uint32_t EligibleSince(uint32_t since, bool holds, uint32_t now)
    {
        if (!holds)
            return 0;
        return since ? since : (now ? now : 1);
    }

    // Only where the host's game runs actors too (inside its loaded area): there the host not having it means it
    // isn't there in the host's game (dead, gone). Ahead of the host, in cells it hasn't loaded, our own enemies stay.
    inline bool ShouldHideStray(const StrayLook& s)
    {
        return s.range > 0 && s.held && s.hostile && !s.teammate && !s.persistent && s.hostListFresh &&
            !s.hostListFull && s.hostSamePlace && s.toHost <= s.hostReach && s.toUs <= s.range &&
            s.eligibleForMs >= kStrayHideAfterMs;
    }

    // Our enemies a save of ours keeps switched off (NVCoop-hidden.txt next to the player's NVCoop.ini). The game
    // writes its data before xNVSE tells plugins about a save, so ones switched on at that message still go into
    // the save switched off (emulator, run c119). So the save's name, the ref's id within its plugin and the
    // plugin's file name ("*" for a ref the game made while playing, id FF......) are kept, one line each, in
    // the format of NVCoop-held.txt; when that save loads, they are switched on as soon as each is loaded, during
    // kHiddenAfterLoadMs. Lines of a save go when it is saved again (then listed anew), the oldest when the list is
    // full.
    constexpr size_t kHiddenInSavesMost = 128;
    constexpr uint32_t kHiddenAfterLoadMs = 10 * 60 * 1000;
    constexpr const char* kMadeWhilePlayingPlugin = "*";

    struct HiddenInSaves
    {
        std::vector<HeldInSave> lines;

        bool Add(const HeldInSave& h)
        {
            if (h.save.empty() || h.plugin.empty() || !(h.low & 0x00FFFFFF))
                return false;
            for (const HeldInSave& l : lines)
                if (SameSave(l.save, h.save) && l.low == h.low && l.plugin == h.plugin)
                    return false;
            if (lines.size() >= kHiddenInSavesMost)
                lines.erase(lines.begin());
            lines.push_back(h);
            return true;
        }
        // true when lines went
        bool DropSave(const std::string& save)
        {
            size_t before = lines.size();
            for (size_t i = lines.size(); i-- > 0;)
                if (SameSave(lines[i].save, save))
                    lines.erase(lines.begin() + static_cast<std::ptrdiff_t>(i));
            return lines.size() != before;
        }
        std::vector<HeldInSave> Of(const std::string& save) const
        {
            std::vector<HeldInSave> out;
            for (const HeldInSave& l : lines)
                if (SameSave(l.save, save))
                    out.push_back(l);
            return out;
        }
    };

    // The line for a ref in this load order (mods: the loaded plugins' file names by index); false when it belongs
    // to no loaded plugin
    inline bool HiddenLineOf(const std::string& save, uint32_t ref, const std::vector<std::string>& mods,
        HeldInSave& out)
    {
        uint32_t index = ref >> 24;
        if (index == 0xFF)
            out.plugin = kMadeWhilePlayingPlugin;
        else if (index < mods.size())
            out.plugin = mods[index];
        else
            return false;
        out.save = save;
        out.low = ref & 0x00FFFFFF;
        return out.low != 0;
    }

    // The ref of a line in this load order; 0 when its plugin isn't loaded now
    inline uint32_t HiddenRefOf(const HeldInSave& h, const std::vector<std::string>& mods)
    {
        if (h.plugin == kMadeWhilePlayingPlugin)
            return 0xFF000000u | (h.low & 0x00FFFFFF);
        for (size_t i = 0; i < mods.size() && i < 0xFF; ++i)
            if (_stricmp(mods[i].c_str(), h.plugin.c_str()) == 0)
                return (static_cast<uint32_t>(i) << 24) | (h.low & 0x00FFFFFF);
        return 0;
    }

    // Our copy's health, far from the host's for a while although the host's didn't change: set it to the host's.
    // allowed: the same tolerance as the desync check (a quarter of max health, at least 10).
    inline float HealthTolerance(float hostMax) { return hostMax * 0.25f > 10 ? hostMax * 0.25f : 10; }

    class HealthMatch
    {
    public:
        // Returns true when ours should be set to the host's now.
        bool Look(float ours, float host, float hostMax, uint32_t now, uint32_t holdMs)
        {
            bool off = hostMax > 0 && (ours - host > HealthTolerance(hostMax) || host - ours > HealthTolerance(hostMax));
            if (!off || holdMs == 0)
            {
                m_since = 0;
                m_on = false;
                return false;
            }
            if (!m_on)
            {
                m_on = true;
                m_since = now;
                return false;
            }
            if (now - m_since < holdMs)
                return false;
            m_on = false;
            return true;
        }
        void Reset() { m_on = false; m_since = 0; }

    private:
        bool m_on = false;
        uint32_t m_since = 0;
    };

    // How long after our own explosion a health loss of a copy near it counts as ours, ms, and how near, units.
    constexpr uint32_t kOwnExplosionMs = 1500;
    constexpr float kOwnExplosionReach = 1000;
    // Losses and reports are settled this long after the first loss, ms (the hit event's report comes a frame later).
    constexpr uint32_t kDamageSettleMs = 500;

    // Health our copy lost near our own explosion, less what the game's hit event reported for it: the rest is
    // our explosion's damage that the host never heard about (the event is missing or comes after the damage).
    class ExplosionDamage
    {
    public:
        // Our copy lost this much health in a frame (not by our own health matching).
        void Lost(float amount, uint32_t now, bool nearOurExplosion)
        {
            if (!(amount > 0) || !nearOurExplosion)
                return;
            if (!m_open)
            {
                m_open = true;
                m_since = now;
                m_lost = 0;
                m_reported = 0;
            }
            m_lost += amount;
        }
        // The hit event reported this much damage on our copy (sent to the host already).
        void Reported(float amount, uint32_t now)
        {
            if (!(amount > 0))
                return;
            if (!m_open)
            {
                // a report before any loss we saw: keep it for the loss that follows in this window
                m_open = true;
                m_since = now;
                m_lost = 0;
                m_reported = 0;
            }
            m_reported += amount;
        }
        // Damage to send now (0 = nothing), once the window has settled.
        float Settle(uint32_t now)
        {
            if (!m_open || now - m_since < kDamageSettleMs)
                return 0;
            m_open = false;
            float rest = m_lost - m_reported;
            return rest >= 1 ? rest : 0;
        }
        bool Open() const { return m_open; }

    private:
        bool m_open = false;
        uint32_t m_since = 0;
        float m_lost = 0, m_reported = 0;
    };
}
