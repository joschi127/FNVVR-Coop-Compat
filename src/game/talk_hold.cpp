// FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat), based on New Vegas Co-op by Zyrcxies
// (https://github.com/Zyrcxies/NewVegasCoop). Licence: see LICENSE (same licence as New Vegas Co-op).

#include "game/talk_hold.h"

#include "coop/clock.h"
#include "coop/talk_hold.h"
#include "game/game.h"
#include "log.h"

namespace game
{
    namespace
    {
        constexpr uint32_t kLookEveryMs = 200;
        constexpr uint32_t kAfterSaveMs = 3000;   // no new hold this long after a save we start
        constexpr uint32_t kSleepWaitMenu = 1012, kPauseMenu = 1013;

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
        if (!m_held && !m_toFree && !worldReady)
            return;
        if (!coop::IsDue(now, m_nextLook))
            return;
        m_nextLook = now + kLookEveryMs;

        if (worldReady)
            FreeSavedHolds();

        coop::TalkHoldFacts f;
        f.off = !on ? "the setting is off" :
            coop.GetRole() != coop::Role::Host || !coop.InGame() ? "co-op stopped" :
            !worldReady ? "no world" : nullptr;
        const coop::TalkLock& talk = coop.Talk();
        if (!f.off && talk.Busy() && talk.Talker() != coop.MyId())
            f.partner = talk.Npc();
        if (!f.partner)
            m_leftAlone = 0;
        if (f.partner || m_held)
            f.savePoint = !coop::IsDue(now, m_pausedUntil) || (worldReady && (MenuOpen(kPauseMenu) ||
                MenuOpen(kSleepWaitMenu) || InLoadingScreen()));

        if (m_toFree && worldReady)
        {
            TESObjectREFR* ref = LookupRef(m_toFree);
            if (!IsActor(ref) || !Restrained(ref))
                m_toFree = 0;
            else if (Is3DLoaded(ref) && Free(ref))
            {
                LOG_INFO("Dialogue: %s (%08X) let go (it stayed restrained before)", Name(ref), m_toFree);
                m_toFree = 0;
            }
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
        SetRestrained(npc, true);
        if (!Restrained(npc))
        {
            m_leftAlone = f.partner;
            LOG_WARN("Dialogue: couldn't hold %s (%08X) while %s talks with them (life state %d)", Name(npc),
                f.partner, coop.NameOf(talk.Talker()).c_str(), LifeState(npc));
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
            m_toFree = id;
            LOG_WARN("Dialogue: %s (%08X) let go (%s), but it stayed restrained; trying again while it is loaded",
                m_heldName.c_str(), id, why);
            return;
        }
        LOG_INFO("Dialogue: %s (%08X) let go (%s)%s", m_heldName.c_str(), id, why,
            wasRestrained ? "" : "; it wasn't restrained any more");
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
        for (SavedHold& s : m_savedHolds)
            if (s.save == save)
                s = {};
        if (!m_held || save.empty())
            return;
        int slot = 0;
        while (slot < kSavedHolds && m_savedHolds[slot].ref)
            ++slot;
        if (slot == kSavedHolds)  // all used: the oldest goes
        {
            for (int i = 0; i + 1 < kSavedHolds; ++i)
                m_savedHolds[i] = m_savedHolds[i + 1];
            slot = kSavedHolds - 1;
        }
        m_savedHolds[slot] = {save, m_held, false};
        LOG_WARN("Dialogue: the game saved \"%s\" while we hold %s (%08X); it stays restrained in that save and is "
            "let go if the save loads in this session", save.c_str(), m_heldName.c_str(), m_held);
    }

    void TalkHold::Loaded(const std::string& save)
    {
        m_held = 0;
        m_toFree = 0;
        m_leftAlone = 0;
        for (SavedHold& s : m_savedHolds)
            if (s.ref && s.save == save)
                s.check = true;
    }

    void TalkHold::FreeSavedHolds()
    {
        for (SavedHold& s : m_savedHolds)
        {
            if (!s.check)
                continue;
            s.check = false;
            TESObjectREFR* ref = LookupRef(s.ref);
            if (!IsActor(ref) || !Restrained(ref))
                continue;
            if (Free(ref))
                LOG_INFO("Dialogue: %s (%08X) let go: \"%s\" was saved while we held it", Name(ref), s.ref,
                    s.save.c_str());
            else
            {
                m_toFree = s.ref;
                LOG_WARN("Dialogue: %s (%08X) from \"%s\" stayed restrained; trying again while it is loaded",
                    Name(ref), s.ref, s.save.c_str());
            }
        }
    }
}
