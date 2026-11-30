// New Vegas Co-op by Zyrcxies (https://github.com/Zyrcxies/NewVegasCoop). Reusing this code? See LICENSE: credit and the same license are required.
// Modified in FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat): chosen dialogue lines read aloud
// (SpokenChoice, SpeechRateBoost, TrimSilence, CutAt, FadeOutFrom).

#include "coop/chat.h"

#include <cmath>
#include <cstdlib>

namespace coop
{
    std::string CleanChat(std::string_view text)
    {
        std::string out;
        for (char c : text)
        {
            auto u = static_cast<unsigned char>(c);
            if (u == '\t')
                u = ' ';
            if (u < 0x20 || u > 0x7E)
                continue;
            if (u == '&')
                u = '+';
            else if (u == '<')
                u = '(';
            else if (u == '>')
                u = ')';
            if (u == ' ' && (out.empty() || out.back() == ' '))
                continue;
            if (out.size() >= kMaxChatLength)
                break;
            out.push_back(static_cast<char>(u));
        }
        while (!out.empty() && out.back() == ' ')
            out.pop_back();
        return out;
    }

    SpeechMix MixSpeech(float dx, float dy, float dz, float heading)
    {
        SpeechMix mix;
        float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (distance >= kSpeechSilentRange)
            return SpeechMix{0, 0};
        if (distance > kSpeechFullRange)
            mix.volume = 1 - (distance - kSpeechFullRange) / (kSpeechSilentRange - kSpeechFullRange);
        float flat = std::sqrt(dx * dx + dy * dy);
        if (flat > 1)
            mix.pan = std::sin(std::atan2(dx, dy) - heading);
        return mix;
    }

    // FNVVR-Coop-Compat: chosen dialogue lines read aloud
    std::string SpokenChoice(std::string_view prompt)
    {
        std::string out;
        int square = 0, curly = 0;
        for (char c : prompt)
        {
            auto u = static_cast<unsigned char>(c);
            if (u == '[' || u == '{')
            {
                (u == '[' ? square : curly)++;
                continue;
            }
            if ((u == ']' && square > 0) || (u == '}' && curly > 0))
            {
                (u == ']' ? square : curly)--;
                continue;
            }
            if (square > 0 || curly > 0)
                continue;
            if (u < 0x20 || u == 0x7F)
                u = ' ';
            if (u == ' ' && (out.empty() || out.back() == ' '))
                continue;
            if (out.size() >= kMaxSpokenChoice)
                break;
            out.push_back(static_cast<char>(u));
        }
        while (!out.empty() && out.back() == ' ')
            out.pop_back();
        return out;
    }

    bool IsChosenReply(std::string_view chosen, std::string_view reply)
    {
        return !chosen.empty() && SpokenChoice(reply) == chosen;
    }

    int SpeechRateBoost(uint32_t lengthMs, uint32_t maxMs)
    {
        // Windows' voices speak about 12 % faster for each step of their rate (10 steps: about three times)
        if (maxMs == 0 || lengthMs <= maxMs)
            return 0;
        int steps = static_cast<int>(std::ceil(std::log(static_cast<double>(lengthMs) / maxMs) / std::log(1.116)));
        return steps < 1 ? 1 : steps > kMaxSpeechRateBoost ? kMaxSpeechRateBoost : steps;
    }

    void TrimSilence(std::vector<int16_t>& mono, uint32_t rate)
    {
        constexpr int kQuiet = 300;
        const size_t keep = rate / 50;  // 20 ms
        size_t first = 0, last = mono.size();
        while (first < last && std::abs(mono[first]) < kQuiet)
            ++first;
        while (last > first && std::abs(mono[last - 1]) < kQuiet)
            --last;
        if (first >= last)
            return;
        first = first > keep ? first - keep : 0;
        last = last + keep < mono.size() ? last + keep : mono.size();
        mono.erase(mono.begin() + static_cast<ptrdiff_t>(last), mono.end());
        mono.erase(mono.begin(), mono.begin() + static_cast<ptrdiff_t>(first));
    }

    bool CutAt(std::vector<int16_t>& mono, uint32_t rate, uint32_t maxMs)
    {
        size_t most = static_cast<size_t>(maxMs) * rate / 1000;
        if (!maxMs || mono.size() <= most)
            return false;
        mono.resize(most);
        size_t fade = static_cast<size_t>(kSpeechCutFadeMs) * rate / 1000;
        if (fade > most)
            fade = most;
        for (size_t i = 0; i < fade; ++i)
            mono[most - 1 - i] = static_cast<int16_t>(mono[most - 1 - i] * static_cast<float>(i) / fade);
        return true;
    }

