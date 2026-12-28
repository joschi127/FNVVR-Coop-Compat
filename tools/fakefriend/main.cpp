// New Vegas Co-op by Zyrcxies (https://github.com/Zyrcxies/NewVegasCoop). Reusing this code? See LICENSE: credit and the same license are required.
// Modified in FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat): arm sync modes arms and mirror;
// savelooks/looks (another player's looks kept in a file and worn); talk (chosen dialogue lines read aloud);
// npcsit (the shared NPC takes turns sitting at a place and standing beside it); level (tells the others a level, level catch-up).

#include "coop/coop.h"
#include "coop/arm_pose.h"
#include "coop/clock.h"
#include "log.h"
#include "speech.h"

#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include <windows.h>

namespace
{
    std::atomic<bool> g_quit{false};

    BOOL WINAPI OnCtrlC(DWORD)
    {
        g_quit = true;
        return TRUE;
    }

    constexpr float kWalkDistance = 600;

    struct Phase { const char* name; uint32_t ms; uint8_t flags; float speed; };
    const Phase kPhases[] = {
        {"walking", 6000, 0, 120},
        {"running", 6000, 0, 380},
        {"walking with weapon out", 6000, coop::Pose::kWeaponOut, 120},
        {"standing with weapon out, looking around", 6000, coop::Pose::kWeaponOut, 0},
        {"sneaking", 6000, coop::Pose::kSneaking, 80},
        {"standing still", 4000, 0, 0},
    };

    class Walker
    {
    public:
        // facing (FNVVR-Coop-Compat, arm sync): stand still a couple of steps in front of the other player, facing them
        // sneakCycle: standing still, it takes turns standing and sneaking
        // followSneak (mirror): standing still, it sneaks while the other player sneaks, as the other player's character
        // does in a real game (with sneakCycle as well: while either says so)
        Walker(bool still, bool startFar, bool facing = false, bool sneakCycle = false, bool followSneak = false)
            : m_still(still || facing || sneakCycle), m_far(startFar), m_facing(facing), m_sneakCycle(sneakCycle),
              m_followSneak(followSneak) {}

        void Update(coop::Coop& coop, uint32_t now)
        {
            coop::Pose them;
            if (!FindSomeone(coop, now, them))
                return;
            if (m_still)
            {
                if (!m_hasStart)
                {
                    m_start = Start(them);
                    m_hasStart = true;
                    LOG_INFO("Standing still at (%.0f, %.0f, %.0f)", them.x, them.y, them.z);
                }
                coop::Pose pose = m_start;
                if (m_sneakCycle || m_followSneak)
                {
                    // 12 s standing, then 12 s sneaking, so the other player sees both (arm sync while crouched)
                    bool cycle = m_sneakCycle && (now / 12000) % 2 == 1;
                    bool follow = m_followSneak && (them.flags & coop::Pose::kSneaking);
                    bool sneaking = cycle || follow;
                    if (sneaking != m_sneaking)
                    {
                        m_sneaking = sneaking;
                        LOG_INFO("Sneak: now %s%s", sneaking ? "sneaking" : "standing",
                                 follow ? " (as the other player)" : "");
                    }
                    if (sneaking)
                        pose.flags |= coop::Pose::kSneaking;
                }
                coop.SetMyPose(pose);
                coop.SetMyGear(m_gear);
                return;
            }
            float dx = them.x - m_start.x, dy = them.y - m_start.y;
            if (!m_hasStart || them.space != m_start.space || (!m_far && dx * dx + dy * dy > 2000.f * 2000.f))
            {
                m_start = Start(them);
                m_hasStart = true;
                m_lastNow = now;
                m_walked = 0;
                LOG_INFO("Walking from (%.0f, %.0f, %.0f) in place %08X", them.x, them.y, them.z, them.space);
            }

            uint32_t cycleMs = 0;
            for (const Phase& p : kPhases)
                cycleMs += p.ms;
            uint32_t t = now % cycleMs;
            size_t phaseIndex = 0;
            while (t >= kPhases[phaseIndex].ms)
                t -= kPhases[phaseIndex++].ms;
            const Phase& phase = kPhases[phaseIndex];
            if (phaseIndex != m_phase)
            {
                m_phase = phaseIndex;
                LOG_INFO("Now %s", phase.name);
            }

            m_walked += (now - m_lastNow) / 1000.f * phase.speed;
            m_lastNow = now;
            if (m_walked > kWalkDistance)
                m_walked = 0;

            coop::Pose me = m_start;
            me.x += m_walked * std::sin(m_start.heading);
            me.y += m_walked * std::cos(m_start.heading);
            if (phase.speed == 0)
                me.heading = std::fmod(me.heading + 0.8f * std::sin(now / 1000.f) + 6.2831853f, 6.2831853f);
            me.flags = phase.flags;
            coop.SetMyPose(me);
            coop.SetMyGear(m_gear);
        }

    private:
        coop::Pose Start(coop::Pose them) const
        {
            // FNVVR-Coop-Compat: standing still, it sends no moves; the other player's moves at the start (walking,
            // turning: in VR nearly always) were kept, so the other game kept steering its character about its place
            // and it twitched between walking and standing (about 17 leg changes a second, wherever they went)
            if (m_still || m_facing)
                them.moves = 0;
            // ... and also a couple of steps in front of the other player, facing them, not on their very spot
            if (m_facing || (m_still && !m_far))
            {
                them.x += 150 * std::sin(them.heading);
                them.y += 150 * std::cos(them.heading);
                them.heading = std::fmod(them.heading + 3.1415927f, 6.2831853f);
                them.flags = 0;
                return them;
            }
            if (m_far)
            {
                them.x += 2500 * std::sin(them.heading);
                them.y += 2500 * std::cos(them.heading);
            }
            return them;
        }

        bool FindSomeone(const coop::Coop& coop, uint32_t now, coop::Pose& out)
        {
            for (auto& [_, remote] : coop.Remotes())
                if (remote.motion.Sample(now, out))
                {
                    m_gear = remote.gear;
                    return true;
                }
            return false;
        }

