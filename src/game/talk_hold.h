// FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat), based on New Vegas Co-op by Zyrcxies
// (https://github.com/Zyrcxies/NewVegasCoop). Licence: see LICENSE (same licence as New Vegas Co-op).

#pragma once

#include "coop/coop.h"

#include <cstdint>
#include <string>

namespace game
{
    // Holding a friend's talk partner (docs/behaviour.md, bHoldTalkPartner), host only: while a guest talks with an
    // NPC, the host restrains it (SetRestrained: no AI routine), so its schedule doesn't walk it away on both PCs
    // while the guest's dialogue is open. One NPC at a time (one player talks at a time). Let go when the talk ends
    // or moves on, the friend leaves, co-op stops, the NPC is unloaded, dies or fights, after 5 minutes, while the
    // pause or sleep/wait menu is open and right before a save we start, and when a save loads or on the main menu.
    // A save the game makes on its own while we hold (quicksave, autosave) keeps the NPC restrained; if that save
    // loads in this session, the NPC is let go again.
    class TalkHold
    {
    public:
        // worldReady: the world is loaded and no save is loading
        void Update(coop::Coop& coop, uint32_t now, bool on, bool worldReady);
        // Lets go of the NPC we hold now
        void Release(const char* why);
        // Right before a save we start: let go, and don't hold again for a few seconds
        void BeforeSave(uint32_t now);
        // The game saved (name without .fos) / a save loaded (name without .fos)
        void Saved(const std::string& save);
        void Loaded(const std::string& save);

    private:
        void FreeSavedHolds();

        uint32_t m_held = 0, m_heldAt = 0;  // the NPC we hold (host ref id), 0: none
        std::string m_heldName, m_friendName;
        uint32_t m_leftAlone = 0;   // the friend's partner we don't touch in this conversation
        uint32_t m_toFree = 0;      // an NPC we let go but which stayed restrained (tried again while loaded)
        uint32_t m_pausedUntil = 0, m_nextLook = 0;
        struct SavedHold
        {
            std::string save;     // a save the game made while we held ref
            uint32_t ref = 0;
            bool check = false;   // that save just loaded: let ref go once the world is there
        };
        static constexpr int kSavedHolds = 4;
        SavedHold m_savedHolds[kSavedHolds];
    };
}
