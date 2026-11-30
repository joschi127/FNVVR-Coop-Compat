// FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat), based on New Vegas Co-op by Zyrcxies
// (https://github.com/Zyrcxies/NewVegasCoop). Licence: see LICENSE (same licence as New Vegas Co-op).

#include "game/talk_hold.h"

#include "coop/clock.h"
#include "coop/talk_hold.h"
#include "game/game.h"
#include "log.h"

#include <windows.h>

#include <cstdio>
#include <string>
#include <vector>

namespace game
{
    namespace
    {
        constexpr uint32_t kLookEveryMs = 200;
        constexpr uint32_t kAfterSaveMs = 3000;   // no new hold this long after a save we start
        constexpr uint32_t kSleepWaitMenu = 1012, kPauseMenu = 1013;
        constexpr uint32_t kAfterLoadEveryMs = 3000;  // a listed save's NPC not loaded yet: looked at this often

        bool Restrained(const TESObjectREFR* ref) { return LifeState(ref) == coop::kLifeStateRestrained; }

        // Lets ref go if it is still restrained; false if it stayed restrained
        bool Free(TESObjectREFR* ref)
        {
            if (!IsActor(ref) || !Restrained(ref))
                return true;
            SetRestrained(ref, false);
            return !Restrained(ref);
        }
    }

    void TalkHold::Update(coop::Coop& coop, uint32_t now, bool on, bool worldReady)
    {
        if (!m_held && !m_toFree.count && !worldReady)
            return;
        if (worldReady)
            FreeAfterLoad(now);
        if (!coop::IsDue(now, m_nextLook))
            return;
        m_nextLook = now + kLookEveryMs;

        coop::TalkHoldFacts f;
        f.off = !on ? "the setting is off" :
            coop.GetRole() != coop::Role::Host || !coop.InGame() ? "co-op stopped" :
            !worldReady ? "no world" : nullptr;
        const coop::TalkLock& talk = coop.Talk();
        if (!f.off && talk.Busy() && talk.Talker() != coop.MyPlayerId())
            f.partner = talk.Npc();
        if (!f.partner)
            m_leftAlone = 0;
        if (f.partner || m_held)
            f.savePoint = !coop::IsDue(now, m_pausedUntil) || (worldReady && (MenuOpen(kPauseMenu) ||
                MenuOpen(kSleepWaitMenu) || InLoadingScreen()));

        if (worldReady)
            for (int i = 0; i < m_toFree.count;)
            {
                uint32_t id = m_toFree.refs[i];
                TESObjectREFR* ref = LookupRef(id);
                if (id == m_held || !IsActor(ref) || (!Restrained(ref) && m_toFree.DropUnrestrained(i, now)))
                    m_toFree.RemoveAt(i);
                else if (Restrained(ref) && Is3DLoaded(ref) && Free(ref))
                {
                    LOG_INFO("Dialogue: %s (%08X) let go (it stayed or became restrained after we let go)", Name(ref),
                        id);
                    m_toFree.RemoveAt(i);
                }
                else
                    ++i;
            }

        f.held = m_held;
        TESObjectREFR* held = m_held ? LookupRef(m_held) : nullptr;
        if (held && IsActor(held) && worldReady)
        {
            f.heldLoaded = Is3DLoaded(held);
            f.heldAlive = !IsDead(held);
            f.heldRestrained = Restrained(held);
            f.heldInCombat = f.heldLoaded && f.heldAlive && InCombat(held);
            f.heldFor = now - m_heldAt;
        }
        coop::TalkHoldLetGoStep step = coop::TalkHoldLetGo(f);
        if (step.why)
        {
            if (step.leaveAlone)
                m_leftAlone = m_held;
            Release(step.why);
            f.held = 0;
        }

        if (!coop::TalkHoldWants(f, m_leftAlone))
            return;
        TESObjectREFR* npc = LookupRef(f.partner);
        if (!npc || !IsActor(npc) || npc == Player() || !Is3DLoaded(npc) || IsDead(npc) || InCombat(npc))
            return;  // looked at again next time
        if (Restrained(npc))
        {
            m_leftAlone = f.partner;
            LOG_INFO("Dialogue: %s (%08X) is restrained already (not by us); left as it is while %s talks with them",
                Name(npc), f.partner, coop.NameOf(talk.Talker()).c_str());
            return;
        }
        m_toFree.Remove(f.partner);
        SetRestrained(npc, true);
        if (!Restrained(npc))
        {
            m_leftAlone = f.partner;
            LOG_WARN("Dialogue: couldn't hold %s (%08X) while %s talks with them (life state %d); let go if it becomes "
                "restrained later", Name(npc), f.partner, coop.NameOf(talk.Talker()).c_str(), LifeState(npc));
            AddToFree(f.partner, Name(npc));
            return;
        }
        m_held = f.partner;
        m_heldAt = now;
        m_heldName = Name(npc);
        m_friendName = coop.NameOf(talk.Talker());
        LOG_INFO("Dialogue: holding %s (%08X) while %s talks with them", m_heldName.c_str(), m_held,
            m_friendName.c_str());
    }