        bool m_still;
        bool m_far;
        bool m_facing = false;
        bool m_sneakCycle = false;
        bool m_followSneak = false;
        bool m_sneaking = false;
        coop::Pose m_start;
        bool m_hasStart = false;
        float m_walked = 0;
        std::vector<uint32_t> m_gear;
        uint32_t m_lastNow = 0;
        size_t m_phase = SIZE_MAX;
    };

    // FNVVR-Coop-Compat: arm sync (docs/adr/0002-arm-sync.md). "arms" shows a series of arm and head poses, each
    // named in the log ("Arms: now ..."), so that someone in VR can check what they see; "mirror" sends back the
    // other player's own arms as a mirror image. Positions are in game units from where the fake friend stands
    // (x right, y forward, z up).
    namespace arms
    {
        using coop::ArmPose;
        using coop::V3;

        const V3 kHead{0, 2, 118};
        const V3 kDown{0, 0, -1}, kForward{0, 1, 0}, kUp{0, 0, 1}, kLeft{-1, 0, 0}, kRight{1, 0, 0};

        ArmPose Pose(ArmPose::Hand left, ArmPose::Hand right, V3 look = {0, 1, 0})
        {
            ArmPose p;
            p.valid = ArmPose::kAll;
            p.head = kHead;
            p.look = coop::Normalized(look);
            p.hands[ArmPose::kLeftHand] = left;
            p.hands[ArmPose::kRightHand] = right;
            return p;
        }
        ArmPose::Hand Hand(V3 pos, V3 aim, V3 up = {0, 0, 1}) { return {pos, coop::Normalized(aim), coop::Normalized(up)}; }
        ArmPose::Hand LeftRest() { return Hand({-22, 4, 72}, kDown, kForward); }
        ArmPose::Hand RightRest() { return Hand({22, 4, 72}, kDown, kForward); }

        struct Phase
        {
            const char* name;
            uint32_t ms;
            ArmPose (*pose)(float seconds);
        };
        const Phase kPhases[] = {
            {"standing, arms down", 4000, [](float) { return Pose(LeftRest(), RightRest()); }},
            {"pointing forward with the right hand", 4000,
             [](float) { return Pose(LeftRest(), Hand({14, 62, 106}, kForward)); }},
            {"pointing to his left with the left hand", 4000,
             [](float) { return Pose(Hand({-62, 12, 106}, kLeft), RightRest()); }},
            {"pointing to his right with the right hand", 4000,
             [](float) { return Pose(LeftRest(), Hand({62, 12, 106}, kRight)); }},
            {"pointing up with the right hand", 4000,
             [](float) { return Pose(LeftRest(), Hand({18, 10, 162}, kUp, {0, -1, 0})); }},
            {"waving with the right hand", 5000,
             [](float t) { return Pose(LeftRest(), Hand({34 + 14 * std::sin(t * 7.0f), 14, 142}, kUp, {0, -1, 0})); }},
            {"both arms out to the sides", 4000,
             [](float) { return Pose(Hand({-66, 0, 104}, kLeft), Hand({66, 0, 104}, kRight)); }},
            {"hands together in front of the chest", 4000,
             [](float) { return Pose(Hand({-4, 30, 96}, kForward, kRight), Hand({4, 30, 96}, kForward, kLeft)); }},
            {"aiming forward with the right hand", 4000,
             [](float) { return Pose(LeftRest(), Hand({12, 52, 112}, kForward)); }},
            {"reaching down to the floor with the right hand", 4000,
             [](float) { return Pose(LeftRest(), Hand({20, 34, 28}, {0, 0.3f, -1})); }},
            {"looking to his left, then to his right", 6000,
             [](float t) {
                 float yaw = 1.0f * std::sin(t * 1.6f);
                 return Pose(LeftRest(), RightRest(), {-std::sin(yaw), std::cos(yaw), 0});
             }},
            {"nodding", 4000,
             [](float t) {
                 float pitch = 0.45f * std::sin(t * 5.0f);
                 return Pose(LeftRest(), RightRest(), {0, std::cos(pitch), std::sin(pitch)});
             }},
        };
        constexpr uint32_t kBlendMs = 600;

        class Show
        {
        public:
            void Update(coop::Coop& coop, uint32_t now)
            {
                if (!coop.InGame())
                    return;
                if (!m_started)
                {
                    m_started = true;
                    m_startedAt = now;
                }
                uint32_t cycleMs = 0;
                for (const Phase& p : kPhases)
                    cycleMs += p.ms;
                uint32_t t = (now - m_startedAt) % cycleMs;
                size_t index = 0;
                while (t >= kPhases[index].ms)
                    t -= kPhases[index++].ms;
                if (index != m_phase)
                {
                    m_from = m_last;
                    m_phase = index;
                    LOG_INFO("Arms: now %s", kPhases[index].name);
                }
                ArmPose want = kPhases[index].pose(t / 1000.0f);
                m_last = m_from.valid && t < kBlendMs ? coop::Approached(m_from, want, t / float(kBlendMs)) : want;
                coop.SetMyArms(&m_last);
            }

        private:
            bool m_started = false;
            uint32_t m_startedAt = 0;
            size_t m_phase = SIZE_MAX;
            ArmPose m_from, m_last;
        };

        class Mirror
        {
        public:
            void Update(coop::Coop& coop, uint32_t now)
            {
                for (auto& [id, remote] : coop.Remotes())
                    if (remote.armsAt != 0 && now - remote.armsAt < 2500)
                    {
                        if (!m_mirroring)
                            LOG_INFO("Arms: mirroring %s's arms", remote.name.c_str());
                        m_mirroring = true;
                        ArmPose m = coop::Mirrored(remote.arms);
                        coop.SetMyArms(&m);
                        // For tests: where their body faces and where their head turns on it, once a second
                        coop::Pose their;
                        if (coop::IsDue(now, m_nextSay) && remote.motion.Newest(their))
                        {
                            m_nextSay = now + 1000;
                            V3 look = coop::Normalized(remote.arms.look);
                            LOG_INFO("Arms: %s's body faces %.0f deg, head turned %.0f deg on it", remote.name.c_str(),
                                their.heading * 57.2958f, std::atan2(look.x, look.y) * 57.2958f);
                        }
                        return;
                    }
                if (m_mirroring)
                    LOG_INFO("Arms: nobody's arms to mirror (not in VR?)");
                m_mirroring = false;
                coop.SetMyArms(nullptr);
            }

