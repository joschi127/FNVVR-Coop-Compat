// FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat), based on New Vegas Co-op by Zyrcxies
// (https://github.com/Zyrcxies/NewVegasCoop). Licence: see LICENSE (same licence as New Vegas Co-op).

#include "game/weather.h"

#include "coop/clock.h"
#include "game/addresses.h"
#include "game/game.h"
#include "log.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>

#include "nvse/GameForms.h"

namespace game
{
    namespace
    {
        constexpr uint32_t kLookEveryMs = 1000;
        constexpr uint32_t kResendEveryMs = 5000;
        constexpr uint32_t kApplyEveryMs = 2000;
        // The same weather is set again only after this long, in case the sky reports it late or the game refused it
        constexpr uint32_t kSameAgainMs = 15000;
        constexpr uint32_t kSkyFull = 3;  // skyMode outdoors (0 none, 1 interior, 2 sky dome only)
        // After our override was released for a save, it is set again no sooner than this (the save runs first)
        constexpr uint32_t kAfterSaveMs = 3000;
        constexpr size_t kMostRemembered = 16;

        struct SkyState
        {
            uint32_t weather = 0, from = 0;
            float percent = 0;
            bool outdoors = false;
        };

        const uint8_t* TheSky()
        {
            const uint8_t* sky = *reinterpret_cast<const uint8_t* const*>(addr::kSky);
            if (!sky || *reinterpret_cast<const uintptr_t*>(sky) != addr::kSkyVtable)
                return nullptr;
            return sky;
        }

        uint32_t FormIdAt(const uint8_t* sky, uint32_t offset)
        {
            const TESForm* form = *reinterpret_cast<const TESForm* const*>(sky + offset);
            return form ? form->refID : 0;
        }

        bool ReadSky(SkyState& out)
        {
            const uint8_t* sky = TheSky();
            if (!sky)
                return false;
            out.weather = FormIdAt(sky, addr::kSkyCurrWeather);
            out.percent = *reinterpret_cast<const float*>(sky + addr::kSkyWeatherPercent);
            out.outdoors = *reinterpret_cast<const uint32_t*>(sky + addr::kSkyMode) == kSkyFull;
            // The weather faded from counts only while the fade runs
            uint32_t from = FormIdAt(sky, addr::kSkyTransWeather);
            bool fading = from && from != out.weather && out.percent >= 0 && out.percent < 1.0f;
            out.from = fading ? from : 0;
            return true;
        }
    }

    void Weather::Update(coop::Coop& coop, uint32_t now, bool on, bool worldReady)
    {
        if (!worldReady)
            return;
        bool active = on && coop.InGame();
        if (m_override && (!active || coop.GetRole() != coop::Role::Friend))
            Release(!on ? "weather sync turned off" : "co-op ended");
        if (!active)
        {
            m_logged = m_pending = false;
            m_sentSpace = m_sentWeather = m_sentFrom = 0;
            return;
        }
        bool host = coop.GetRole() == coop::Role::Host;
        if (!m_logged)
        {
            m_logged = true;
            LOG_INFO("Weather sync: on (%s)", host ? "friends follow our weather" : "following the host's weather");
        }
        if (host)
            Send(coop, now);
        else
            Follow(coop, now);
    }

    void Weather::Send(coop::Coop& coop, uint32_t now)
    {
        if (!coop::IsDue(now, m_nextLook))
            return;
        m_nextLook = now + kLookEveryMs;
        SkyState sky;
        coop::Pose me;
        if (!ReadSky(sky) || !sky.outdoors || !sky.weather || !GetPose(Player(), me))
        {
            m_sentWeather = 0;  // indoors: nothing; sent at once when outside again
            return;
        }
        bool changed = me.space != m_sentSpace || sky.weather != m_sentWeather || sky.from != m_sentFrom;
        if (!changed && now - m_lastSent < kResendEveryMs)
            return;
        net::WeatherState w;
        w.space = me.space;
        w.weather = sky.weather;
        w.from = sky.from;
        w.percent = sky.percent < 0 ? 0 : sky.percent > 1 ? 1 : sky.percent;
        coop.SendWeather(w);
        m_lastSent = now;
        m_sentSpace = me.space;
        m_sentWeather = sky.weather;
        m_sentFrom = sky.from;
        LOG_DEBUG("Weather: sent %08X (from %08X at %.2f) in %08X%s", w.weather, w.from, w.percent, w.space,
            changed ? ", changed" : "");
    }