    void TalkHold::Release(const char* why)
    {
        if (!m_held)
            return;
        uint32_t id = m_held;
        m_held = 0;
        TESObjectREFR* ref = LookupRef(id);
        bool wasRestrained = IsActor(ref) && Restrained(ref);
        if (!Free(ref))
        {
            AddToFree(id, m_heldName.c_str());
            LOG_WARN("Dialogue: %s (%08X) let go (%s), but it stayed restrained; trying again while it is loaded",
                m_heldName.c_str(), id, why);
            return;
        }
        LOG_INFO("Dialogue: %s (%08X) let go (%s)%s", m_heldName.c_str(), id, why,
            wasRestrained ? "" : "; it wasn't restrained any more");
    }

    void TalkHold::AddToFree(uint32_t ref, const char* name)
    {
        if (uint32_t out = m_toFree.Add(ref, GetTickCount()))
            LOG_WARN("Dialogue: no longer looking after %08X to let it go (%s (%08X) is newer); it may stay restrained",
                out, name, ref);
    }

    void TalkHold::BeforeSave(uint32_t now)
    {
        m_pausedUntil = now + kAfterSaveMs;
        if (!m_pausedUntil)
            m_pausedUntil = 1;
        Release("the host saves");
    }

    void TalkHold::Saved(const std::string& save)
    {
        if (save.empty() && (m_held || m_toFree.count))
            LOG_WARN("Dialogue: the game saved while %s is restrained by us, but the save's name isn't known; it stays "
                "restrained in that save and isn't listed in NVCoop-held.txt", m_held ? m_heldName.c_str() :
                "an NPC we let go");
        if (save.empty() || m_file.empty())
            return;
        coop::HeldInSaves list = ReadFile();
        bool changed = list.DropSave(save);
        // the NPC we hold, and those we let go that are still restrained, stay restrained in that save
        uint32_t ids[1 + coop::kTalkHoldToFreeMost] = {};
        int n = 0;
        if (m_held)
            ids[n++] = m_held;
        for (int i = 0; i < m_toFree.count; ++i)
        {
            uint32_t id = m_toFree.refs[i];
            TESObjectREFR* ref = LookupRef(id);
            if (id != m_held && IsActor(ref) && Restrained(ref))
                ids[n++] = id;
        }
        std::vector<std::string> mods = n ? LoadedMods() : std::vector<std::string>();
        for (int i = 0; i < n; ++i)
        {
            uint32_t id = ids[i];
            std::string name = id == m_held ? m_heldName : std::string(Name(LookupRef(id)));
            uint32_t index = id >> 24;
            if (index < mods.size() && list.Add({save, id & 0x00FFFFFF, mods[index]}))
            {
                changed = true;
                LOG_WARN("Dialogue: the game saved \"%s\" while %s (%08X) is restrained by us; it stays restrained in "
                    "that save and is let go when the save loads (NVCoop-held.txt)", save.c_str(), name.c_str(), id);
            }
            else
                LOG_WARN("Dialogue: the game saved \"%s\" while %s (%08X), which belongs to no plugin, is restrained "
                    "by us; it stays restrained in that save", save.c_str(), name.c_str(), id);
        }
        if (changed)
            WriteFile(list);
    }

