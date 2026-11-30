// New Vegas Co-op by Zyrcxies (https://github.com/Zyrcxies/NewVegasCoop). Reusing this code? See LICENSE: credit and the same license are required.
// Modified in FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat): lines rendered ahead and started at a
// given time, with a skip, a fade out and a cut for long ones (chosen dialogue lines read aloud, docs/behaviour.md).

#include "speech.h"

#include "log.h"

#include <windows.h>
#include <mmsystem.h>
#include <sapi.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <utility>
#include <vector>

#pragma comment(lib, "sapi.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "winmm.lib")

namespace
{
    constexpr size_t kMaxWaiting = 6;
    constexpr size_t kMaxPlaying = 8;
    constexpr DWORD kRate = 22050;
    constexpr size_t kMaxPrepared = 4;           // FNVVR-Coop-Compat
    constexpr uint32_t kKeepFinishedMs = 30000;  // FNVVR-Coop-Compat: finished lines can be asked about this long
    constexpr uint32_t kCutFadeMs = coop::kSpeechCutFadeMs;  // FNVVR-Coop-Compat

    uint32_t LengthMs(size_t samples) { return static_cast<uint32_t>(samples * 1000 / kRate); }

    template <typename T>
    struct Com
    {
        T* p = nullptr;
        ~Com() { if (p) p->Release(); }
        T* operator->() const { return p; }
        T** operator&() { return &p; }
    };

    struct Playing
    {
        HWAVEOUT out = nullptr;
        WAVEHDR header = {};
        std::vector<int16_t> samples;
    };

    bool Render(ISpVoice* voice, ISpObjectToken* token, int pitch, int speed, const std::string& text,
        std::vector<int16_t>& out)
    {
        Com<IStream> memory;
        Com<ISpStream> stream;
        if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &memory)) ||
            FAILED(CoCreateInstance(CLSID_SpStream, nullptr, CLSCTX_ALL, IID_ISpStream, reinterpret_cast<void**>(&stream))))
            return false;
        WAVEFORMATEX format = {WAVE_FORMAT_PCM, 1, kRate, kRate * 2, 2, 16, 0};
        if (FAILED(stream->SetBaseStream(memory.p, SPDFID_WaveFormatEx, &format)) || FAILED(voice->SetOutput(stream.p, TRUE)))
            return false;
        if (token)
            voice->SetVoice(token);
        voice->SetRate(speed);
        std::wstring xml = L"<pitch absmiddle=\"" + std::to_wstring(pitch) + L"\">";
        for (char c : text)
            if (c != '<' && c != '>' && c != '&')
                xml.push_back(static_cast<wchar_t>(static_cast<unsigned char>(c)));
        xml += L"</pitch>";
        HRESULT spoke = voice->Speak(xml.c_str(), SPF_IS_XML, nullptr);
        voice->SetOutput(nullptr, TRUE);
        if (FAILED(spoke))
            return false;
        HGLOBAL global = nullptr;
        STATSTG stat = {};
        if (FAILED(GetHGlobalFromStream(memory.p, &global)) || FAILED(memory->Stat(&stat, STATFLAG_NONAME)))
            return false;
        size_t bytes = static_cast<size_t>(stat.cbSize.QuadPart);
        if (bytes > 30u * kRate * 2)
            bytes = 30u * kRate * 2;
        const auto* data = static_cast<const int16_t*>(GlobalLock(global));
        if (!data)
            return false;
        out.assign(data, data + bytes / 2);
        GlobalUnlock(global);
        return !out.empty();
    }

    bool Play(const std::vector<int16_t>& mono, float volume, float pan, Playing& p)
    {
        float angle = (pan + 1) * 0.785398f;
        float left = volume * std::cos(angle), right = volume * std::sin(angle);
        p.samples.resize(mono.size() * 2);
        for (size_t i = 0; i < mono.size(); ++i)
        {
            p.samples[i * 2] = static_cast<int16_t>(mono[i] * left);
            p.samples[i * 2 + 1] = static_cast<int16_t>(mono[i] * right);
        }
        WAVEFORMATEX format = {WAVE_FORMAT_PCM, 2, kRate, kRate * 4, 4, 16, 0};
        if (waveOutOpen(&p.out, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR)
            return false;
        p.header.lpData = reinterpret_cast<LPSTR>(p.samples.data());
        p.header.dwBufferLength = static_cast<DWORD>(p.samples.size() * 2);
        if (waveOutPrepareHeader(p.out, &p.header, sizeof(p.header)) != MMSYSERR_NOERROR ||
            waveOutWrite(p.out, &p.header, sizeof(p.header)) != MMSYSERR_NOERROR)
        {
            waveOutClose(p.out);
            p.out = nullptr;
            return false;
        }
        return true;
    }

    // FNVVR-Coop-Compat: a short fade out before a line is stopped. The fade is written into the samples a little
    // ahead of where playing is (what Windows has taken already plays as it was), then the line plays into the
    // silence and is stopped. Not waveOutSetVolume: on Windows Vista and later it sets the volume of the whole
    // game's audio, and Windows remembers it.
    void FadeOut(Playing& p, uint32_t fadeMs)
    {
        constexpr uint32_t kLeadMs = 30;
        if (!fadeMs)
            return;
        MMTIME at = {};
        at.wType = TIME_SAMPLES;
        if (waveOutGetPosition(p.out, &at, sizeof(at)) != MMSYSERR_NOERROR)
            return;
        size_t frame;
        if (at.wType == TIME_SAMPLES)
            frame = at.u.sample;
        else if (at.wType == TIME_BYTES)
            frame = at.u.cb / 4;
        else
            return;
        size_t from = frame + static_cast<size_t>(kLeadMs) * kRate / 1000;
        if (from >= p.samples.size() / 2)
            return;
        coop::FadeOutFrom(p.samples, 2, from, static_cast<size_t>(fadeMs) * kRate / 1000);
        Sleep(kLeadMs + fadeMs);
    }

    void Finish(Playing& p)
    {
        waveOutReset(p.out);
        waveOutUnprepareHeader(p.out, &p.header, sizeof(p.header));
        waveOutClose(p.out);
        p.out = nullptr;
    }
}

