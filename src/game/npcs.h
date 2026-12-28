// New Vegas Co-op by Zyrcxies (https://github.com/Zyrcxies/NewVegasCoop). Reusing this code? See LICENSE: credit and the same license are required.
// Modified in FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat): a copy of an NPC that sits on the host sits too;
// a copy is made of a host's NPC whose own reference isn't loaded on the guest, and the guest's own enemies that the host
// doesn't have inside its loaded area are switched off; copies' health set to the host's, and the guest's explosion damage
// on copies that the hit event missed is sent to the host (coop/resync.h).

#pragma once

#include "coop/copy_kill.h"

#include "coop/coop.h"
#include "coop/given_rounds.h"
#include "coop/holds.h"
#include "coop/resync.h"  // FNVVR-Coop-Compat
#include "coop/seat_follow.h"  // FNVVR-Coop-Compat
#include "coop/shot_counter.h"
#include "game/game.h"
#include "game/puppet.h"

#include <cstdint>
#include <map>
#include <set>
#include <vector>

class TESObjectREFR;

namespace game
{
    class StandIns;

    class Npcs
    {
    public:
        void Share(coop::Coop& coop, uint32_t now, const coop::Pose& myPose, const StandIns& standIns);
        void Update(coop::Coop& coop, uint32_t now, const coop::Pose& myPose, const StandIns& standIns);
        void Attack(uint32_t ref, uint8_t shots, bool reload, bool release = false);
        void CheckDesyncs(coop::Coop& coop, uint32_t now, const coop::Pose& myPose);
        bool IsHeld(uint32_t ref) const { return m_holds.IsHeld(ref); }
        void ReleaseAll();
        void Forget();
        // FNVVR-Coop-Compat: our enemies switched off for the host's game (coop/resync.h) come back before we save
        void BeforeSave(uint32_t now);
        // FNVVR-Coop-Compat: the game writes its data before plugins hear of a save, so the ones switched off at
        // BeforeSave are listed for that save (NVCoop-hidden.txt, coop::HiddenInSaves) and switched on after it loads
        void SetHiddenFile(const std::string& path) { m_hiddenFile = path; }
        void Saved(const std::string& save);
        void Loaded(const std::string& save, uint32_t now);
        // every frame in the world when we aren't a guest in a game (alone, or the host): listed ones come back
        void SwitchOnListed(uint32_t now);
        size_t HiddenCount() const { return m_hidden.size(); }
        std::vector<uint32_t> MadeRefIds() const;
        static void LabCopySteps(uint32_t steps) { s_labSteps = steps; }
        uint32_t HostRefOf(uint32_t ourRef) const;
        TESObjectREFR* OurRefOf(uint32_t hostRef) const { return Find(hostRef); }
        // FNVVR-Coop-Compat: NVCoop.ini ResyncRange (game units, 0 = off), docs/behaviour.md
        void Configure(int resyncRange, int healthMatchSeconds, bool explosionHits)
        {
            m_resyncRange = static_cast<float>(resyncRange);
            m_healthMatchMs = static_cast<uint32_t>(healthMatchSeconds) * 1000;
            m_explosionHits = explosionHits;
        }
        // FNVVR-Coop-Compat: our player's explosion, and a hit the game's hit event reported on our copy of hostRef
        void NoteOwnExplosion(uint32_t space, float x, float y, float z, uint32_t now);
        void NoteReportedHit(uint32_t hostRef, float damage, uint32_t now);
        // killed: our copy died of it (upstream 0.1.12's friend kills: the host's NPC dies too)
        struct ExplosionHit { uint32_t hostRef; float damage; bool killed; };
        std::vector<ExplosionHit> TakeExplosionHits() { return std::move(m_explosionHitsDue); }
        TESObjectREFR* BodyOf(uint32_t hostRef, uint32_t now) const;