        private:
            bool m_mirroring = false;
            uint32_t m_nextSay = 0;
        };
    }

    // FNVVR-Coop-Compat: chosen dialogue lines read aloud (docs/behaviour.md). "talk" plays a conversation every
    // 15 s as a player would: it says it's talking (to talknpc=<ref id>, else to an unknown reference), sends a
    // chosen line (short and long by turns) and, when that line has been said (lead + its length + gap, as the
    // plugin does), the answer as a subtitle, then its stop. The line's length comes from rendering it here with
    // Windows' speech (the game PC renders the same). Every send and every chosen line received is logged with its
    // tick, so on one PC the logs show the timing exactly. While it talks, a host with bHoldTalkPartner holds the NPC
    // talknpc names (log "Dialogue: holding ...", "... let go (the conversation ended)"). talkline=<topic>,<info>,
    // <response>,<text> makes the answer a real line of the game (its form ids as a host log shows them), so the
    // game PC says it with its voice file; without it, the answer is a made-up text (no voice).
    namespace talk
    {
        struct Answer
        {
            uint32_t topic = 0, info = 0;
            uint8_t response = 0;
            std::string text = "Well, that is a long story. Pull up a chair.";

            // "<topic>,<info>,<response>,<text>", ids in hex; false when it doesn't read
            bool Parse(const char* s)
            {
                unsigned topicId = 0, infoId = 0, resp = 0;
                int used = 0;
                if (sscanf_s(s, "%x,%x,%u,%n", &topicId, &infoId, &resp, &used) < 3 || used == 0 || !infoId ||
                    resp > 255 || !s[used])
                    return false;
                topic = topicId;
                info = infoId;
                response = static_cast<uint8_t>(resp);
                text = s + used;
                return true;
            }
        };

        constexpr uint32_t kEveryMs = 15000;
        constexpr uint32_t kLeadMs = 300, kGapMs = 250, kMaxMs = 8000, kRenderWaitMs = 1500;  // the plugin's defaults
        constexpr uint32_t kAnswerMs = 3000;
        constexpr uint32_t kUnknownNpc = 0x00FFFFF0;
        const char* const kLines[] = {
            "Hello there. Who are you?",
            "[Speech 45/50] Listen, I have walked a long way through the desert, I am tired, my feet hurt, and I "
            "would really appreciate it if you could tell me where I can find the man in the checkered coat.",
        };

        class Show
        {
        public:
            Show(uint32_t npc, const Answer& answer) : m_npc(npc ? npc : kUnknownNpc), m_answer(answer) {}

            void Update(coop::Coop& coop, uint32_t now)
            {
                for (const coop::Coop::ChosenLineHeard& h : coop.TakeChosenLines())
                    LOG_INFO("Talk: ChosenLine from %s received at %u ms (line %08X, \"%s\")",
                        coop.NameOf(h.line.player).c_str(), h.at, h.line.info, h.line.text.c_str());
                if (!coop.InGame())
                {
                    m_step = Step::Idle;
                    return;
                }
                switch (m_step)
                {
                case Step::Idle:
                    if (!coop::IsDue(now, m_next))
                        return;
                    m_next = now + kEveryMs;
                    m_text = coop::SpokenChoice(kLines[m_turn++ % 2]);
                    coop.SetMyConversation(true, m_npc);
                    m_speech.Release(m_render);
                    m_render = m_speech.Prepare(m_text, Style(), kMaxMs);
                    m_since = now;
                    m_step = Step::Rendering;
                    LOG_INFO("Talk: talking to %08X at %u ms", m_npc, now);
                    return;
                case Step::Rendering:
                {
                    Speech::Status st = m_speech.Query(m_render);
                    bool waited = now - m_since >= kRenderWaitMs;
                    if (!st.ready && !st.failed && st.known && !waited)
                        return;
                    m_lengthMs = st.ready ? st.lengthMs : static_cast<uint32_t>(m_text.size()) * 65;
                    net::ChosenLine line;
                    line.speaker = m_npc;
                    line.text = m_text;
                    line.style = Style();
                    coop.SendChosenLine(line);
                    m_sentAt = GetTickCount();
                    m_answerAt = m_sentAt + kLeadMs + m_lengthMs + kGapMs;
                    m_step = Step::Saying;
                    LOG_INFO("Talk: ChosenLine sent at %u ms (%u ms long%s%s): \"%s\"; answer at %u ms", m_sentAt,
                        m_lengthMs, st.ready ? "" : ", estimated", st.rateBoost ? ", said faster" : "", m_text.c_str(),
                        m_answerAt);
                    return;
                }
                case Step::Saying:
                    if (static_cast<int32_t>(now - m_answerAt) < 0)
                        return;
                    {
                        net::Subtitle s;
                        s.speaker = m_npc;
                        s.topic = m_answer.topic;
                        s.info = m_answer.info;
                        s.response = m_answer.response;
                        s.text = m_answer.text;
                        coop.ShareSubtitle(s);
                        uint32_t sent = GetTickCount();
                        LOG_INFO("Talk: answer subtitle sent at %u ms (%u ms after the ChosenLine)", sent,
                            sent - m_sentAt);
                    }
                    m_stopAt = now + kAnswerMs;
                    m_step = Step::Answering;
                    return;
                case Step::Answering:
                    if (static_cast<int32_t>(now - m_stopAt) < 0)
                        return;
                    {
                        net::Subtitle stop;
                        stop.speaker = m_npc;
                        stop.stop = true;
                        coop.ShareSubtitle(stop);
                    }
                    coop.SetMyConversation(false, 0);
                    LOG_INFO("Talk: answer stopped and conversation ended at %u ms", GetTickCount());
                    m_step = Step::Idle;
                    return;
                }
            }

