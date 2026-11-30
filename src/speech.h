// New Vegas Co-op by Zyrcxies (https://github.com/Zyrcxies/NewVegasCoop). Reusing this code? See LICENSE: credit and the same license are required.
// Modified in FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat): lines rendered ahead and started at a
// given time (chosen dialogue lines read aloud, docs/behaviour.md).

#pragma once

#include "coop/chat.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

class Speech
{
public:
    ~Speech();
    void Say(const std::string& text, uint8_t who, const coop::VoiceStyle& style, float volume, float pan);
    float Level(uint8_t who);

    // FNVVR-Coop-Compat: a line rendered ahead (Prepare; 0 when Windows' speech isn't there), then started at a
    // tick (GetTickCount). With catchUp, a late start skips what would already have been said. A line longer than
    // maxMs is said faster (up to coop::kMaxSpeechRateBoost steps) and cut with a short fade at maxMs.
    struct Status
    {
        bool known = false;     // the id is still kept
        bool ready = false;     // rendered: lengthMs is the length as it will be played
        bool failed = false;    // couldn't be rendered
        bool started = false;   // playing began at startedAt, skippedMs of it skipped
        bool finished = false;  // played, stopped or dropped
        uint32_t lengthMs = 0, startedAt = 0, skippedMs = 0;
        int rateBoost = 0;
        bool cut = false;
    };
    uint32_t Prepare(const std::string& text, const coop::VoiceStyle& style, uint32_t maxMs);
    Status Query(uint32_t id);
    void PlayAt(uint32_t id, uint32_t startTick, bool catchUp, float volume, float pan, uint8_t who);
    void Stop(uint32_t id, uint32_t fadeMs);
    void Release(uint32_t id);

private:
    struct Line { std::string text; uint8_t who; coop::VoiceStyle style; float volume, pan; };
    struct Sounding { uint8_t who; std::vector<int16_t> samples; unsigned long start; };
    std::vector<Sounding> m_sounding;
    void Run();
    void StartThread();

    // FNVVR-Coop-Compat: lines rendered ahead, at most a few (the oldest goes)
    struct Prepared
    {
        uint32_t id = 0;
        std::string text;
        coop::VoiceStyle style;
        uint32_t maxMs = 0;
        bool rendering = false;
        Status status;
        std::vector<int16_t> mono;
        bool play = false, catchUp = false, stop = false;
        uint32_t startTick = 0, fadeMs = 0, doneAt = 0;
        float volume = 1, pan = 0;
        uint8_t who = 0;
    };
    Prepared* Find(uint32_t id);
    std::deque<Prepared> m_prepared;
    uint32_t m_nextId = 1;
    std::atomic<bool> m_unavailable{false};
    bool m_poke = false;

    std::mutex m_mutex;
    std::condition_variable m_wake;
    std::deque<Line> m_lines;
    bool m_stop = false;
    std::thread m_thread;
};
