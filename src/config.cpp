// New Vegas Co-op by Zyrcxies (https://github.com/Zyrcxies/NewVegasCoop). Reusing this code? See LICENSE: credit and the same license are required.
// Modified in FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat): DragDistance, ArmSync, bWeatherSync,
// iAutosaveMinutes and iAutosaveSlots settings; bDialogueSpeech and its settings (chosen dialogue lines read aloud);
// bHoldTalkPartner; bLevelCatchUp.

#include "config.h"
#include "log.h"
#include "net/session.h"
#include <cstdlib>

#include <cstdlib>
#include <windows.h>
#include <algorithm>

namespace
{
    const char* kDefaultIni =
        "[Coop]\r\n"
        "; menu (Host Co-op and Join Co-op on the main menu), off, or for testing: host, join, or auto (first game on\r\n"
        "; this PC hosts, the next joins)\r\n"
        "Mode=menu\r\n"
        "; Host's address, used when joining\r\n"
        "Address=127.0.0.1\r\n"
        "Port=27960\r\n"
        "Name=Player\r\n"
        "; When hosting: quest mods whose quests your game runs for everyone, like the base game's, file names with\r\n"
        "; commas between (e.g. HostQuestMods=Some Quest Mod.esp, Another.esm). Other mods' quests run in each\r\n"
        "; player's game: leave menu mods like MCM out. TTW's and New California's are run for everyone on their own.\r\n"
        "HostQuestMods=\r\n"
        "; Developer-only: 1 lets a second copy of the game run on this PC for testing\r\n"
        "AllowSecondCopy=0\r\n"
        "; 1 keeps Discord's overlay out of the game (it crashes New Vegas, even when turned off in Discord)\r\n"
        "BlockDiscordOverlay=1\r\n"
        "; (The player's own settings (chat, speech, radio) are in Data\\config\\NVCoop.ini: the MCM menu's.)\r\n"
        "; 1: when hosting, the area around a friend far from you is loaded and run too, so its NPCs are the same for\r\n"
        "; both of you (0: they're held still in the friend's game until you come near)\r\n"
        "FarCells=1\r\n"
        "; Developer-only: 1 lets tools on this PC, for this Windows user only, run console commands in the game\r\n"
        "LabChannel=0\r\n"
        "; How much NVCoop.log holds: debug (everything, the default), info or warn (smaller logs; errors always)\r\n"
        "LogLevel=debug\r\n";

    std::string Read(const std::string& ini, const char* key, const char* fallback, const char* section = "Coop")
    {
        char buf[4096];
        GetPrivateProfileStringA(section, key, fallback, buf, sizeof(buf), ini.c_str());
        return buf;
    }

    int Number(const std::string& text, int min, int max, int fallback)
    {
        char* end = nullptr;
        double value = std::strtod(text.c_str(), &end);
        if (end == text.c_str() || value < min || value > max)
            return fallback;
        return static_cast<int>(value < 0 ? value - 0.5 : value + 0.5);
    }

    void Write(const std::string& ini, const char* key, int value)
    {
        WritePrivateProfileStringA("Settings", key, std::to_string(value).c_str(), ini.c_str());
    }
}