        private:
            static coop::VoiceStyle Style() { return coop::VoiceStyle{1, 1, 2, 0, 0}; }
            enum class Step { Idle, Rendering, Saying, Answering };
            Step m_step = Step::Idle;
            uint32_t m_npc;
            Answer m_answer;
            uint32_t m_next = 0, m_since = 0, m_sentAt = 0, m_answerAt = 0, m_stopAt = 0, m_lengthMs = 0;
            uint32_t m_render = 0;
            unsigned m_turn = 0;
            std::string m_text;
            Speech m_speech;
        };
    }

    // FNVVR-Coop-Compat: savelooks=<file> keeps the first looks another player sends (their face, hair, name), and
    // looks=<file> wears them, so that the fake friend looks like a real player in tests. The file holds the
    // co-op message as hex.
    namespace looks
    {
        constexpr const char* kHeader = "NVCoop looks 1";

        bool Save(const std::string& path, const net::PlayerLooks& l)
        {
            FILE* f = nullptr;
            if (fopen_s(&f, path.c_str(), "w") != 0 || !f)
                return false;
            std::fprintf(f, "%s\n", kHeader);
            for (uint8_t b : net::Encode(l))
                std::fprintf(f, "%02X", b);
            std::fprintf(f, "\n");
            std::fclose(f);
            return true;
        }

        bool Load(const std::string& path, net::PlayerLooks& out)
        {
            FILE* f = nullptr;
            if (fopen_s(&f, path.c_str(), "r") != 0 || !f)
                return false;
            char line[64] = {};
            std::string hex;
            bool ok = std::fgets(line, sizeof(line), f) && std::strncmp(line, kHeader, std::strlen(kHeader)) == 0;
            for (int c; ok && (c = std::fgetc(f)) != EOF && hex.size() < 2 * net::kMaxMessageSize;)
                if (std::isxdigit(c))
                    hex.push_back(static_cast<char>(c));
            std::fclose(f);
            if (!ok || hex.size() % 2)
                return false;
            net::Bytes bytes;
            for (size_t i = 0; i < hex.size(); i += 2)
                bytes.push_back(static_cast<uint8_t>(std::strtoul(hex.substr(i, 2).c_str(), nullptr, 16)));
            net::Reader r(bytes);
            net::MsgType type;
            return r.Type(type) && type == net::MsgType::PlayerLooks && net::Decode(r, out);
        }
    }

    std::string NextToExe(const char* name)
    {
        if (std::strpbrk(name, "\\/:"))
            return name;
        char exe[MAX_PATH] = {};
        GetModuleFileNameA(nullptr, exe, MAX_PATH);
        std::string dir = exe;
        return dir.substr(0, dir.find_last_of("\\/") + 1) + name;
    }

    constexpr const char* kRecordingHeader = "NVCoop recording 1";

    class Recorder
    {
    public:
        ~Recorder() { Close(); }

        bool Open(const std::string& path)
        {
            m_path = path;
            if (fopen_s(&m_file, path.c_str(), "w") != 0 || !m_file)
            {
                LOG_ERROR("Can't write the recording %s", path.c_str());
                return false;
            }
            std::fprintf(m_file, "%s\n", kRecordingHeader);
            LOG_INFO("Recording to %s; press Ctrl+C to stop and save", path.c_str());
            return true;
        }

        void Update(const coop::Coop& coop, uint32_t now, const std::vector<coop::AttackReport>& attacks)
        {
            if (!m_file)
                return;
            coop::Pose pose;
            const coop::RemotePlayer* who = nullptr;
            for (auto& [id, remote] : coop.Remotes())
                if ((m_who < 0 || id == m_who) && remote.motion.Sample(now, pose))
                {
                    who = &remote;
                    if (m_who < 0)
                    {
                        m_who = id;
                        m_start = now;
                        LOG_INFO("Recording %s", remote.name.c_str());
                    }
                    break;
                }
            if (!who)
                return;
            uint32_t ms = now - m_start;
            if (who->gearChanges != m_gearChanges || ms == 0)
            {
                m_gearChanges = who->gearChanges;
                std::fprintf(m_file, "G %u %zu", ms, who->gear.size());
                for (uint32_t item : who->gear)
                    std::fprintf(m_file, " %08X", item);
                std::fprintf(m_file, "\n");
            }
            if (ms == 0 || pose.space != m_last.space || pose.x != m_last.x || pose.y != m_last.y || pose.z != m_last.z ||
                pose.heading != m_last.heading || pose.flags != m_last.flags || pose.moves != m_last.moves)
            {
                m_last = pose;
                std::fprintf(m_file, "P %u %08X %.2f %.2f %.2f %.4f %u %X\n", ms, pose.space, pose.x, pose.y, pose.z,
                    pose.heading, pose.flags, pose.moves);
            }
            for (const coop::AttackReport& attack : attacks)
                if (attack.playerId == m_who)
                    std::fprintf(m_file, "A %u %u %u\n", ms, attack.shots, attack.reload ? 1u : 0u);
            if (coop::IsDue(now, m_nextNote))
            {
                m_nextNote = now + 10000;
                std::fflush(m_file);
                LOG_INFO("Recorded %u s so far", ms / 1000);
            }
            m_length = ms;
        }

        void Close()
        {
            if (!m_file)
                return;
            std::fclose(m_file);
            m_file = nullptr;
            LOG_INFO("Saved %u s of recording to %s", m_length / 1000, m_path.c_str());
        }

    private:
        FILE* m_file = nullptr;
        std::string m_path;
        int m_who = -1;
        uint32_t m_start = 0, m_length = 0, m_nextNote = 0;
        uint32_t m_gearChanges = 0;
        coop::Pose m_last;
    };

    class Replayer
    {
    public:
        explicit Replayer(bool here) : m_here(here) {}