    private:
        struct Entry
        {
            Puppet puppet;
            uint32_t nextBringAt = 0;
            float hostHealth = -1;
            float ownMaxHealth = 0;
            uint32_t idle = 0;
            uint32_t weapon = 0;
            uint32_t gaveWeapon = 0;
            uint32_t nextWeaponCheck = 0;
            uint32_t weaponGifts = 0;
            uint32_t allGifts = 0;
            coop::GivenRounds rounds;
            uint32_t nextSitCheck = 0;
            uint32_t sittingSince = 0;
            // FNVVR-Coop-Compat: the host's NPC sits (coop/seat_follow.h)
            coop::SeatFollow seat;
            int sitting = 0;          // GetSitting of our copy at the last sit check
            bool legsLetGo = false;   // the puppet let go of its legs while it sits or is asked to
            coop::Pose standSpot;     // where it stood when first asked to sit; held there between tries
            bool haveStandSpot = false;
            uint32_t gearChanges = 0;
            uint32_t nextGearCheck = 0;
            uint32_t dressings = 0;
            // FNVVR-Coop-Compat (coop/resync.h): health far from the host's; our explosion's damage
            coop::HealthMatch healthMatch;
            float seenHealth = -1;  // our copy's health at the last look, -1 = look afresh (we changed it)
            coop::ExplosionDamage boom;
            bool boomKilled = false;  // a loss boom counted took our copy from alive to dead (ExplosionHit::killed)
        };
        void UpdateCopies(const coop::Coop& coop, uint32_t now, const coop::Pose& myPose, const StandIns& standIns);
        void HoldUnshared(coop::Coop& coop, uint32_t now, const coop::Pose& myPose, const StandIns& standIns);
        void AskWhereHeldAre(coop::Coop& coop, uint32_t now, const coop::Pose& myPose);
        std::map<uint32_t, uint32_t> m_spotAskedAt;
        static constexpr uint32_t kSpotAskEveryMs = 10000;
        void LetGoOfHold(const coop::Holds::Released& held, bool nowOurCopy);
        void ReleaseHolds();
        struct Held
        {
            Puppet puppet;
            coop::Pose spot;
            uint32_t since = 0;  // FNVVR-Coop-Compat: held (unshared by the host) since
            uint32_t hideEligibleSince = 0;  // FNVVR-Coop-Compat: coop::EligibleSince for switching it off
        };
        // FNVVR-Coop-Compat: our own enemies switched off because the host's game doesn't have them where it runs
        // its actors (coop/resync.h); ref -> when, and whether it is to be switched on as soon as it is loaded
        // again (it wasn't found when it was to come back: its cell was unloaded). At most kMaxHidden; an entry
        // goes only when the ref is switched on, or with Forget (another world loads).
        static constexpr size_t kMaxHidden = 64;
        struct Hidden
        {
            uint32_t at = 0;
            bool backWhenLoaded = false;
            bool fromSave = false;  // listed for the save that loaded: looked for during coop::kHiddenAfterLoadMs
        };
        std::string m_hiddenFile;
        std::vector<uint32_t> m_hiddenAtSave;  // switched off when BeforeSave came, until Saved (at most kMaxHidden)
        void DropStaleListed(uint32_t now);
        coop::HiddenInSaves ReadHiddenFile() const;
        void WriteHiddenFile(const coop::HiddenInSaves& list) const;
        std::map<uint32_t, Hidden> m_hidden;
        uint32_t m_hiddenSpace = 0;  // our place when the last one was switched off
        uint32_t m_hostHereSince = 0;  // the host's player in our place since (coop::EligibleSince)
        uint32_t m_hostListFreshAt = 0, m_noHidingUntil = 0, m_hiddenCount = 0;
        void HideStrays(const coop::Coop& coop, uint32_t now, const coop::Pose& myPose);
        void Unhide(uint32_t ref, const char* why);
        void UnhideAll(const char* why);
        coop::Holds m_holds;
        std::map<uint32_t, Held> m_heldActors;
        uint32_t m_nextHoldLook = 0, m_holdsStarted = 0;
        TESObjectREFR* Find(uint32_t ref) const;
        TESObjectREFR* Make(uint32_t ref, const coop::RemoteNpc& npc, const coop::Pose& pose, uint32_t now);
        void Unmake(uint32_t ref);
        void Release(uint32_t ref);
        struct TakeBack
        {
            uint32_t ourRef = 0;
            uint32_t weapon = 0;
            coop::GivenRounds rounds;
        };
        void TakeBackGifts(TESObjectREFR* actor, TakeBack& gifts);
        void TakeBackWhenClosed();
        std::vector<TakeBack> m_takeBacks;
        void LogStats(uint32_t now, size_t shared);
        uint32_t m_nextDesyncCheck = 0, m_nextDesyncLog = 0, m_desyncLooks = 0, m_desyncSeen = 0;