void Config::LoadPlayer(const std::string& path)
{
    if (GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES)
    {
        Write(path, "bChat", chat);
        Write(path, "iChatKey", chatKey);
        Write(path, "bChatSpeech", chatSpeech);
        Write(path, "iChatSpeechVolume", chatSpeechVolume);
        Write(path, "iVoice", voice);
        Write(path, "iVoiceVariant", voiceVariant);
        Write(path, "iVoicePitch", voicePitch);
        Write(path, "iVoiceSpeed", voiceSpeed);
        Write(path, "iVoiceEffect", voiceEffect);
        Write(path, "bVoiceChat", voiceChat);
        Write(path, "iVoiceChatKey", voiceChatKey);
        Write(path, "iVoiceChatMode", voiceChatMode);
        Write(path, "iVoiceChatVolume", voiceChatVolume);
        Write(path, "bPings", pings);
        Write(path, "iPingKey", pingKey);
        Write(path, "iPingSound", pingSound);
        Write(path, "iPingIcons", pingIcons);
        Write(path, "bMouths", mouths);
        Write(path, "bSkipDlcPopups", skipDlcPopups);
        Write(path, "bSyncRadio", syncRadio);
        Write(path, "bWeatherSync", weatherSync);  // FNVVR-Coop-Compat
        Write(path, "bHoldTalkPartner", holdTalkPartner);  // FNVVR-Coop-Compat
        Write(path, "bLevelCatchUp", levelCatchUp);  // FNVVR-Coop-Compat
        Write(path, "iAutosaveMinutes", autosaveMinutes);  // FNVVR-Coop-Compat
        Write(path, "iAutosaveSlots", autosaveSlots);      // FNVVR-Coop-Compat
        Write(path, "bDesyncNotices", desyncNotices);
        Write(path, "iFieldOfView", fieldOfView);
        Write(path, "bFriendMarkers", friendMarkers);
        Write(path, "bTalkLog", talkLog);
        Write(path, "iTalkLogSize", talkLogSize);
        Write(path, "iTalkLogPlace", talkLogPlace);
        Write(path, "iTalkLogX", talkLogX);
        Write(path, "iTalkLogY", talkLogY);
        Write(path, "iTalkLogWidth", talkLogWidth);
        Write(path, "iTalkLogAlign", talkLogAlign);
        Write(path, "bTalkLogPreview", talkLogPreview);
        Write(path, "iTalkLogLines", talkLogLines);
        Write(path, "iTalkLogSeconds", talkLogSeconds);
        Write(path, "iTalkLogGap", talkLogGap);
        Write(path, "iTalkLogRange", talkLogRange);
        Write(path, "bTalkLogDividers", talkLogDividers);
        Write(path, "iTalkLogStyle", talkLogStyle);
        Write(path, "bTalkLogHudColor", talkLogHudColor);
        Write(path, "iTalkLogRed", talkLogRed);
        Write(path, "iTalkLogGreen", talkLogGreen);
        Write(path, "iTalkLogBlue", talkLogBlue);
        Write(path, "iTalkLogReplyLead", talkLogReplyLead);
        Write(path, "bTalkLogHidesSubtitles", talkLogHidesSubtitles);
        Write(path, "bDialogueSpeech", dialogueSpeech);                          // FNVVR-Coop-Compat
        Write(path, "bDialogueSpeechOthers", dialogueSpeechOthers);              // FNVVR-Coop-Compat
        Write(path, "iDialogueSpeechVolume", dialogueSpeechVolume);              // FNVVR-Coop-Compat
        Write(path, "iDialogueSpeechLeadMs", dialogueSpeechLeadMs);              // FNVVR-Coop-Compat
        Write(path, "iDialogueSpeechGapMs", dialogueSpeechGapMs);                // FNVVR-Coop-Compat
        Write(path, "iDialogueSpeechMaxMs", dialogueSpeechMaxMs);                // FNVVR-Coop-Compat
        Write(path, "iDialogueSpeechRenderWaitMs", dialogueSpeechRenderWaitMs);  // FNVVR-Coop-Compat
        Write(path, "bEventFeed", eventFeed);
        Write(path, "bChatHistory", chatHistory);
        Write(path, "bChatPopup", chatPopup);
        Write(path, "iFeedX", feedX);
        Write(path, "iFeedY", feedY);
        Write(path, "iFeedWidth", feedWidth);
        Write(path, "iFeedAlign", feedAlign);
        Write(path, "iFeedSize", feedSize);
        Write(path, "iFeedGap", feedGap);
        Write(path, "iFeedStyle", feedStyle);
        Write(path, "bFeedDividers", feedDividers);
        Write(path, "bFeedPreview", feedPreview);
        Write(path, "iFeedSeconds", feedSeconds);
        Write(path, "bShowAddress", showAddress);
        Write(path, "bFarAreas", farAreas);
        WriteSwitches(path);
    }
    auto flag = [&](const char* key, bool now) {
        return Number(Read(path, key, now ? "1" : "0", "Settings"), 0, 1, now ? 1 : 0) != 0;
    };
    auto number = [&](const char* key, int now, int min, int max) {
        return Number(Read(path, key, std::to_string(now).c_str(), "Settings"), min, max, now);
    };
    chat = flag("bChat", chat);
    chatKey = number("iChatKey", chatKey, 1, 255);
    chatSpeech = flag("bChatSpeech", chatSpeech);
    chatSpeechVolume = number("iChatSpeechVolume", chatSpeechVolume, 0, 100);
    voice = number("iVoice", voice, 0, 1);
    voiceVariant = number("iVoiceVariant", voiceVariant, 0, 3);
    voicePitch = number("iVoicePitch", voicePitch, -10, 10);
    voiceSpeed = number("iVoiceSpeed", voiceSpeed, -10, 10);
    voiceEffect = number("iVoiceEffect", voiceEffect, 0, 4);
    voiceChat = flag("bVoiceChat", voiceChat);
    voiceChatKey = number("iVoiceChatKey", voiceChatKey, 1, 255);
    if (number("iSettingsVersion", 0, 0, 1000) < 1)
    {
        if (voiceChatKey == 47)
        {
            voiceChatKey = 48;
            Write(path, "iVoiceChatKey", voiceChatKey);
        }
        Write(path, "iSettingsVersion", 1);
    }
    voiceChatMode = number("iVoiceChatMode", voiceChatMode, 0, 1);
    voiceChatVolume = number("iVoiceChatVolume", voiceChatVolume, 0, 100);
    pings = flag("bPings", pings);
    pingKey = number("iPingKey", pingKey, 1, 255);
    pingSound = number("iPingSound", pingSound, 0, 5);
    pingIcons = number("iPingIcons", pingIcons, 0, 2);
    mouths = flag("bMouths", mouths);
    skipDlcPopups = flag("bSkipDlcPopups", skipDlcPopups);
    syncRadio = flag("bSyncRadio", syncRadio);
    weatherSync = flag("bWeatherSync", weatherSync);  // FNVVR-Coop-Compat
    holdTalkPartner = flag("bHoldTalkPartner", holdTalkPartner);  // FNVVR-Coop-Compat
    levelCatchUp = flag("bLevelCatchUp", levelCatchUp);  // FNVVR-Coop-Compat
    autosaveMinutes = number("iAutosaveMinutes", autosaveMinutes, 0, 60);  // FNVVR-Coop-Compat
    autosaveSlots = number("iAutosaveSlots", autosaveSlots, 1, 10);        // FNVVR-Coop-Compat
    desyncNotices = flag("bDesyncNotices", desyncNotices);
    fieldOfView = number("iFieldOfView", fieldOfView, 0, 120);
    friendMarkers = flag("bFriendMarkers", friendMarkers);
    talkLog = flag("bTalkLog", talkLog);
    talkLogSize = number("iTalkLogSize", talkLogSize, 40, 150);
    talkLogPlace = number("iTalkLogPlace", talkLogPlace, 0, 1);
    talkLogX = number("iTalkLogX", talkLogX, 0, 100);
    talkLogY = number("iTalkLogY", talkLogY, 0, 100);
    talkLogWidth = number("iTalkLogWidth", talkLogWidth, 200, 1200);
    talkLogAlign = number("iTalkLogAlign", talkLogAlign, 0, 1);
    talkLogPreview = flag("bTalkLogPreview", talkLogPreview);
    talkLogLines = number("iTalkLogLines", talkLogLines, 1, 10);
    talkLogSeconds = number("iTalkLogSeconds", talkLogSeconds, 3, 60);
    talkLogGap = number("iTalkLogGap", talkLogGap, 0, 40);
    talkLogRange = number("iTalkLogRange", talkLogRange, 250, 8000);
    talkLogDividers = flag("bTalkLogDividers", talkLogDividers);
    talkLogStyle = number("iTalkLogStyle", talkLogStyle, 0, 3);
    talkLogHudColor = flag("bTalkLogHudColor", talkLogHudColor);
    talkLogRed = number("iTalkLogRed", talkLogRed, 0, 255);
    talkLogGreen = number("iTalkLogGreen", talkLogGreen, 0, 255);
    talkLogBlue = number("iTalkLogBlue", talkLogBlue, 0, 255);
    talkLogReplyLead = number("iTalkLogReplyLead", talkLogReplyLead, 0, 3000);
    talkLogHidesSubtitles = flag("bTalkLogHidesSubtitles", talkLogHidesSubtitles);
    // FNVVR-Coop-Compat: chosen dialogue lines read aloud
    dialogueSpeech = flag("bDialogueSpeech", dialogueSpeech);
    dialogueSpeechOthers = flag("bDialogueSpeechOthers", dialogueSpeechOthers);
    dialogueSpeechVolume = number("iDialogueSpeechVolume", dialogueSpeechVolume, 0, 100);
    dialogueSpeechLeadMs = number("iDialogueSpeechLeadMs", dialogueSpeechLeadMs, 0, 2000);
    dialogueSpeechGapMs = number("iDialogueSpeechGapMs", dialogueSpeechGapMs, 0, 2000);
    dialogueSpeechMaxMs = number("iDialogueSpeechMaxMs", dialogueSpeechMaxMs, 2000, 30000);
    dialogueSpeechRenderWaitMs = number("iDialogueSpeechRenderWaitMs", dialogueSpeechRenderWaitMs, 200, 5000);
    eventFeed = flag("bEventFeed", eventFeed);
    chatHistory = flag("bChatHistory", chatHistory);
    chatPopup = flag("bChatPopup", chatPopup);
    feedX = number("iFeedX", feedX, 0, 100);
    feedY = number("iFeedY", feedY, 0, 100);
    feedWidth = number("iFeedWidth", feedWidth, 200, 1200);
    feedAlign = number("iFeedAlign", feedAlign, 0, 1);
    feedSize = number("iFeedSize", feedSize, 40, 150);
    feedGap = number("iFeedGap", feedGap, 0, 40);
    feedStyle = number("iFeedStyle", feedStyle, 0, 3);
    feedDividers = flag("bFeedDividers", feedDividers);
    feedPreview = flag("bFeedPreview", feedPreview);
    feedSeconds = number("iFeedSeconds", feedSeconds, 3, 60);
    showAddress = flag("bShowAddress", showAddress);
    coopBalanced = flag("bCoopBalanced", coopBalanced);
    friendlyFire = flag("bFriendlyFire", friendlyFire);
    farAreas = flag("bFarAreas", farAreas);
    if (fieldOfView && fieldOfView < 60)
        fieldOfView = 60;
}