        bool Load(const std::string& path)
        {
            FILE* f = nullptr;
            if (fopen_s(&f, path.c_str(), "r") != 0 || !f)
            {
                LOG_ERROR("Can't open the recording %s", path.c_str());
                return false;
            }
            char line[1024];
            size_t lineNo = 1;
            bool ok = std::fgets(line, sizeof line, f) && std::strncmp(line, kRecordingHeader, std::strlen(kRecordingHeader)) == 0;
            uint32_t lastMs = 0;
            bool hasPose = false;
            while (ok && std::fgets(line, sizeof line, f))
            {
                ++lineNo;
                ok = ParseLine(line, lastMs);
                if (ok)
                {
                    lastMs = m_steps.back().ms;
                    hasPose = hasPose || m_steps.back().kind == 'P';
                    ok = m_steps.size() <= kMaxSteps;
                }
            }
            std::fclose(f);
            if (!ok || !hasPose)
            {
                LOG_ERROR("The recording %s is damaged (line %zu); not playing it", path.c_str(), lineNo);
                m_steps.clear();
                return false;
            }
            LOG_INFO("Loaded %zu steps (%u s) from %s", m_steps.size(), lastMs / 1000, path.c_str());
            return true;
        }

        void Update(coop::Coop& coop, uint32_t now)
        {
            if (m_steps.empty() || !coop.InGame())
                return;
            if (!m_running)
            {
                coop::Pose them;
                if (m_here && !SeeSomeone(coop, now, them))
                    return;
                Restart(now, them);
            }
            uint32_t t = now - m_t0;
            for (; m_next < m_steps.size() && m_steps[m_next].ms <= t; ++m_next)
            {
                const Step& s = m_steps[m_next];
                if (s.kind == 'P')
                    m_pose = s.pose;
                else if (s.kind == 'G')
                    m_gear = s.gear;
                else
                    coop.Attack(s.shots, false, s.reload);
            }
            coop::Pose out = m_pose;
            if (m_here && out.space == m_steps[m_first].pose.space)
            {
                out.x += m_dx;
                out.y += m_dy;
                out.z += m_dz;
                out.space = m_space;
            }
            coop.SetMyPose(out);
            coop.SetMyGear(m_gear);
            if (m_next == m_steps.size())
            {
                m_running = false;
                LOG_INFO("Replay finished; starting again");
            }
        }

    private:
        static constexpr size_t kMaxSteps = 2000000;

        struct Step
        {
            char kind;
            uint32_t ms;
            coop::Pose pose;
            std::vector<uint32_t> gear;
            uint8_t shots = 0;
            bool reload = false;
        };

        bool ParseLine(const char* line, uint32_t lastMs)
        {
            if (!std::strchr(line, '\n') && std::strlen(line) >= 1000)
                return false;
            Step s{};
            int used = 0;
            if (line[0] == 'P')
            {
                unsigned flags = 0, moves = 0;
                int got = sscanf_s(line, "P %u %X %f %f %f %f %u %X", &s.ms, &s.pose.space, &s.pose.x, &s.pose.y,
                    &s.pose.z, &s.pose.heading, &flags, &moves);
                if (got != 7 && got != 8)
                    return false;
                s.pose.moves = static_cast<uint16_t>(moves);
                for (float v : {s.pose.x, s.pose.y, s.pose.z, s.pose.heading})
                    if (!std::isfinite(v) || std::fabs(v) > 1e7f)
                        return false;
                if (flags & ~coop::Pose::kKnownFlags)
                    return false;
                s.pose.flags = static_cast<uint8_t>(flags);
            }
            else if (line[0] == 'G')
            {
                unsigned count = 0;
                if (sscanf_s(line, "G %u %u%n", &s.ms, &count, &used) != 2 || count > net::kMaxGearItems)
                    return false;
                const char* p = line + used;
                for (unsigned i = 0; i < count; ++i)
                {
                    uint32_t item = 0;
                    if (sscanf_s(p, " %X%n", &item, &used) != 1)
                        return false;
                    s.gear.push_back(item);
                    p += used;
                }
            }
            else if (line[0] == 'A')
            {
                unsigned shots = 0, reload = 0;
                int got = sscanf_s(line, "A %u %u %u", &s.ms, &shots, &reload);
                if (got < 2 || reload > 1 || shots > net::kMaxShots || (shots < 1 && !reload))
                    return false;
                s.shots = static_cast<uint8_t>(shots);
                s.reload = reload == 1;
            }
            else
                return false;
            if (s.ms < lastMs)
                return false;
            s.kind = line[0];
            m_steps.push_back(std::move(s));
            return true;
        }

        static bool SeeSomeone(const coop::Coop& coop, uint32_t now, coop::Pose& out)
        {
            for (auto& [_, remote] : coop.Remotes())
                if (remote.motion.Sample(now, out))
                    return true;
            return false;
        }

        void Restart(uint32_t now, const coop::Pose& them)
        {
            m_t0 = now;
            m_next = 0;
            m_running = true;
            m_first = 0;
            while (m_steps[m_first].kind != 'P')
                ++m_first;
            const coop::Pose& start = m_steps[m_first].pose;
            m_dx = them.x - start.x;
            m_dy = them.y - start.y;
            m_dz = them.z - start.z;
            m_space = them.space;
            if (m_loops++ == 0)
                LOG_INFO("Replaying%s", m_here ? ", starting where you stand" : " in the recorded places");
        }

        bool m_here;
        std::vector<Step> m_steps;
        size_t m_next = 0, m_first = 0;
        uint32_t m_t0 = 0, m_loops = 0;
        bool m_running = false;
        coop::Pose m_pose;
        std::vector<uint32_t> m_gear;
        float m_dx = 0, m_dy = 0, m_dz = 0;
        uint32_t m_space = 0;
    };

    // FNVVR-Coop-Compat: npcsit=<x>,<y>,<z>[,<heading>] for npc=<ref id>: the NPC stands 150 units beside that place
    // for 20 s, then sits there (the place of the NPC while it sits in the host's game) for 40 s, and again
    struct SeatTurns
    {
        bool on = false;
        float x = 0, y = 0, z = 0, heading = 0;
        static constexpr uint32_t kStandMs = 20000, kSitMs = 40000;
        static constexpr float kBeside = 150;
    };