    void TalkHold::Loaded(const std::string& save)
    {
        m_held = 0;
        m_toFree.Clear();
        m_leftAlone = 0;
        for (uint32_t& ref : m_afterLoad)
            ref = 0;
        m_loadedSave = save;
        m_nextAfterLoad = 0;
        m_afterLoadPlayed = 0;
        m_afterLoadLastLook = 0;
        m_afterLoadLooked = false;
        if (save.empty() || m_file.empty())
            return;
        coop::HeldInSaves list = ReadFile();
        if (!list.count)
            return;
        std::vector<std::string> mods = LoadedMods();
        int n = 0;
        for (int i = 0; i < list.count; ++i)
        {
            const coop::HeldInSave& h = list.entries[i];
            if (!coop::SameSave(h.save, save))
                continue;
            uint32_t index = 0;
            while (index < mods.size() && _stricmp(mods[index].c_str(), h.plugin.c_str()) != 0)
                ++index;
            if (index >= mods.size() || index >= 0xFF)
            {
                LOG_INFO("Dialogue: \"%s\" holds %06X of %s restrained, but that plugin isn't loaded", save.c_str(),
                    h.low, h.plugin.c_str());
                continue;
            }
            m_afterLoad[n++] = (index << 24) | h.low;
        }
    }

    void TalkHold::FreeAfterLoad(uint32_t now)
    {
        if (!coop::IsDue(now, m_nextAfterLoad))
            return;
        m_nextAfterLoad = now + kAfterLoadEveryMs;
        if (!m_nextAfterLoad)
            m_nextAfterLoad = 1;
        bool any = false;
        for (uint32_t id : m_afterLoad)
            any = any || id;
        if (!any)
            return;
        if (m_afterLoadLooked)
            m_afterLoadPlayed = coop::HeldAfterLoadPlayed(m_afterLoadPlayed, m_afterLoadLastLook, now,
                kAfterLoadEveryMs);
        m_afterLoadLooked = true;
        m_afterLoadLastLook = now;
        bool late = m_afterLoadPlayed >= coop::kHeldAfterLoadMostMs;
        for (uint32_t& id : m_afterLoad)
        {
            if (!id)
                continue;
            TESObjectREFR* ref = LookupRef(id);
            if (!IsActor(ref) || IsDead(ref) || id == m_held)
            {
                id = 0;
                continue;
            }
            if (!Is3DLoaded(ref))
            {
                if (late)
                {
                    LOG_INFO("Dialogue: %s (%08X) from \"%s\" wasn't loaded within 10 minutes of play; no longer "
                        "looked for (it may be restrained for another reason by then)", Name(ref), id,
                        m_loadedSave.c_str());
                    id = 0;
                }
                continue;  // looked at again when it is loaded
            }
            if (Restrained(ref))
            {
                if (Free(ref))
                    LOG_INFO("Dialogue: %s (%08X) let go (held by co-op when the game saved \"%s\")", Name(ref), id,
                        m_loadedSave.c_str());
                else
                    LOG_WARN("Dialogue: %s (%08X) from \"%s\" stayed restrained (held by co-op when the game saved)",
                        Name(ref), id, m_loadedSave.c_str());
            }
            id = 0;
        }
    }

    coop::HeldInSaves TalkHold::ReadFile() const
    {
        coop::HeldInSaves list;
        FILE* f = nullptr;
        if (m_file.empty() || fopen_s(&f, m_file.c_str(), "r") != 0 || !f)
            return list;
        char line[512];
        for (int lines = 0; lines < 16 && std::fgets(line, sizeof(line), f); ++lines)  // malformed lines are dropped
        {
            coop::HeldInSave h;
            if (coop::ParseHeldLine(line, h))
                list.Add(h);
        }
        std::fclose(f);
        return list;
    }

    void TalkHold::WriteFile(const coop::HeldInSaves& list) const
    {
        if (!list.count)
        {
            DeleteFileA(m_file.c_str());
            return;
        }
        // written whole to a temporary file first, then put in place, so a crash or full disk never leaves half a file
        std::string temp = m_file + ".tmp";
        FILE* f = nullptr;
        if (fopen_s(&f, temp.c_str(), "w") != 0 || !f)
            return LOG_WARN("Dialogue: couldn't write %s", temp.c_str());
        for (int i = 0; i < list.count; ++i)
            std::fprintf(f, "%s\n", coop::FormatHeldLine(list.entries[i]).c_str());
        bool ok = !std::ferror(f);
        ok = std::fclose(f) == 0 && ok;
        if (!ok || !MoveFileExA(temp.c_str(), m_file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        {
            LOG_WARN("Dialogue: couldn't write %s (error %lu); it stays as it was", m_file.c_str(),
                ok ? GetLastError() : 0ul);
            DeleteFileA(temp.c_str());
        }
    }
}
