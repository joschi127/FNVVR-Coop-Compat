// New Vegas Co-op by Zyrcxies (https://github.com/Zyrcxies/NewVegasCoop). Reusing this code? See LICENSE: credit and the same license are required.
// Modified in FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat): the reply-first hold of other players'
// conversations; chosen dialogue lines read aloud (SpeechSettings).

#pragma once

#include "coop/coop.h"
#include "coop/greetings.h"
#include "coop/talk_log.h"
#include "game/game.h"

#include <cstdint>
#include <deque>
#include <string>

class TESObjectREFR;
class Speech;

namespace game
{
    class Npcs;
    class Progress;

    class Dialogue
    {
    public:
        void Install(coop::Coop& coop, const Npcs& npcs, Progress& progress);
        void Update(uint32_t now);
        uint32_t TakeCompanionAsk() { uint32_t r = m_companionAsk; m_companionAsk = 0; return r; }
        void AllowTalk(uint32_t hostRef, uint32_t until) { m_talkAllowed = hostRef; m_talkAllowedUntil = until; }
        void SetLeaving(bool leaving) { m_leaving = leaving; }
        struct TalkLogSettings
        {
            bool on = true;
            int size = 65, lines = 4, seconds = 15, gap = 6, range = 1500;
            int place = 0, x = 2, y = 25, width = 600;
            int style = 1;
            bool dividers = true, hudColor = true, preview = false, alignRight = false;
            uint8_t red = 255, green = 255, blue = 255;
            bool hidesSubtitles = true;  // FNVVR-Coop-Compat: no game subtitle for a line the talk log shows
            int replyLeadMs = 1000;  // FNVVR-Coop-Compat: the reply that follows a chosen answer waits this long
        };
        void SetTalkLog(const TalkLogSettings& settings) { m_talkLogSettings = settings; }
        // FNVVR-Coop-Compat: chosen dialogue lines read aloud (docs/behaviour.md)
        struct SpeechSettings
        {
            bool mine = true, others = true;
            int volume = 80, leadMs = 300, gapMs = 250, maxMs = 8000, renderWaitMs = 1500;
            coop::VoiceStyle style;
        };
        void SetSpeech(Speech* speech, const SpeechSettings& settings)
        {
            m_speech = speech;
            m_speechSettings = settings;
        }
        void SetCharacterOf(TESObjectREFR* (*characterOf)(uint8_t player)) { m_characterOf = characterOf; }
        bool LastFriendLine(uint8_t& player, uint32_t& at) const
        {
            player = m_lastFriendLine;
            at = m_lastFriendLineAt;
            return m_lastFriendLineAt != 0;
        }

        static void LabRun(uint32_t info, bool onEnd, uint32_t speaker);
        static void LabOwnActivate();
        void Line(void* info, uint32_t onEnd, TESObjectREFR* speaker);

    private:
        void RunForFriend(uint8_t player, const net::DialogueLine& line);
        void Subtitles(bool talking, TESObjectREFR* partner, uint32_t now);
        uint32_t HostRef(TESObjectREFR* ref) const;
        uint8_t ClosestPlayerTo(TESObjectREFR* npc) const;
        void DecideGreeting(TESObjectREFR* npc, uint32_t now);
        bool HostSentGreeting(TESObjectREFR* npc, uint32_t now) const;
        void UpdateGreetings(bool host, uint32_t now);
        coop::Greetings m_greetings;
        coop::GreetAsks m_greetAsks;
        bool m_greetDecided = false;
        uint8_t m_greetTo = 0;
        bool m_handingOff = false;
        uint32_t m_hostGreet = 0, m_hostGreetUntil = 0;
        uint32_t m_ownTalk = 0;
        uint32_t m_ownTalkUntil = 0;
        uint32_t m_pendingGreet = 0, m_pendingGreetUntil = 0;
        coop::Coop* m_coop = nullptr;
        const Npcs* m_npcs = nullptr;
        Progress* m_progress = nullptr;
        uint32_t m_thread = 0;
        bool m_replaying = false;
        uint32_t m_lastActivate = 0;
        uint32_t m_openSince = 0;
        bool m_ours = false;
        bool m_leaving = false;
        bool m_ourPlayerStarted = false;
        bool m_closed = false;
        bool m_afterOurs = false;
        uint32_t m_companionAsk = 0, m_talkAllowed = 0, m_talkAllowedUntil = 0;
        uint8_t m_lastFriendLine = 0;
        uint32_t m_lastFriendLineAt = 0;
        bool m_reportedTalking = false;
        uint32_t m_reportedNpc = 0;
        uintptr_t m_lastSpoken = 0;
        uint32_t m_lastSpokenInfo = 0;  // FNVVR-Coop-Compat: with the line's address, which the game can use again
        int m_lastSpokenResponse = 0;
        uint32_t m_replyInfo = 0;
        int m_replyResponse = 0;
        coop::TalkLog m_talkLog;
        TalkLogSettings m_talkLogSettings;
        // FNVVR-Coop-Compat: another player's conversation, held back so that their chosen answer shows first
        struct HeldSubtitle { net::Subtitle subtitle; uint32_t at; };
        std::deque<HeldSubtitle> m_heldSubtitles;
        uint32_t m_holdUntil = 0;
        std::vector<coop::TalkLog::Shown> m_talkPreview;
        void ShowTalk(const std::vector<coop::TalkLog::Shown>& lines);
        uint32_t m_spokenSpeaker = 0;
        uint32_t m_spokenAt = 0;
        bool m_sawTalking = false;
        bool m_spokenLive = false;
        Sound m_heard;
        uint32_t m_heardSpeaker = 0;
        std::string m_heardText;
        // FNVVR-Coop-Compat: a line said without a game subtitle: its text, and until when a late one is ended
        std::string m_quietText;
        uint32_t m_quietUntil = 0;
        uint32_t m_linesSent = 0, m_linesRun = 0, m_linesSkipped = 0, m_closedCount = 0, m_nextLog = 0;
        uint32_t m_subtitlesSent = 0, m_subtitlesShown = 0, m_subtitlesFar = 0, m_linesSaid = 0, m_stops = 0;
        // FNVVR-Coop-Compat: chosen dialogue lines read aloud. Ours: the held click, its line's speech and when the
        // game gets the click; our reply then isn't sent again
        Speech* m_speech = nullptr;
        SpeechSettings m_speechSettings;
        TESObjectREFR* (*m_characterOf)(uint8_t player) = nullptr;
        struct OwnChoice
        {
            bool active = false, playAsked = false;
            uint32_t clickAt = 0, speech = 0, reissueAt = 0;
        };
        OwnChoice m_own;
        bool m_replyChosen = false;
        uint32_t m_replyChosenAt = 0;
        void UpdateOwnChoice(bool talking, TESObjectREFR* partner, uint32_t now);
        // Theirs: the line being read aloud here, and the last player whose chosen line came (their reply isn't
        // held or shown again; the answer's arrival is logged)
        struct TheirChoice
        {
            uint32_t speech = 0, arrivedAt = 0, playAt = 0;
            uint8_t player = 0;
            float volume = 0, pan = 0;
            bool playAsked = false, startLogged = false;
        };
        TheirChoice m_theirs;
        uint8_t m_chosenFrom = 0;
        uint32_t m_chosenFromAt = 0;
        std::string m_chosenText;  // as sent (SpokenChoice): only that reply is skipped
        bool m_awaitAnswer = false;
        void GiveOwnClick(const char* how, uint32_t now);
    };
}