    class FakeNpcs
    {
    public:
        FakeNpcs(uint32_t count, bool cycle, uint32_t real, const SeatTurns& seat = {})
            : m_count(count), m_cycle(cycle), m_real(real), m_seat(seat) {}
        void Update(coop::Coop& coop, uint32_t now)
        {
            if ((!m_count && !m_real) || coop.GetRole() != coop::Role::Host)
                return;
            coop::Pose them;
            bool found = false;
            for (auto& [_, remote] : coop.Remotes())
                found = found || remote.motion.Sample(now, them);
            if (!found)
                return;
            if (m_real && !m_realState.ref)
            {
                m_realState = {m_real, them.x + 300, them.y, them.z, 0, 0, 0, 100, 100, 0, 0, m_realBase};
                if (m_seat.on)
                    m_seatFrom = now;
                LOG_INFO("Sharing NPC %08X (from the game's files), %s", m_real,
                    m_seat.on ? "standing beside its seat and sitting there by turns" : "standing still");
            }
            if (m_realState.ref && m_seat.on)
            {
                bool sits = (now - m_seatFrom) % (SeatTurns::kStandMs + SeatTurns::kSitMs) >= SeatTurns::kStandMs;
                m_realState.x = m_seat.x + (sits ? 0 : SeatTurns::kBeside);
                m_realState.y = m_seat.y;
                m_realState.z = m_seat.z;
                m_realState.heading = m_seat.heading;
                m_realState.flags = sits ? net::kNpcSitting : 0;
                if (sits != m_seatSits || !m_seatSaid)
                    LOG_INFO("Now NPC %08X %s", m_real, sits ? "sits at its seat" : "stands beside its seat");
                m_seatSits = sits;
                m_seatSaid = true;
            }
            if (m_cycle && m_npcs.size() == m_count && coop::IsDue(now, m_cycleAt))
            {
                LOG_INFO("Dropping the %zu NPCs; making them again", m_npcs.size());
                m_npcs.clear();
            }
            if (m_npcs.size() < m_count && coop::IsDue(now, m_nextAddAt))
            {
                m_nextAddAt = now + 250;
                uint32_t i = m_serial++;
                float angle = 0.9f * static_cast<float>(i), distance = 400.0f + static_cast<float>(i % 5) * 120.0f;
                net::NpcState n{0xFF100000 + i, them.x + std::cos(angle) * distance,
                    them.y + std::sin(angle) * distance, them.z, angle, 0, 0, 50, 50, 0, kShotgun, kLvlPowderGanger};
                m_npcs.push_back(n);
                LOG_INFO("Sharing NPC %08X (%zu of %u)", n.ref, m_npcs.size(), m_count);
                if (m_npcs.size() == m_count)
                    m_cycleAt = now + 10000;
            }
            std::vector<net::NpcState> npcs = m_npcs;
            if (m_realState.ref)
                npcs.push_back(m_realState);
            coop.SetNpcs(them.space, std::move(npcs));
            for (const net::NpcState& n : m_npcs)
                coop.SetNpcGear(n.ref, {{kHockeyMask, 60}, {kJumpsuit, 80}});
        }

        void SetRealBase(uint32_t base) { m_realBase = base; }

    private:
        static constexpr uint32_t kLvlPowderGanger = 0x0015F315, kShotgun = 0x000E393B;
        static constexpr uint32_t kHockeyMask = 0x00033598, kJumpsuit = 0x00153A0E;
        uint32_t m_count;
        bool m_cycle;
        uint32_t m_real;
        uint32_t m_realBase = 0; // npcbase=: the base sent with npc= (as a real host does for placed refs)
        SeatTurns m_seat;
        uint32_t m_seatFrom = 0;
        bool m_seatSits = false, m_seatSaid = false;
        net::NpcState m_realState{};
        std::vector<net::NpcState> m_npcs;
        uint32_t m_serial = 1, m_nextAddAt = 0, m_cycleAt = 0;
    };

    int Usage()
    {
        std::printf("usage:\n  fakefriend join [address] [port] [name] [hit=<ref id>] [still] [down] [revive] [attack] [far]\n"
            "  fakefriend host [port] [name] [hurt] [still] [down] [revive] [attack] [far] [npcs=<count> [cycle]]\n"
            "      [npc=<ref id> [npcbase=<base id>] [npcsit=<x>,<y>,<z>[,<heading degrees>]]]\n"
            "      npcsit: that NPC stands 150 units beside the place for 20 s, then sits there for 40 s, and again\n"
            "  either can add: record=<file>, replay=<file> [here], lag=<ping>[,<jitter>[,<lost %%>]]\n"
            "  still: stands a couple of steps in front of the other player, facing them (far: 2500 units ahead)\n"
            "  arm sync (stands facing the other player): arms (a series of arm and head poses) or mirror (the other\n"
            "      player's arms back, as a mirror image)\n"
            "  level=<number>: tells the others this level, for the level catch-up\n"
            "  looks: savelooks=<file> keeps the other player's looks, looks=<file> wears them\n"
            "  sneak: stands still and takes turns standing and sneaking (12 s each), with arms or mirror too (mirror\n"
            "      also sneaks while the other player sneaks)\n"
            "  talk [talknpc=<ref id>]: every 15 s a chosen dialogue line (short and long by turns) and its answer,\n"
            "      as a player talking (to that NPC) sends them; logs the ticks and the chosen lines it gets;\n"
            "      talkline=<topic>,<info>,<response>,<text> answers with that line of the game (said with its voice)\n");
        return 1;
    }
}

