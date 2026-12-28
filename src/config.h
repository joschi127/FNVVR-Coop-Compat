// New Vegas Co-op by Zyrcxies (https://github.com/Zyrcxies/NewVegasCoop). Reusing this code? See LICENSE: credit and the same license are required.
// Modified in FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat): DragDistance, ArmSync, bWeatherSync,
// iAutosaveMinutes and iAutosaveSlots settings; bDialogueSpeech and its settings (chosen dialogue lines read aloud);
// bHoldTalkPartner; bLevelCatchUp; ResyncRange, HealthMatchSeconds, ExplosionHits.

#pragma once

#include "net/fake_lag.h"

#include <cstdint>
#include <string>
#include <vector>

struct Config
{
    enum class Mode { Off, Menu, Host, Join, Auto } mode = Mode::Menu;
    std::string address = "127.0.0.1";
    uint16_t port = 27960;
    std::string name = "Player";
    std::vector<std::string> hostQuestMods;
    bool allowSecondCopy = false;
    bool secondCopyWaits = false;
    bool blockDiscordOverlay = true;
    bool borderless = true;
    // FNVVR-Coop-Compat: a dragged downed player is held at arm's length (coop/drag_trail.h): they stay where they
    // lie until the dragger is further away than this, in game units, then follow. Front applies while they lie in front of the
    // dragger (walking backwards, as people drag, keeps them in view in VR), back while behind (the original 70).
    int dragDistanceFront = 30;
    int dragDistanceBack = 70;
    // FNVVR-Coop-Compat: arm sync (docs/adr/0002-arm-sync.md). Sends this player's head and hands when FNVVR gives
    // them, and moves other players' characters' arms and heads to theirs within this many game units.
    bool armSync = true;
    int armSyncRange = 3000;
    int armSyncBodyTurn = 60;  // FNVVR-Coop-Compat: degrees the head turns before the body follows
    int armSyncReach = 135;  // FNVVR-Coop-Compat: others' hands stretched forward from the shoulder, percent
    int armSyncHandForward = 0;  // FNVVR-Coop-Compat: hands of others moved forward (+) or back (-), game units
    // FNVVR-Coop-Compat: a guest set right to the host's near the guest (coop/resync.h, docs/behaviour.md): copies of
    // host's NPCs not loaded here, and the guest's own enemies the host doesn't have; game units, 0 = off
    int resyncRange = 6000;
    // FNVVR-Coop-Compat: a guest's copy whose health is far from the host's this many seconds is set to it (0 = off);
    // the guest's explosion damage on copies that the hit event didn't report is sent to the host
    int healthMatchSeconds = 3;
    bool explosionHits = true;
    bool desyncNotices = true;
    int fieldOfView = 0;
    bool friendMarkers = true;
    bool talkLog = true;
    int talkLogSize = 65;
    int talkLogPlace = 0;
    int talkLogX = 2, talkLogY = 25;
    int talkLogWidth = 600;
    int talkLogAlign = 0;
    bool talkLogPreview = false;
    int talkLogLines = 4;
    int talkLogSeconds = 15;
    int talkLogGap = 6;
    int talkLogRange = 1500;
    bool talkLogDividers = true;
    int talkLogStyle = 1;
    bool talkLogHudColor = true;
    int talkLogRed = 255, talkLogGreen = 255, talkLogBlue = 255;
    bool talkLogHidesSubtitles = true;  // FNVVR-Coop-Compat: no game subtitle for a line the talk log shows
    int talkLogReplyLead = 1000;  // FNVVR-Coop-Compat: ms the chosen answer shows before the reply follows
    // FNVVR-Coop-Compat: chosen dialogue lines read aloud (docs/behaviour.md): my chosen lines (and my game waits
    // for them), other players' chosen lines (within iTalkLogRange), their volume, the head start for rendering,
    // the pause before the answer, the longest line and how long to wait for rendering at most
    bool dialogueSpeech = true;
    bool dialogueSpeechOthers = true;
    int dialogueSpeechVolume = 80;
    int dialogueSpeechLeadMs = 300;
    int dialogueSpeechGapMs = 250;
    int dialogueSpeechMaxMs = 8000;
    int dialogueSpeechRenderWaitMs = 1500;
    bool eventFeed = true;
    bool chatHistory = true;
    bool chatPopup = true;
    int feedX = 98;
    int feedY = 45;
    int feedWidth = 500;
    int feedAlign = 1;
    int feedSize = 65;
    int feedGap = 6;
    int feedStyle = 1;
    bool feedDividers = true;
    bool feedPreview = false;
    int feedSeconds = 8;
    bool coopBalanced = false;
    bool friendlyFire = false;
    bool farAreas = true;
    bool askMode = true;
    bool askHardcore = true;
    std::vector<std::string> patches;
    bool showAddress = false;
    bool syncRadio = true;
    bool weatherSync = true;  // FNVVR-Coop-Compat: guests follow the host's weather
    bool holdTalkPartner = true;  // FNVVR-Coop-Compat: the host holds the NPC a guest talks with
    bool levelCatchUp = true;  // FNVVR-Coop-Compat: a player below the others' level catches up level by level
    // FNVVR-Coop-Compat: timed autosave (host or solo): every this many minutes (0: off) into this many slots
    int autosaveMinutes = 5;
    int autosaveSlots = 3;
    bool chat = true;
    int chatKey = 21;
    bool chatSpeech = true;
    int chatSpeechVolume = 80;
    int voice = 0;
    int voiceVariant = 0;
    int voicePitch = 0;
    int voiceSpeed = 0;
    int voiceEffect = 0;
    bool voiceChat = true;
    int voiceChatKey = 48;
    int voiceChatMode = 0;
    int voiceChatVolume = 100;
    bool pings = true;
    int pingKey = 34;
    int pingSound = 1;
    int pingIcons = 1;
    bool mouths = true;
    bool skipDlcPopups = true;
    bool farCells = true;
    bool labChannel = false;
    net::FakeLag fakeLag;
    bool lanCoop = false;
    bool ipHosting = false;
    std::string joinAddress;
    uint16_t joinPort = 0;
    bool autoApproveJoins = false;

    static Config Load(const std::string& iniPath);
    void LoadPlayer(const std::string& path);
    void WriteSwitches(const std::string& path) const;
    void EndTalkLogPreview(const std::string& path);
    void EndFeedPreview(const std::string& path);
};
