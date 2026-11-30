// FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat), based on New Vegas Co-op by Zyrcxies
// (https://github.com/Zyrcxies/NewVegasCoop). Licence: see LICENSE (same licence as New Vegas Co-op).

#pragma once

#include "coop/coop.h"
#include "coop/talk_hold.h"

#include <cstdint>
#include <string>

namespace game
{
    // Holding a friend's talk partner (docs/behaviour.md, bHoldTalkPartner), host only: while a guest talks with an
    // NPC, the host restrains it (SetRestrained: no AI routine), so its schedule doesn't walk it away on both PCs
    // while the guest's dialogue is open. One NPC at a time (one player talks at a time). Let go when the talk ends
    // or moves on, the friend leaves, co-op stops, the NPC is unloaded, dies or fights, after 5 minutes, while the
    // pause or sleep/wait menu is open and right before a save we start, and when a save loads or on the main menu.
    // A save the game makes on its own while we hold (quicksave, autosave) keeps the NPC restrained; such saves are
    // listed in NVCoop-held.txt (coop::HeldInSaves), and when one loads, also after a restart, the NPC is let go
    // the first time it is loaded within 10 minutes of play.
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
        // The file listing saves that hold an NPC restrained (next to the player's NVCoop.ini)
        void SetFile(const std::string& path) { m_file = path; }

    private:
        void FreeAfterLoad(uint32_t now);
        coop::HeldInSaves ReadFile() const;
        void WriteFile(const coop::HeldInSaves& list) const;

        uint32_t m_held = 0, m_heldAt = 0;  // the NPC we hold (host ref id), 0: none
        std::string m_heldName, m_friendName;
        uint32_t m_leftAlone = 0;   // the friend's partner we don't touch in this conversation
        // NPCs we let go but which stayed restrained, or asked to hold and which weren't restrained at once (let go
        // while loaded); they stay restrained in a save the game makes meanwhile
        coop::TalkHoldToFree m_toFree;
        void AddToFree(uint32_t ref, const char* name);
        uint32_t m_pausedUntil = 0, m_nextLook = 0;
        std::string m_file;
        // After a listed save loaded: its NPCs (ref ids now), let go once loaded (looked at every few seconds)
        uint32_t m_afterLoad[coop::kHeldInSavesMost] = {};
        std::string m_loadedSave;
        uint32_t m_nextAfterLoad = 0;
        uint32_t m_afterLoadPlayed = 0, m_afterLoadLastLook = 0;  // ms of play since it loaded, counted at each look
        bool m_afterLoadLooked = false;
    };
}