void Config::WriteSwitches(const std::string& path) const
{
    Write(path, "bCoopBalanced", coopBalanced);
    Write(path, "bFriendlyFire", friendlyFire);
}

void Config::EndTalkLogPreview(const std::string& path)
{
    talkLogPreview = false;
    Write(path, "bTalkLogPreview", 0);
}

void Config::EndFeedPreview(const std::string& path)
{
    feedPreview = false;
    Write(path, "bFeedPreview", 0);
}

Config Config::Load(const std::string& iniPath)
{
    if (GetFileAttributesA(iniPath.c_str()) == INVALID_FILE_ATTRIBUTES)
    {
        HANDLE f = CreateFileA(iniPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr);
        if (f != INVALID_HANDLE_VALUE)
        {
            DWORD written;
            WriteFile(f, kDefaultIni, static_cast<DWORD>(strlen(kDefaultIni)), &written, nullptr);
            CloseHandle(f);
        }
    }

    Config c;
    std::string mode = Read(iniPath, "Mode", "menu");
    if (_stricmp(mode.c_str(), "off") == 0) c.mode = Mode::Off;
    else if (_stricmp(mode.c_str(), "menu") == 0) c.mode = Mode::Menu;
    else if (_stricmp(mode.c_str(), "host") == 0) c.mode = Mode::Host;
    else if (_stricmp(mode.c_str(), "join") == 0) c.mode = Mode::Join;
    else if (_stricmp(mode.c_str(), "auto") == 0) c.mode = Mode::Auto;
    else
    {
        LOG_WARN("Settings: Mode=%s isn't one we know; using menu", mode.c_str());
        c.mode = Mode::Menu;
    }

    c.address = Read(iniPath, "Address", c.address.c_str());
    int port = std::atoi(Read(iniPath, "Port", "27960").c_str());
    if (port > 0 && port < 65536)
        c.port = static_cast<uint16_t>(port);
    c.name = Read(iniPath, "Name", c.name.c_str());
    std::string questMods = Read(iniPath, "HostQuestMods", "");
    for (size_t at = 0; at <= questMods.size();)
    {
        size_t comma = questMods.find(',', at);
        if (comma == std::string::npos)
            comma = questMods.size();
        std::string mod = questMods.substr(at, comma - at);
        while (!mod.empty() && (mod.front() == ' ' || mod.front() == '\t'))
            mod.erase(mod.begin());
        while (!mod.empty() && (mod.back() == ' ' || mod.back() == '\t'))
            mod.pop_back();
        if (!mod.empty())
            c.hostQuestMods.push_back(mod);
        at = comma + 1;
    }
    c.allowSecondCopy = Read(iniPath, "AllowSecondCopy", "0") == "1";
    c.autoApproveJoins = Read(iniPath, "AutoApproveJoins", "0") == "1";
    c.lanCoop = Read(iniPath, "LanCoop", "0") == "1";
    c.ipHosting = Read(iniPath, "IpHosting", "0") == "1";
    std::string joinAddress = Read(iniPath, "JoinAddress", "");
    c.joinPort = c.port;
    if (!joinAddress.empty() && !net::ParseHostAddress(joinAddress, c.joinAddress, c.joinPort))
        LOG_WARN("NVCoop.ini: JoinAddress isn't an address (an IP like 203.0.113.5, or 203.0.113.5:27960)");
    c.secondCopyWaits = Read(iniPath, "SecondCopyWaits", "0") == "1";
    c.blockDiscordOverlay = Read(iniPath, "BlockDiscordOverlay", "1") != "0";
    c.borderless = Read(iniPath, "Borderless", "1") != "0";
    c.dragDistanceFront = Number(Read(iniPath, "DragDistanceFront", "30"), 0, 300, 30);  // FNVVR-Coop-Compat
    c.dragDistanceBack = Number(Read(iniPath, "DragDistanceBack", "70"), 0, 300, 70);    // FNVVR-Coop-Compat
    c.armSync = Read(iniPath, "ArmSync", "1") != "0";                                      // FNVVR-Coop-Compat
    c.armSyncRange = Number(Read(iniPath, "ArmSyncRange", "3000"), 0, 20000, 3000);        // FNVVR-Coop-Compat
    c.armSyncBodyTurn = Number(Read(iniPath, "ArmSyncBodyTurn", "60"), 10, 75, 60);        // FNVVR-Coop-Compat
    c.armSyncHandForward = Number(Read(iniPath, "ArmSyncHandForward", "0"), -30, 30, 0);  // FNVVR-Coop-Compat
    c.armSyncReach = Number(Read(iniPath, "ArmSyncReach", "135"), 100, 200, 135);          // FNVVR-Coop-Compat
    c.resyncRange = Number(Read(iniPath, "ResyncRange", "6000"), 0, 20000, 6000);          // FNVVR-Coop-Compat
    c.healthMatchSeconds = Number(Read(iniPath, "HealthMatchSeconds", "3"), 0, 60, 3);     // FNVVR-Coop-Compat
    c.explosionHits = Read(iniPath, "ExplosionHits", "1") != "0";                          // FNVVR-Coop-Compat
    c.desyncNotices = Read(iniPath, "DesyncNotices", "1") != "0";
    c.syncRadio = Read(iniPath, "SyncRadio", "1") != "0";
    c.chat = Read(iniPath, "Chat", "1") != "0";
    c.chatSpeech = Read(iniPath, "ChatSpeech", "1") != "0";
    c.chatSpeechVolume = Number(Read(iniPath, "ChatSpeechVolume", "80"), 0, 100, 80);
    c.chatKey = Number(Read(iniPath, "ChatKey", "21"), 1, 255, 21);
    c.labChannel = Read(iniPath, "LabChannel", "0") == "1";
    {
        std::string level = Read(iniPath, "LogLevel", "debug");
        Log::SetLevel(level == "info" ? LogLevel::Info : level == "warn" ? LogLevel::Warn : LogLevel::Debug);
    }
    c.farCells = Read(iniPath, "FarCells", "1") == "1";
    net::ParseFakeLag(Read(iniPath, "FakeLag", "").c_str(), c.fakeLag);
    auto patchable = [&](const std::string& path) {
        c.askMode = Read(path, "AskMode", c.askMode ? "1" : "0") != "0";
        c.askHardcore = Read(path, "AskHardcore", c.askHardcore ? "1" : "0") != "0";
    };
    patchable(iniPath);
    size_t slash = iniPath.find_last_of("\\/");
    std::string folder = slash == std::string::npos ? "" : iniPath.substr(0, slash + 1);
    WIN32_FIND_DATAA found;
    HANDLE find = FindFirstFileA((folder + "NVCoop_*.ini").c_str(), &found);
    if (find != INVALID_HANDLE_VALUE)
    {
        do
            if (!(found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && c.patches.size() < 16)
                c.patches.push_back(found.cFileName);
        while (FindNextFileA(find, &found));
        FindClose(find);
    }
    std::sort(c.patches.begin(), c.patches.end());
    for (const std::string& patch : c.patches)
        patchable(folder + patch);
    if (c.name.empty())
        c.name = "Player";
    return c;
}