Speech::~Speech()
{
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_stop = true;
    }
    m_wake.notify_all();
    if (m_thread.joinable())
        m_thread.detach();
}

void Speech::Say(const std::string& text, uint8_t who, const coop::VoiceStyle& style, float volume, float pan)
{
    if (text.empty() || volume <= 0)
        return;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        StartThread();
        if (m_lines.size() >= kMaxWaiting)
            m_lines.pop_front();
        m_lines.push_back({text, who, style.Valid() ? style : coop::VoiceStyle{}, volume > 1 ? 1 : volume,
            pan < -1 ? -1 : pan > 1 ? 1 : pan});
    }
    m_wake.notify_one();
}

void Speech::StartThread()
{
    if (!m_thread.joinable())
        m_thread = std::thread(&Speech::Run, this);
}

// FNVVR-Coop-Compat: lines rendered ahead and started at a given time
Speech::Prepared* Speech::Find(uint32_t id)
{
    for (Prepared& p : m_prepared)
        if (p.id == id)
            return &p;
    return nullptr;
}

uint32_t Speech::Prepare(const std::string& text, const coop::VoiceStyle& style, uint32_t maxMs)
{
    if (text.empty() || m_unavailable)
        return 0;
    uint32_t id;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_unavailable)  // again under the lock: the speech thread may have just found it missing
            return 0;
        StartThread();
        while (m_prepared.size() >= kMaxPrepared)
            m_prepared.pop_front();
        id = m_nextId++;
        if (!m_nextId)
            m_nextId = 1;
        Prepared p;
        p.id = id;
        p.text = text;
        p.style = style.Valid() ? style : coop::VoiceStyle{};
        p.maxMs = maxMs;
        m_prepared.push_back(std::move(p));
        m_poke = true;
    }
    m_wake.notify_one();
    return id;
}

Speech::Status Speech::Query(uint32_t id)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    Prepared* p = Find(id);
    if (!p)
        return {};
    Status s = p->status;
    s.known = true;
    return s;
}