int main(int argc, char** argv)
{
    uint32_t hitTarget = 0;
    bool hurt = false;
    bool still = false;
    bool goDown = false;
    bool revive = false;
    bool heal = false;
    bool attack = false;
    bool startFar = false;
    bool here = false;
    uint32_t npcCount = 0;
    bool npcCycle = false;
    uint32_t npcReal = 0;
    uint32_t npcBase = 0;
    SeatTurns npcSeat;
    bool armShow = false, armMirror = false, sneakCycle = false;
    bool talking = false;
    uint32_t talkNpc = 0;
    talk::Answer talkAnswer;
    int myLevel = 0;
    const char* saveLooksTo = nullptr;
    const char* looksFrom = nullptr;
    const char* recordTo = nullptr;
    const char* replayFrom = nullptr;
    net::FakeLag lag;
    std::vector<char*> args;
    for (int i = 0; i < argc; ++i)
    {
        if (std::strcmp(argv[i], "hurt") == 0)
            hurt = true;
        else if (std::strcmp(argv[i], "still") == 0)
            still = true;
        else if (std::strcmp(argv[i], "down") == 0)
            goDown = true;
        else if (std::strcmp(argv[i], "revive") == 0)
            revive = true;
        else if (std::strcmp(argv[i], "heal") == 0)
            heal = true;
        else if (std::strcmp(argv[i], "attack") == 0)
            attack = true;
        else if (std::strcmp(argv[i], "far") == 0)
            startFar = true;
        else if (std::strncmp(argv[i], "hit=", 4) == 0)
            hitTarget = std::strtoul(argv[i] + 4, nullptr, 16);
        else if (std::strcmp(argv[i], "here") == 0)
            here = true;
        else if (std::strncmp(argv[i], "npcs=", 5) == 0)
        {
            int count = std::atoi(argv[i] + 5);
            npcCount = static_cast<uint32_t>(count < 0 ? 0 : count > 40 ? 40 : count);
        }
        else if (std::strncmp(argv[i], "npc=", 4) == 0)
            npcReal = std::strtoul(argv[i] + 4, nullptr, 16);
        else if (std::strncmp(argv[i], "npcbase=", 8) == 0)
            npcBase = std::strtoul(argv[i] + 8, nullptr, 16);
        else if (std::strncmp(argv[i], "npcsit=", 7) == 0)
        {
            float degrees = 0;
            if (sscanf_s(argv[i] + 7, "%f,%f,%f,%f", &npcSeat.x, &npcSeat.y, &npcSeat.z, &degrees) < 3)
                return Usage();
            npcSeat.heading = degrees * 3.14159265f / 180.0f;
            npcSeat.on = true;
        }
        else if (std::strcmp(argv[i], "cycle") == 0)
            npcCycle = true;
        else if (std::strcmp(argv[i], "arms") == 0)
            armShow = true;
        else if (std::strncmp(argv[i], "level=", 6) == 0)
            myLevel = std::atoi(argv[i] + 6);
        else if (std::strncmp(argv[i], "savelooks=", 10) == 0)
            saveLooksTo = argv[i] + 10;
        else if (std::strncmp(argv[i], "looks=", 6) == 0)
            looksFrom = argv[i] + 6;
        else if (std::strcmp(argv[i], "sneak") == 0)
            sneakCycle = true;
        else if (std::strcmp(argv[i], "mirror") == 0)
            armMirror = true;
        else if (std::strcmp(argv[i], "talk") == 0)
            talking = true;
        else if (std::strncmp(argv[i], "talknpc=", 8) == 0)
            talkNpc = std::strtoul(argv[i] + 8, nullptr, 16);
        else if (std::strncmp(argv[i], "talkline=", 9) == 0)
        {
            if (!talkAnswer.Parse(argv[i] + 9))
                return Usage();
        }
        else if (std::strncmp(argv[i], "record=", 7) == 0)
            recordTo = argv[i] + 7;
        else if (std::strncmp(argv[i], "replay=", 7) == 0)
            replayFrom = argv[i] + 7;
        else if (std::strncmp(argv[i], "lag=", 4) == 0)
        {
            if (sscanf_s(argv[i] + 4, "%u,%u,%u", &lag.pingMs, &lag.jitterMs, &lag.lossPercent) < 1 ||
                lag.pingMs > 5000 || lag.jitterMs > 5000 || lag.lossPercent > 100)
                return Usage();
        }
        else
            args.push_back(argv[i]);
    }
    argc = static_cast<int>(args.size());
    argv = args.data();
    if (argc < 2 || (recordTo && replayFrom) || (armShow && armMirror) || (npcSeat.on && !npcReal))
        return Usage();

    Log::EchoToConsole(true);
    SetConsoleCtrlHandler(OnCtrlC, TRUE);

    Recorder recorder;
    if (recordTo && !recorder.Open(NextToExe(recordTo)))
        return 1;
    Replayer replayer(here);
    if (replayFrom && !replayer.Load(NextToExe(replayFrom)))
        return 1;
    if (recordTo)
        still = true;

    net::PlayerLooks wornLooks;
    if (looksFrom)
    {
        if (!looks::Load(NextToExe(looksFrom), wornLooks))
        {
            LOG_ERROR("Can't read the looks %s", looksFrom);
            return 1;
        }
        LOG_INFO("Wearing %s's looks from %s", wornLooks.name.c_str(), looksFrom);
    }
    bool looksSaved = false;

    coop::Coop coop;
    coop.GetSession().SetFakeLag(lag);
    if (looksFrom)
        coop.SetMyLooks(wornLooks);
    bool started = false;
    if (std::strcmp(argv[1], "join") == 0)
    {
        std::string address = argc > 2 ? argv[2] : "127.0.0.1";
        uint16_t port = static_cast<uint16_t>(argc > 3 ? std::atoi(argv[3]) : 27960);
        std::string name = argc > 4 ? argv[4] : "FakeFriend";
        started = coop.Join(address, port, name);
    }
    else if (std::strcmp(argv[1], "host") == 0)
    {
        uint16_t port = static_cast<uint16_t>(argc > 2 ? std::atoi(argv[2]) : 27960);
        std::string name = argc > 3 ? argv[3] : "FakeHost";
        started = coop.Host(port, name);
    }
    else
        return Usage();

    if (!started)
    {
        LOG_ERROR("Couldn't start (port in use?)");
        return 1;
    }

    Walker walker(still, startFar, armShow || armMirror, sneakCycle, armMirror);
    arms::Show armShowing;
    arms::Mirror armMirroring;
    talk::Show talkShow(talkNpc, talkAnswer);
    FakeNpcs fakeNpcs(npcCount, npcCycle, npcReal, npcSeat);
    fakeNpcs.SetRealBase(npcBase);
    uint32_t nextHit = 0;
    uint32_t nextAttack = 0, attacks = 0;
    float health = heal ? 60.0f : 100.0f;
    std::map<uint8_t, int> heardLevels;
    uint32_t nextHeal = 0;
    int healsGiven = 0, healsBack = 0, healsTaken = 0;
    uint32_t downAt = GetTickCount() + 10000;
    std::map<uint8_t, uint32_t> sawDown;
    while (!g_quit)
    {
        coop.Update();
        uint32_t now = GetTickCount();
        std::vector<coop::AttackReport> attacksSeen = coop.TakeAttacks();
        for (const coop::AttackReport& a : attacksSeen)
            LOG_INFO("%s attacks (%u)", coop.NameOf(a.playerId).c_str(), a.shots);
        recorder.Update(coop, now, attacksSeen);
        fakeNpcs.Update(coop, now);
        if (health > 0 && replayFrom)
            replayer.Update(coop, now);
        else if (health > 0)
            walker.Update(coop, now);
        if (saveLooksTo && !looksSaved && !coop.Looks().empty())
        {
            const net::PlayerLooks& theirs = coop.Looks().begin()->second;
            looksSaved = looks::Save(NextToExe(saveLooksTo), theirs);
            LOG_INFO("%s %s's looks to %s", looksSaved ? "Saved" : "Couldn't save", theirs.name.c_str(), saveLooksTo);
            saveLooksTo = nullptr;  // tried once
        }
        if (armShow && health > 0)
            armShowing.Update(coop, now);
        else if (armMirror && health > 0)
            armMirroring.Update(coop, now);
        else if (armShow || armMirror)
            coop.SetMyArms(nullptr);
        if (talking)
            talkShow.Update(coop, now);
        if (goDown && coop.InGame() && coop::IsDue(now, downAt))
        {
            goDown = false;
            health = 0;
            LOG_INFO("Going down");
        }
        if (coop.TakeRevived())
        {
            health = 30;
            LOG_INFO("Revived! Health 30 / 100");
        }
        net::GameOver over;
        if (coop.TakeGameOver(over))
        {
            LOG_INFO("Game over (%s); back to full health as if reloaded",
                over.reason == net::GameOverReason::BledOut ? "someone bled out" : "everyone is down");
            health = 100;
        }
        for (auto& [id, remote] : coop.Remotes())
        {
            if (!remote.Downed())
            {
                sawDown.erase(id);
                continue;
            }
            auto it = sawDown.emplace(id, now).first;
            if (revive && health > 0 && now - it->second >= 3000)
            {
                LOG_INFO("Reviving %s", remote.name.c_str());
                coop.Revive(id);
                it->second = now;
            }
        }
        if (heal && coop.InGame() && health > 0 && coop::IsDue(now, nextHeal))
        {
            nextHeal = now + 5000;
            for (auto& [id, remote] : coop.Remotes())
                if (!remote.Downed() && remote.maxHealth > 0 && remote.health < remote.maxHealth)
                {
                    coop.GiveHeal(id, coop::kStimpak, 50, false);
                    LOG_INFO("Gave %s a Stimpak (%d given; health was %.1f / %.1f)", remote.name.c_str(), ++healsGiven,
                        remote.health, remote.maxHealth);
                    break;
                }
        }
        uint32_t back = 0;
        while (coop.TakeHealRefund(back))
            LOG_INFO("A Stimpak came back (%d back so far)", ++healsBack);
        net::HealAlly healed;
        while (coop.TakeHeal(healed))
        {
            float amount = coop::HealAmount(healed.item, healed.medicine, healed.fastMetabolism);
            health = health + amount > 100 ? 100 : health + amount;
            LOG_INFO("%s healed us by %.1f (Medicine %u, heal %d, number %u): health %.1f / 100",
                coop.NameOf(healed.giver).c_str(), amount, healed.medicine, ++healsTaken, healed.seq, health);
        }
        if (attack && coop.InGame() && health > 0 && coop::IsDue(now, nextAttack))
        {
            nextAttack = now + 2000;
            uint8_t shots = ++attacks % 3 == 0 ? 3 : 1;
            coop.Attack(shots);
            LOG_INFO("Attack (%u)", shots);
        }
        if (hitTarget && coop.GetFriendState() == coop::FriendState::Joined && coop::IsDue(now, nextHit))
        {
            nextHit = now + 2000;
            coop.ReportHit(hitTarget, 10);
            LOG_INFO("Hit %08X for 10", hitTarget);
        }
        if (hurt && coop.GetRole() == coop::Role::Host && coop::IsDue(now, nextHit))
        {
            nextHit = now + 3000;
            for (auto& [id, remote] : coop.Remotes())
            {
                coop.DamagePlayer(id, 5);
                LOG_INFO("Hurt %s for 5 (health was %.1f)", remote.name.c_str(), remote.health);
            }
        }
        if (float damage = coop.TakeDamage(); damage > 0 && health > 0)
        {
            health = health > damage ? health - damage : 0;
            LOG_INFO("Took %.1f damage, health %.1f / 100%s", damage, health, health > 0 ? "" : ": down");
        }
        coop.SetMyHealth(health, 100);
        coop.SetMyLevel(myLevel);
        for (auto& [id, remote] : coop.Remotes())
            if (remote.level && heardLevels[id] != remote.level)
            {
                heardLevels[id] = remote.level;
                LOG_INFO("%s has level %d", remote.name.c_str(), remote.level);
            }
        for (const coop::HitReport& hit : coop.TakeHits())
            LOG_INFO("Player %u hit %08X for %.1f", hit.playerId, hit.targetRef, hit.damage);
        for (const net::PlayerCommand& c : coop.TakePlayerCommands())
            LOG_INFO("Scripted: the host's command %u (%08X %08X)", static_cast<unsigned>(c.kind), c.form, c.ref);
        if (coop.GetRole() == coop::Role::Friend &&
            (coop.GetFriendState() == coop::FriendState::Rejected ||
             coop.GetFriendState() == coop::FriendState::Disconnected))
            break;
        Sleep(16);
    }
    recorder.Close();
    coop.Stop();
    return 0;
}