    void Weather::Follow(coop::Coop& coop, uint32_t now)
    {
        net::WeatherState heard;
        if (coop.TakeHostWeather(heard))
        {
            m_host = heard;
            m_pending = true;
        }
        if (!m_pending || !coop::IsDue(now, m_nextApply) || InLoadingScreen())
            return;
        SkyState sky;
        coop::Pose me;
        if (!ReadSky(sky) || !GetPose(Player(), me))
            return;
        m_pending = false;
        if (!sky.outdoors)
            return;  // indoors: the host's next message (within 5 s) sets it once we're outside
        if (me.space != m_host.space)
        {
            if (m_override)
                Release("the host is in another worldspace");
            return;
        }
        TESForm* form = LookupForm(m_host.weather);
        if (!form || form->typeID != kFormType_TESWeather)
        {
            static bool s_said = false;
            if (!s_said)
            {
                s_said = true;
                LOG_WARN("Weather: the host's weather %08X isn't a weather here; not followed", m_host.weather);
            }
            return;
        }
        if (sky.weather == m_host.weather)
            return;
        if (m_host.weather == m_applied && now - m_appliedAt < kSameAgainMs)
            return;
        bool along = m_host.from && sky.weather == m_host.from;
        char line[64];
        std::snprintf(line, sizeof(line), "%s %08X 1", along ? "SetWeather" : "ForceWeather", m_host.weather);
        bool ran = RunConsoleLine(line);
        m_nextApply = now + kApplyEveryMs;
        m_applied = m_host.weather;
        m_appliedAt = now;
        if (ran)
        {
            m_override = m_host.weather;
            if (std::find(m_setThisSession.begin(), m_setThisSession.end(), m_override) == m_setThisSession.end())
            {
                if (m_setThisSession.size() >= kMostRemembered)
                    m_setThisSession.erase(m_setThisSession.begin());
                m_setThisSession.push_back(m_override);
            }
        }
        LOG_INFO("Weather: %s the host's weather %08X (ours was %08X)%s", along ? "fading to" : "forced",
            m_host.weather, sky.weather, ran ? "" : "; the console didn't take it");
    }

    void Weather::Release(const char* why)
    {
        if (!m_override)
            return;
        uint32_t ours = m_override;
        m_override = 0;
        m_applied = 0;
        const uint8_t* sky = TheSky();
        if (!sky)
            return;
        if (FormIdAt(sky, addr::kSkyOverrideWeather) != ours)
        {
            LOG_INFO("Weather: our override %08X is gone already (%s)", ours, why);
            return;
        }
        RunConsoleLine("ReleaseWeatherOverride");
        LOG_INFO("Weather: released the override %08X (%s)", ours, why);
    }

    void Weather::BeforeSave(uint32_t now)
    {
        if (!m_override)
            return;
        Release("saving our linked save");
        m_pending = true;  // the host's last weather is set again by the next follow tick
        m_nextApply = now + kAfterSaveMs;
    }

    void Weather::Loaded(const std::string& save)
    {
        const uint8_t* sky = TheSky();
        uint32_t left = sky ? FormIdAt(sky, addr::kSkyOverrideWeather) : 0;
        if (!left)
            return;
        bool linked = save.compare(0, 8, "Co-op - ") == 0;
        bool ours = std::find(m_setThisSession.begin(), m_setThisSession.end(), left) != m_setThisSession.end();
        if (!linked && !ours)
        {
            LOG_INFO("Weather: the loaded save has the override %08X, not ours; left as it is", left);
            return;
        }
        RunConsoleLine("ReleaseWeatherOverride");
        LOG_INFO("Weather: released the override %08X left in the loaded save (%s)", left,
            ours ? "one we set" : "a linked co-op save");
    }
}