void Speech::PlayAt(uint32_t id, uint32_t startTick, bool catchUp, float volume, float pan, uint8_t who)
{
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        Prepared* p = Find(id);
        if (!p || p->play)
            return;
        p->play = true;
        p->startTick = startTick;
        p->catchUp = catchUp;
        p->volume = volume < 0 ? 0 : volume > 1 ? 1 : volume;
        p->pan = pan < -1 ? -1 : pan > 1 ? 1 : pan;
        p->who = who;
        m_poke = true;
    }
    m_wake.notify_one();
}

void Speech::Stop(uint32_t id, uint32_t fadeMs)
{
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        Prepared* p = Find(id);
        if (!p || p->stop)
            return;
        p->stop = true;
        p->fadeMs = fadeMs;
        m_poke = true;
    }
    m_wake.notify_one();
}

void Speech::Release(uint32_t id)
{
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        for (auto it = m_prepared.begin(); it != m_prepared.end(); ++it)
            if (it->id == id)
            {
                m_prepared.erase(it);
                break;
            }
        m_poke = true;
    }
    m_wake.notify_one();
}

float Speech::Level(uint8_t who)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    for (const Sounding& s : m_sounding)
    {
        if (s.who != who)
            continue;
        size_t at = static_cast<size_t>(GetTickCount() - s.start) * kRate / 1000;
        size_t window = kRate / 25;
        if (at >= s.samples.size())
            return 0;
        size_t end = at + window < s.samples.size() ? at + window : s.samples.size();
        float sum = 0;
        for (size_t i = at; i < end; ++i)
            sum += std::fabs(static_cast<float>(s.samples[i]));
        return sum / static_cast<float>(end - at);
    }
    return 0;
}