        std::map<uint32_t, Entry> m_entries;
        std::vector<TESObjectREFR*> m_nearby;
        struct Watched
        {
            int action = -1;
            GunState gun;
            coop::ShotCounter shotCounter;
            uint32_t nextGearAt = 0;
            uint32_t nextGunCheck = 0;
            bool isGun = false;
            bool weaponWasOut = false;
            uint16_t limbs = 0;
            uint32_t nextLimbCheck = 0;
            uint32_t diedAt = 0;
            uint32_t nextLootAt = 0;
            uint8_t pile = 0;
            net::NpcState last;
            uint32_t lastSpace = 0;
            uint32_t leftAt = 0;
            bool leftSaid = false;
        };
        static constexpr uint32_t kLeftWordMs = 2000;
        struct HostSpot
        {
            coop::Pose pose;
            uint32_t at = 0;
        };
        std::map<uint32_t, HostSpot> m_lastHostSpot;
        static constexpr uint32_t kHostSpotMs = 10000;
        void AnswerSpotAsks(coop::Coop& coop);
        struct Made
        {
            uint32_t localId = 0;
            uint32_t loadedAt = 0;
            uint32_t from = 0;
        };
        std::map<uint32_t, Made> m_made;
        std::set<uint32_t> m_rerolled;
        // FNVVR-Coop-Compat: host's NPCs whose own reference isn't loaded in our game: copied by one we made
        // (coop/resync.h); since when each living one near us was missing. Both only hold refs the host shares.
        std::set<uint32_t> m_missing;
        std::map<uint32_t, uint32_t> m_missingSince;
        float m_resyncRange = 6000;
        uint32_t m_healthMatchMs = coop::kHealthMatchAfterMs;
        bool m_explosionHits = true;
        struct OwnExplosion { uint32_t at = 0, space = 0; float x = 0, y = 0, z = 0; };
        OwnExplosion m_ownExplosions[4];
        std::vector<ExplosionHit> m_explosionHitsDue;
        uint32_t m_healthMatched = 0, m_explosionHitsSent = 0;
        float m_explosionDamageSent = 0;
        bool NearOwnExplosion(TESObjectREFR* actor, uint32_t now) const;
        void LookAtHealth(Entry& e, uint32_t ref, TESObjectREFR* actor, uint32_t now);
        uint32_t m_missingMade = 0;
        bool LookAtMissing(uint32_t ref, const coop::RemoteNpc& npc, const coop::Pose& pose, const coop::Pose& myPose,
            uint32_t now);
        bool OursIsMade(uint32_t ref) const;
        static inline uint32_t s_labSteps = 15;
        uint32_t m_nextMakeAt = 0;
        uint32_t m_madeCount = 0, m_unmadeCount = 0, m_dressed = 0;
        std::map<uint32_t, Watched> m_watched;
        bool m_saidAiRunning = false;
        std::map<uint32_t, coop::CopyKill> m_killed;
        std::map<uint32_t, uint32_t> m_nextRevive;
        struct SwitchedOff { uint32_t since = 0; uint32_t nextTry = 0; uint32_t tries = 0; };
        std::map<uint32_t, SwitchedOff> m_switchedOff;
        std::map<uint32_t, uint32_t> m_localDeaths;
        std::set<uint32_t> m_piled;
        uint32_t m_nextShare = 0;
        uint32_t m_nextStats = 0;
        uint32_t m_brought = 0;
        double m_shareMs = 0;
        uint32_t m_shares = 0;
        double m_updateMs = 0;
        uint32_t m_updates = 0;
        uint32_t m_attacks = 0, m_attacksShown = 0, m_attacksNotShown = 0, m_kills = 0, m_healthSets = 0;
        uint32_t m_idles = 0, m_deadHere = 0, m_weapons = 0, m_reloads = 0, m_stoodUp = 0, m_reloadsShown = 0;
        uint32_t m_askedToSit = 0;  // FNVVR-Coop-Compat
        bool m_warnedFull = false;
        bool m_foundNone = true;
        uint32_t m_nextCapNote = 0;
    };
}
