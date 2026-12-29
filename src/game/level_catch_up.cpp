// FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat), based on New Vegas Co-op by Zyrcxies
// (https://github.com/Zyrcxies/NewVegasCoop). Licence: see LICENSE (same licence as New Vegas Co-op).

#include "nvse/PluginAPI.h"
#include "game/level_catch_up.h"

#include "coop/clock.h"
#include "coop/coop.h"
#include "game/game.h"
#include "game/progress.h"
#include "log.h"
#include "plugin.h"

#include <string>

namespace game
{
    namespace
    {
        constexpr uint32_t kLookMs = 500;
    }

    const char* LevelCatchUp::Blocker() const
    {
        TESObjectREFR* player = Player();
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
        for (const auto& [id, remote] : g_coop.Remotes())
            if (remote.Downed())
                return "a friend is down";
        if (InDocMitchellsHouse() && PlayerLevel() <= 1)
            return "a new game's character isn't finished";
        return nullptr;
    }

    void LevelCatchUp::Update(Progress& progress, uint32_t now, bool on)
    {
        bool ready = g_coop.InGame() && g_worldLoaded && !g_loadingSave && Player() && !InLoadingScreen() &&
            !g_coop.Frozen();
        if (!ready)
        {
            m_steps.Ready(false, now);
            g_coop.SetMyLevel(0);
            if (!g_coop.InGame())
                m_told = 0;  // not at every door and load wait: the message would come again
            m_toldStuck = false;
            m_lastBlocker = nullptr;
            return;
        }
        m_steps.Ready(true, now);
        if (!coop::IsDue(now, m_nextLook))
            return;
        m_nextLook = now + kLookMs;
        int level = PlayerLevel();
        g_coop.SetMyLevel(level);  // also when it is off here: the others may want to catch up to us
        if (!on)
            return;

        int target = 0;
        uint8_t who = 0;
        for (const auto& [id, remote] : g_coop.Remotes())
            if (remote.level > target && m_steps.Counts(remote.levelAt))
            {
                target = remote.level;
                who = id;
            }
        const char* why = target > level ? Blocker() : nullptr;
        if (why && why != m_lastBlocker)
            LOG_DEBUG("Level: behind %s (level %d, ours %d), but not now (%s)", g_coop.NameOf(who).c_str(), target,
                level, why);
        m_lastBlocker = why;
        int32_t xp = PlayerXp(), next = target > level ? XpForNextLevel() : 0;
        int32_t give = m_steps.Step(now, !why, level, xp, next, target);
        if (m_steps.Stuck())
        {
            if (!m_toldStuck)
                LOG_WARN("Level: can't catch up to level %d: still level %d with %d XP (the next level at %d); no more "
                    "XP at this level", target, level, xp, next);
            m_toldStuck = true;
            return;
        }
        m_toldStuck = false;
        if (give <= 0)
        {
            if (m_told && target && level >= target)
            {
                LOG_INFO("Level: caught up, level %d", level);
                m_told = 0;
            }
            return;
        }
        if (m_told != target)
            Notify(("Co-op: catching up to " + g_coop.NameOf(who) + "'s level " + std::to_string(target)).c_str(), 6);
        m_told = target;
        LOG_INFO("Level: %d XP more for level %d (ours %d at level %d; %s has level %d)", give, level + 1, xp, level,
            g_coop.NameOf(who).c_str(), target);
        progress.Expect(give, 0);  // ours alone: not shared with the others
        GiveXp(give);
    }
}
