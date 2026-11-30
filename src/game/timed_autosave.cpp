// FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat), based on New Vegas Co-op by Zyrcxies
// (https://github.com/Zyrcxies/NewVegasCoop). Licence: see LICENSE (same licence as New Vegas Co-op).

#include "nvse/PluginAPI.h"
#include "game/timed_autosave.h"

#include "config.h"
#include "coop/clock.h"
#include "coop/coop.h"
#include "coop/saves.h"
#include "game/game.h"
#include "log.h"
#include "plugin.h"

#include <windows.h>

namespace game
{
    namespace
    {
        constexpr uint32_t kReportWaitMs = 10000;  // the game reports a save in the same frame; this is plenty
    }

    const char* TimedAutosave::Blocker() const
    {
        if (!g_worldLoaded || g_loadingSave)
            return "no world loaded";
        if (InLoadingScreen())
            return "loading screen";
        TESObjectREFR* player = Player();
        if (!player)
            return "no player";
        if (g_coop.InGame() && g_coop.Frozen())
            return "waiting for a player to load";
        if (InMenuMode())
            return "a menu is open";
        if (g_sleepWait.Busy())
            return "sleeping or waiting";
        if (InDialogue())
            return "in dialogue";
        if (VatsMode() != 0)
            return "in VATS";
        if (g_cutscene)
            return "a scene has the controls";
        if (IsDead(player) || g_gameOver)
            return "the player is dead";
        if (g_downed)
            return "the player is down";
        if (InCombat(player))
            return "in combat";
        if (g_coop.InGame())
            for (const auto& [id, remote] : g_coop.Remotes())
                if (remote.Downed())
                    return "a friend is down";
        if (!g_pendingLinkedSave.empty() || !g_checkingSave.empty())
            return "a linked save is pending";
        return nullptr;
    }

    void TimedAutosave::PickFirstSlot()
    {
        m_slotPicked = true;
        int newest = 0;
        uint64_t newestAt = 0;
        WIN32_FIND_DATAA found;
        HANDLE h = FindFirstFileA((SavesFolder() + std::string(coop::kTimedAutosavePrefix) + "*.fos").c_str(), &found);
        if (h != INVALID_HANDLE_VALUE)
        {
            do
            {
                int slot = coop::TimedAutosaveSlot(found.cFileName);
                uint64_t at = (uint64_t(found.ftLastWriteTime.dwHighDateTime) << 32) | found.ftLastWriteTime.dwLowDateTime;
                if (slot && at >= newestAt)
                {
                    newest = slot;
                    newestAt = at;
                }
            } while (FindNextFileA(h, &found));
            FindClose(h);
        }
        m_timer.StartAfter(newest);
        if (newest)
            LOG_INFO("Autosave: the newest timed autosave is \"%s\"; going on after it",
                coop::TimedAutosaveName(newest).c_str());
    }

    void TimedAutosave::Update(uint32_t now)
    {
        if (g_config.autosaveMinutes != m_minutes || g_config.autosaveSlots != m_slots)
        {
            bool first = m_minutes < 0;
            m_minutes = g_config.autosaveMinutes;
            m_slots = g_config.autosaveSlots;
            m_timer.Configure(m_minutes, m_slots, now);
            if (m_timer.Minutes() > 0)
                LOG_INFO("Autosave: %s every %d min into %d slot(s) (iAutosaveMinutes, iAutosaveSlots)",
                    first ? "timed autosave" : "changed: saving", m_timer.Minutes(), m_timer.Slots());
            else
                LOG_INFO("Autosave: timed autosave %s (iAutosaveMinutes=0)", first ? "off" : "turned off");
        }
        if (!m_asked.empty() && now - m_askedAt >= kReportWaitMs)
        {
            LOG_INFO("Autosave: the game didn't report saving \"%s\" (it may have refused); trying again in %d min",
                m_asked.c_str(), m_timer.Minutes());
            m_asked.clear();
        }
        // Never on a guest (also not while joining): guests get their linked copy of the host's saves
        if (g_coop.GetRole() == coop::Role::Friend || !m_timer.Due(now))
            return;
        if (const char* why = Blocker())
        {
            if (why != m_lastBlocker)
                LOG_DEBUG("Autosave: due, but not now (%s); looking again every 3 s", why);
            m_lastBlocker = why;
            if (m_timer.Postpone(now))
                LOG_INFO("Autosave: postponed for over 5 minutes (last: %s); still trying every 3 s", why);
            return;
        }
        m_lastBlocker = nullptr;
        if (!m_slotPicked)
            PickFirstSlot();
        std::string name = coop::TimedAutosaveName(m_timer.TakeSlot());
        m_timer.Requested(now);
        if (coop::SaveNameOf(name) != name)
        {
            LOG_WARN("Autosave: \"%s\" isn't a save name the game takes; not saving", name.c_str());
            return;
        }
        LOG_INFO("Autosave: saving \"%s\" (every %d min)", name.c_str(), m_timer.Minutes());
        m_asked = name;
        m_askedAt = now;
        Notify("Autosaving...");
        g_talkHold.BeforeSave(now);  // the save keeps the NPC a friend talks with free
        RunConsoleLine(("save \"" + name + "\"").c_str());
    }

    void TimedAutosave::Saved(const std::string& name, uint32_t now)
    {
        m_timer.Saved(now);
        m_lastBlocker = nullptr;
        if (!m_asked.empty() && name == m_asked)
        {
            LOG_INFO("Autosave: saved \"%s\"", name.c_str());
            m_asked.clear();
        }
    }

    void TimedAutosave::Loaded(uint32_t now)
    {
        m_timer.Loaded(now);
        m_lastBlocker = nullptr;
        m_asked.clear();
    }
}