    void FadeOutFrom(std::vector<int16_t>& samples, size_t channels, size_t from, size_t fade)
    {
        if (!channels)
            return;
        size_t frames = samples.size() / channels;
        for (size_t f = from; f < frames; ++f)
        {
            float gain = f - from < fade ? static_cast<float>(fade - (f - from)) / static_cast<float>(fade + 1) : 0.f;
            for (size_t c = 0; c < channels; ++c)
                samples[f * channels + c] = static_cast<int16_t>(samples[f * channels + c] * gain);
        }
    }

    bool VoiceStyle::Valid() const
    {
        return voice <= 1 && variant <= 3 && pitch >= -10 && pitch <= 10 && speed >= -10 && speed <= 10 &&
            effect < static_cast<uint8_t>(VoiceEffect::Count);
    }

    namespace
    {
        struct LowPass
        {
            float a, y = 0;
            LowPass(float hz, float rate) : a(1 - std::exp(-6.2831853f * hz / rate)) {}
            float operator()(float x) { return y += a * (x - y); }
        };
        struct HighPass
        {
            LowPass low;
            HighPass(float hz, float rate) : low(hz, rate) {}
            float operator()(float x) { return x - low(x); }
        };

        int16_t Clamp(float x)
        {
            return static_cast<int16_t>(x > 32767 ? 32767 : x < -32768 ? -32768 : x);
        }
    }

    void ApplyVoiceEffect(std::vector<int16_t>& samples, uint32_t rate, VoiceEffect effect)
    {
        if (samples.empty() || rate == 0)
            return;
        float r = static_cast<float>(rate);
        switch (effect)
        {
        case VoiceEffect::Radio:
        {
            HighPass high(300, r);
            LowPass low1(3000, r), low2(3000, r);
            uint32_t noise = 12345;
            for (int16_t& s : samples)
            {
                float x = low2(low1(high(static_cast<float>(s)))) * 2.2f;
                x = 26000 * std::tanh(x / 26000);
                noise = noise * 1664525u + 1013904223u;
                x += static_cast<float>(static_cast<int32_t>(noise >> 16) - 32768) * 0.03f;
                s = Clamp(x);
            }
            break;
        }
        case VoiceEffect::Robot:
        {
            size_t delay = static_cast<size_t>(r * 0.006f);
            std::vector<float> out(samples.size());
            for (size_t i = 0; i < samples.size(); ++i)
            {
                float t = static_cast<float>(i) / r;
                float x = static_cast<float>(samples[i]) * (0.35f + 0.65f * std::sin(6.2831853f * 55 * t));
                if (i >= delay)
                    x += out[i - delay] * 0.55f;
                out[i] = x;
            }
            for (size_t i = 0; i < samples.size(); ++i)
                samples[i] = Clamp(out[i] * 0.8f);
            break;
        }
        case VoiceEffect::Echo:
        {
            size_t delay = static_cast<size_t>(r * 0.22f);
            size_t length = samples.size();
            std::vector<float> out(length + delay * 2, 0.0f);
            for (size_t i = 0; i < length; ++i)
            {
                float x = static_cast<float>(samples[i]);
                out[i] += x * 0.8f;
                out[i + delay] += x * 0.4f;
                out[i + delay * 2] += x * 0.18f;
            }
            samples.resize(out.size());
            for (size_t i = 0; i < out.size(); ++i)
                samples[i] = Clamp(out[i]);
            break;
        }
        case VoiceEffect::Megaphone:
        {
            HighPass high(500, r);
            LowPass low(3500, r);
            for (int16_t& s : samples)
            {
                float x = low(high(static_cast<float>(s))) * 5;
                s = Clamp(24000 * std::tanh(x / 12000));
            }
            break;
        }
        default:
            break;
        }
    }

    ChatDraft::Done ChatDraft::Type(unsigned char c)
    {
        if (c == '\r' || c == '\n')
            return Done::Send;
        if (c == 0x1B)
        {
            m_text.clear();
            return Done::Cancel;
        }
        if (c == '\b')
        {
            if (!m_text.empty())
                m_text.pop_back();
        }
        else if (c >= 0x20 && c <= 0x7E && m_text.size() < kMaxChatLength)
            m_text.push_back(static_cast<char>(c));
        return Done::No;
    }

    std::string ChatDraft::Take()
    {
        std::string text = std::move(m_text);
        m_text.clear();
        return text;
    }

    bool ChatLimiter::Allow(uint32_t now)
    {
        if (m_count == 0 || now - m_windowStart >= kChatWindowMs)
        {
            m_windowStart = now;
            m_count = 0;
        }
        if (m_count >= kChatLinesPerWindow)
            return false;
        ++m_count;
        return true;
    }
}
