// FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat), based on New Vegas Co-op by Zyrcxies
// (https://github.com/Zyrcxies/NewVegasCoop). Licence: see LICENSE (same licence as New Vegas Co-op).

#pragma once

#include "coop/autosave_timer.h"

#include <cstdint>
#include <string>

namespace game
{
    // Timed autosave (docs/behaviour.md): the host, or a player without co-op, saves every iAutosaveMinutes into
    // "Autosave timed N" (N going round 1 to iAutosaveSlots) when nothing is going on. Never on a guest: guests get
    // their linked copy when the host saves.
    class TimedAutosave
    {
    public:
        void Update(uint32_t now);
        // The game reported a save (name without .fos)
        void Saved(const std::string& name, uint32_t now);
        // A save loaded or a new game started
        void Loaded(uint32_t now);

    private:
        const char* Blocker() const;
        void PickFirstSlot();

        coop::AutosaveTimer m_timer;
        int m_minutes = -1, m_slots = -1;
        bool m_slotPicked = false;
        std::string m_asked;  // the save we asked for and the game hasn't reported yet
        uint32_t m_askedAt = 0;
        const char* m_lastBlocker = nullptr;
    };
}