void Speech::Run()
{
    // FNVVR-Coop-Compat: without Windows' speech, lines rendered ahead fail at once (callers then don't wait)
    auto unavailable = [this] {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_unavailable = true;
        for (Prepared& p : m_prepared)
            if (!p.status.ready)
                p.status.failed = p.status.finished = true;
    };
    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)))
    {
        unavailable();
        return LOG_ERROR("Speech: Windows' COM didn't start; chat lines aren't read out loud");
    }
    {
        Com<ISpVoice> voice;
        Com<ISpObjectTokenCategory> category;
        std::vector<ISpObjectToken*> voices[2];
        if (FAILED(CoCreateInstance(CLSID_SpVoice, nullptr, CLSCTX_ALL, IID_ISpVoice, reinterpret_cast<void**>(&voice))))
        {
            LOG_ERROR("Speech: Windows' text-to-speech isn't there; chat lines aren't read out loud");
            unavailable();
            CoUninitialize();
            return;
        }
        if (SUCCEEDED(CoCreateInstance(CLSID_SpObjectTokenCategory, nullptr, CLSCTX_ALL, IID_ISpObjectTokenCategory,
                reinterpret_cast<void**>(&category))) &&
            SUCCEEDED(category->SetId(SPCAT_VOICES, FALSE)))
            for (int kind = 0; kind < 2; ++kind)
            {
                Com<IEnumSpObjectTokens> tokens;
                ULONG count = 0;
                if (SUCCEEDED(category->EnumTokens(kind ? L"Gender=Female" : L"Gender=Male", nullptr, &tokens)) &&
                    SUCCEEDED(tokens->GetCount(&count)))
                    for (ULONG i = 0; i < count && i < 16; ++i)
                    {
                        ISpObjectToken* token = nullptr;
                        if (SUCCEEDED(tokens->Item(i, &token)) && token)
                            voices[kind].push_back(token);
                    }
            }
        LOG_INFO("Speech: ready (Windows voices: %zu male, %zu female)", voices[0].size(), voices[1].size());

        auto render = [&](const std::string& text, const coop::VoiceStyle& style, int faster,
                          std::vector<int16_t>& mono) {
            const std::vector<ISpObjectToken*>& kind = !voices[style.voice].empty() ? voices[style.voice] :
                voices[!style.voice];
            ISpObjectToken* token = kind.empty() ? nullptr : kind[style.variant % kind.size()];
            int speed = std::clamp(style.speed + faster, -10, 10);
            if (!Render(voice.p, token, style.pitch, speed, text, mono))
                return false;
            coop::ApplyVoiceEffect(mono, kRate, static_cast<coop::VoiceEffect>(style.effect));
            return !mono.empty();
        };

        // id 0: a chat line; otherwise a line rendered ahead (FNVVR-Coop-Compat)
        struct Live { uint32_t id; std::unique_ptr<Playing> p; };
        std::vector<Live> playing;
        auto finished = [this](uint32_t id) {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (Prepared* p = Find(id))
            {
                p->status.finished = true;
                p->doneAt = GetTickCount();
            }
        };
        for (;;)
        {
            Line line;
            bool have = false;
            struct Start { uint32_t id; std::vector<int16_t> mono; size_t skip; float volume, pan; uint8_t who; };
            std::vector<Start> starts;
            std::vector<std::pair<uint32_t, uint32_t>> stops;
            uint32_t renderId = 0, renderMax = 0;
            std::string renderText;
            coop::VoiceStyle renderStyle;
            {
                std::unique_lock<std::mutex> lock(m_mutex);
                DWORD now = GetTickCount();
                uint32_t waitMs = 250;
                for (const Prepared& p : m_prepared)
                {
                    if (!p.status.ready && !p.status.failed && !p.status.finished && !p.rendering)
                        waitMs = 0;
                    if (p.play && p.status.ready && !p.status.started && !p.status.finished && !p.stop)
                    {
                        int32_t left = static_cast<int32_t>(p.startTick - now);
                        waitMs = left <= 0 ? 0 : (std::min)(waitMs, static_cast<uint32_t>(left));
                    }
                }
                for (const Live& l : playing)
                    if (l.id)
                        waitMs = (std::min)(waitMs, 50u);
                if (waitMs)
                    m_wake.wait_for(lock, std::chrono::milliseconds(waitMs),
                        [&] { return m_stop || !m_lines.empty() || m_poke; });
                m_poke = false;
                if (m_stop)
                    break;
                now = GetTickCount();
                have = !m_lines.empty();
                if (have)
                {
                    line = std::move(m_lines.front());
                    m_lines.pop_front();
                }
                for (Prepared& p : m_prepared)
                {
                    if (p.status.finished)
                        continue;
                    if (p.stop && !p.status.started)
                    {
                        p.status.finished = true;
                        p.doneAt = now;
                        p.mono = {};
                        continue;
                    }
                    if (!p.play || !p.status.ready || p.status.started ||
                        static_cast<int32_t>(now - p.startTick) < 0)
                        continue;
                    uint32_t late = now - p.startTick;
                    size_t skip = p.catchUp ? static_cast<size_t>(late) * kRate / 1000 : 0;
                    // a line that can't be played now (too many playing) is dropped without starting, so a held
                    // click doesn't wait for it; a late one with nothing left counts as said
                    bool room = playing.size() + starts.size() < kMaxPlaying;
                    p.status.started = room;
                    p.status.startedAt = now;
                    p.status.skippedMs = p.catchUp ? (std::min)(late, p.status.lengthMs) : 0;
                    if (skip >= p.mono.size() || !room)
                    {
                        p.status.finished = true;
                        p.doneAt = now;
                        p.mono = {};
                        continue;
                    }
                    starts.push_back({p.id, std::move(p.mono), skip, p.volume, p.pan, p.who});
                    p.mono = {};
                }
                for (const Live& l : playing)
                    if (l.id)
                    {
                        Prepared* p = Find(l.id);
                        if (!p || p->stop)
                            stops.push_back({l.id, p ? p->fadeMs : kCutFadeMs});
                    }
                // a line stopped before it was rendered isn't rendered anymore
                for (Prepared& p : m_prepared)
                    if (!p.status.ready && !p.status.failed && !p.status.finished && !p.rendering)
                    {
                        p.rendering = true;
                        renderId = p.id;
                        renderText = p.text;
                        renderStyle = p.style;
                        renderMax = p.maxMs;
                        break;
                    }
                for (auto it = m_prepared.begin(); it != m_prepared.end();)
                    if (it->status.finished && now - it->doneAt > kKeepFinishedMs)
                        it = m_prepared.erase(it);
                    else
                        ++it;
                for (size_t i = 0; i < m_sounding.size();)
                    if (now - m_sounding[i].start > m_sounding[i].samples.size() * 1000 / kRate + 500)
                        m_sounding.erase(m_sounding.begin() + i);
                    else
                        ++i;
            }
            for (const auto& [id, fadeMs] : stops)
                for (size_t i = 0; i < playing.size(); ++i)
                    if (playing[i].id == id)
                    {
                        FadeOut(*playing[i].p, fadeMs);
                        Finish(*playing[i].p);
                        playing.erase(playing.begin() + i);
                        finished(id);
                        break;
                    }
            for (size_t i = 0; i < playing.size();)
                if (playing[i].p->header.dwFlags & WHDR_DONE)
                {
                    Finish(*playing[i].p);
                    if (playing[i].id)
                        finished(playing[i].id);
                    playing.erase(playing.begin() + i);
                }
                else
                    ++i;
            for (Start& s : starts)
            {
                std::vector<int16_t> part(s.mono.begin() + static_cast<ptrdiff_t>(s.skip), s.mono.end());
                s.mono = {};
                auto p = std::make_unique<Playing>();
                if (!Play(part, s.volume, s.pan, *p))
                {
                    LOG_WARN("Speech: a dialogue line couldn't be played");
                    std::lock_guard<std::mutex> lock(m_mutex);
                    if (Prepared* d = Find(s.id))
                    {
                        // dropped, not started: a held click is given at once
                        d->status.started = false;
                        d->status.finished = true;
                        d->doneAt = GetTickCount();
                    }
                    continue;
                }
                playing.push_back({s.id, std::move(p)});
                std::lock_guard<std::mutex> lock(m_mutex);
                for (size_t i = 0; i < m_sounding.size();)
                    if (m_sounding[i].who == s.who)
                        m_sounding.erase(m_sounding.begin() + i);
                    else
                        ++i;
                m_sounding.push_back({s.who, std::move(part), GetTickCount()});
            }
            if (renderId)
            {
                std::vector<int16_t> mono;
                int boost = 0;
                bool cut = false;
                bool ok = render(renderText, renderStyle, 0, mono);
                if (ok)
                    coop::TrimSilence(mono, kRate);
                if (ok && renderMax)
                {
                    boost = coop::SpeechRateBoost(LengthMs(mono.size()), renderMax);
                    std::vector<int16_t> faster;
                    if (boost && render(renderText, renderStyle, boost, faster))
                    {
                        coop::TrimSilence(faster, kRate);
                        mono.swap(faster);
                    }
                    else
                        boost = 0;
                    cut = coop::CutAt(mono, kRate, renderMax);
                }
                std::lock_guard<std::mutex> lock(m_mutex);
                if (Prepared* p = Find(renderId))
                {
                    p->rendering = false;
                    p->status.rateBoost = boost;
                    p->status.cut = cut;
                    if (p->status.finished)
                        p->mono = {};  // stopped while it was rendered: its samples go
                    else if (ok)
                    {
                        p->status.lengthMs = LengthMs(mono.size());
                        p->mono = std::move(mono);
                        p->status.ready = true;
                    }
                    else
                    {
                        p->status.failed = p->status.finished = true;
                        p->doneAt = GetTickCount();
                        LOG_WARN("Speech: a dialogue line couldn't be said");
                    }
                }
            }
            if (!have)
                continue;
            if (playing.size() >= kMaxPlaying)
                continue;
            std::vector<int16_t> mono;
            auto p = std::make_unique<Playing>();
            bool said = render(line.text, line.style, 0, mono);
            if (said && Play(mono, line.volume, line.pan, *p))
            {
                playing.push_back({0, std::move(p)});
                std::lock_guard<std::mutex> lock(m_mutex);
                DWORD now = GetTickCount();
                for (size_t i = 0; i < m_sounding.size();)
                    if (m_sounding[i].who == line.who ||
                        now - m_sounding[i].start > m_sounding[i].samples.size() * 1000 / kRate + 500)
                        m_sounding.erase(m_sounding.begin() + i);
                    else
                        ++i;
                m_sounding.push_back({line.who, std::move(mono), now});
            }
            else
                LOG_WARN("Speech: a chat line couldn't be said");
        }
        for (auto& l : playing)
            Finish(*l.p);
        for (auto& kind : voices)
            for (ISpObjectToken* token : kind)
                token->Release();
    }
    CoUninitialize();
}
