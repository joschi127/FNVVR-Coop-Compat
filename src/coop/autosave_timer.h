// FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat), based on New Vegas Co-op by Zyrcxies
// (https://github.com/Zyrcxies/NewVegasCoop). Licence: see LICENSE (same licence as New Vegas Co-op).

#pragma once

#include "coop/clock.h"

#include <cstdint>
#include <string>
#include <string_view>

namespace coop
{
    // Timed autosave (docs/behaviour.md): when the next save is due and which slot it goes into. No game code here.
    constexpr int kMaxAutosaveMinutes = 60;
    constexpr int kMaxAutosaveSlots = 10;
    constexpr std::string_view kTimedAutosavePrefix = "Autosave timed ";

    inline std::string TimedAutosaveName(int slot) { return std::string(kTimedAutosavePrefix) + std::to_string(slot); }

    // The slot of a save named "Autosave timed N" (N 1 to kMaxAutosaveSlots), 0 for any other name
    inline int TimedAutosaveSlot(std::string_view save)
    {
        if (save.size() > 4 && (save.substr(save.size() - 4) == ".fos" || save.substr(save.size() - 4) == ".FOS"))
            save.remove_suffix(4);
        if (save.size() <= kTimedAutosavePrefix.size() || save.size() > kTimedAutosavePrefix.size() + 2 ||
            save.compare(0, kTimedAutosavePrefix.size(), kTimedAutosavePrefix) != 0)
            return 0;
        int slot = 0;
        for (char c : save.substr(kTimedAutosavePrefix.size()))
        {
            if (c < '0' || c > '9')
                return 0;
            slot = slot * 10 + (c - '0');
        }
        return slot >= 1 && slot <= kMaxAutosaveSlots ? slot : 0;
    }

    class AutosaveTimer
    {
    public:
        static constexpr uint32_t kAfterLoadMs = 60000;     // at least this long after a load or a new game
        static constexpr uint32_t kRetryMs = 3000;          // look again this soon when it can't save now
        static constexpr uint32_t kLongPostponeMs = 300000; // postponed this long in a row: worth one log line

        // minutes 0: off. Turning it on starts the wait from now.
        void Configure(int minutes, int slots, uint32_t now)
        {
            minutes = minutes < 0 ? 0 : minutes > kMaxAutosaveMinutes ? kMaxAutosaveMinutes : minutes;
            slots = slots < 1 ? 1 : slots > kMaxAutosaveSlots ? kMaxAutosaveSlots : slots;
            if (m_minutes == 0 && minutes > 0 && m_started)
                m_since = now;
            m_minutes = minutes;
            m_slots = slots;
            if (m_nextSlot > m_slots)
                m_nextSlot = 1;
        }
        int Minutes() const { return m_minutes; }
        int Slots() const { return m_slots; }

        // The game saved (any save: manual, quick, door, ours): the wait starts again
        void Saved(uint32_t now) { Restart(now, 0); }
        // A save loaded or a new game started: the wait starts again, and lasts at least kAfterLoadMs
        void Loaded(uint32_t now) { Restart(now, kAfterLoadMs); }
        // We asked the game to save: the wait starts again even if the game doesn't report it
        void Requested(uint32_t now) { Restart(now, 0); }

        bool Due(uint32_t now) const
        {
            return m_started && m_minutes > 0 && IsDue(now, m_since + static_cast<uint32_t>(m_minutes) * 60000u) &&
                   IsDue(now, m_notBefore) && IsDue(now, m_nextTry);
        }

        // It is due but can't save now: look again in kRetryMs. True once per streak, when it has been postponed for
        // longer than kLongPostponeMs in a row.
        bool Postpone(uint32_t now)
        {
            if (!m_postponing)
            {
                m_postponing = true;
                m_postponedSince = now;
                m_toldLong = false;
            }
            m_nextTry = now + kRetryMs;
            if (!m_toldLong && now - m_postponedSince >= kLongPostponeMs)
            {
                m_toldLong = true;
                return true;
            }
            return false;
        }
        bool Postponing() const { return m_postponing; }

        // The first slot used is the one after newest (the slot of the newest timed autosave there is, 0: none)
        void StartAfter(int newest) { m_nextSlot = newest >= 1 && newest <= m_slots ? newest % m_slots + 1 : 1; }
        int TakeSlot()
        {
            if (m_nextSlot < 1 || m_nextSlot > m_slots)
                m_nextSlot = 1;
            int slot = m_nextSlot;
            m_nextSlot = slot % m_slots + 1;
            return slot;
        }

    private:
        void Restart(uint32_t now, uint32_t atLeast)
        {
            m_started = true;
            m_since = now;
            m_notBefore = atLeast ? now + atLeast : 0;
            m_nextTry = 0;
            m_postponing = false;
        }

        int m_minutes = 0, m_slots = 1, m_nextSlot = 1;
        bool m_started = false, m_postponing = false, m_toldLong = false;
        uint32_t m_since = 0, m_notBefore = 0, m_nextTry = 0, m_postponedSince = 0;
    };
}
