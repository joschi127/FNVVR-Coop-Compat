// FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat), based on New Vegas Co-op by Zyrcxies
// (https://github.com/Zyrcxies/NewVegasCoop). Licence: see LICENSE (same licence as New Vegas Co-op).
// Chosen dialogue lines read aloud (docs/behaviour.md): a click on a line in the conversation list is held while
// the line is read aloud, then given to the game. Facts (layouts, call order) from the game's code as public
// decompilations describe it.

#include "game/game.h"

#include "coop/chat.h"
#include "game/addresses.h"
#include "game/internal.h"
#include "log.h"

#include <windows.h>

#include <cstring>
#include <string>

namespace game
{
    namespace
    {
        // DialogMenu::DoClick(int id, Tile* tile), __thiscall; mouse, laser and gamepad clicks all reach it
        constexpr uintptr_t kDialogMenuDoClick = 0x007624F0;
        // DialogMenu: its state (2: waiting for a choice), the list of lines (a list box: its items, each
        // starting with its tile, from +0x44), the topic manager, the conversation partner and when the list was
        // last shown (the game takes no click within 500 ms of it)
        constexpr uint32_t kMenuState = 0x28, kStateWaiting = 2;
        constexpr uint32_t kMenuListItems = 0x44;
        constexpr uint32_t kMenuTopics = 0x70;
        constexpr uint32_t kMenuIgnoreSince = 0x10C;
        constexpr uint32_t kIgnoreMs = 600;  // the game's 500 ms, seen from here a frame late at most
        // Topic manager: the shown list of lines (its first entry is the greeting, not in the list)
        constexpr uint32_t kTopicsShown = 0x04;
        // A line's tile: its index in the list
        constexpr uint32_t kTileListIndex = 0xFAC;
        // A line (MenuTopic): its text (a string's characters first)
        constexpr uint32_t kMenuTopicPrompt = 0x00;

        uint8_t* g_original = nullptr;
        bool g_allowed = false;
        bool g_reissuing = false;
        struct Held
        {
            void* menu = nullptr;
            void* tile = nullptr;
            int index = 0;
            const void* line = nullptr;
            uint32_t ignoreSince = 0;
            TESObjectREFR* partner = nullptr;
            HeldDialogClick click;
        };
        Held g_held;
        bool g_isHeld = false, g_new = false;
        uint32_t g_ignoreValue = 0, g_ignoreSeenAt = 0;

        void CallOriginal(void* menu, int id, void* tile)
        {
            using Fn = void(__thiscall*)(void*, int, void*);
            reinterpret_cast<Fn>(g_original)(menu, id, tile);
        }

        void* OpenMenu()
        {
            return *reinterpret_cast<void* const*>(addr::kDialogMenu);
        }

        bool InList(const void* menu, const void* tile)
        {
            const auto* node = reinterpret_cast<const void* const*>(static_cast<const char*>(menu) + kMenuListItems);
            for (int i = 0; node && i < 256; ++i, node = static_cast<const void* const*>(node[1]))
                if (node[0] && At<const void*>(node[0], 0) == tile)
                    return true;
            return false;
        }

        int ListIndex(void* tile)
        {
            using GetFloat = float(__thiscall*)(void*, uint32_t);
            return static_cast<int>(reinterpret_cast<GetFloat>(addr::kTileGetValueFloat)(tile, kTileListIndex));
        }

        const void* LineAt(const void* menu, int index)
        {
            const void* topics = At<const void*>(menu, kMenuTopics);
            const auto* node = topics ? At<const void* const*>(topics, kTopicsShown) : nullptr;
            if (!node || index < 0)
                return nullptr;
            node = static_cast<const void* const*>(node[1]);
            for (int i = 0; node && i < index && i < 256; ++i)
                node = static_cast<const void* const*>(node[1]);
            return node ? node[0] : nullptr;
        }

        uint32_t FormId(const void* line, uint32_t offset)
        {
            const auto* form = At<const TESForm*>(line, offset);
            return form ? form->refID : 0;
        }

        void __fastcall DoClickHook(void* menu, void*, int id, void* tile)
        {
            if (g_reissuing)
                return CallOriginal(menu, id, tile);
            if (g_isHeld)
            {
                if (menu == g_held.menu)
                    return LOG_DEBUG("Dialogue speech: a click while our chosen line is read aloud; not taken");
                return CallOriginal(menu, id, tile);
            }
            if (!g_allowed || id != -1 || !tile || !menu || menu != OpenMenu() ||
                At<uint32_t>(menu, kMenuState) != kStateWaiting)
                return CallOriginal(menu, id, tile);
            uint32_t now = GetTickCount();
            uint32_t ignore = At<uint32_t>(menu, kMenuIgnoreSince);
            if (ignore && (ignore != g_ignoreValue || now - g_ignoreSeenAt < kIgnoreMs))
            {
                LOG_INFO("Dialogue speech: a click right after the list was shown goes to the game as it is");
                return CallOriginal(menu, id, tile);
            }
            if (!InList(menu, tile))
                return CallOriginal(menu, id, tile);
            int index = ListIndex(tile);
            const void* line = LineAt(menu, index);
            const char* prompt = line ? At<const char*>(line, kMenuTopicPrompt) : nullptr;
            uint32_t info = line ? FormId(line, layout::kMenuTopicInfo) : 0;
            std::string text = prompt ? coop::SpokenChoice(prompt) : std::string();
            if (!info || text.empty())
                return CallOriginal(menu, id, tile);
            g_held = {};
            g_held.menu = menu;
            g_held.tile = tile;
            g_held.index = index;
            g_held.line = line;
            g_held.ignoreSince = ignore;
            g_held.partner = DialoguePartner();
            g_held.click.topic = FormId(line, layout::kMenuTopicTopic);
            g_held.click.info = info;
            g_held.click.text = std::move(text);
            g_held.click.partner = g_held.partner;
            g_held.click.at = now;
            g_isHeld = g_new = true;
            LOG_INFO("Dialogue speech: click held at %u ms (line %08X, \"%s\")", now, info, g_held.click.text.c_str());
        }
    }

    bool InstallDialogClickHook()
    {
        if (g_original)
            return true;
        static const uint8_t kStart[9] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x24, 0x89, 0x4D, 0xDC};
        const auto* at = reinterpret_cast<const uint8_t*>(kDialogMenuDoClick);
        g_original = HookStart(kDialogMenuDoClick, kStart, sizeof(kStart), reinterpret_cast<const void*>(&DoClickHook));
        if (!g_original)
            LOG_ERROR("Dialogue speech: the game's conversation click isn't as expected (%02X %02X %02X %02X; another "
                "plugin?); chosen lines aren't read aloud", at[0], at[1], at[2], at[3]);
        return g_original != nullptr;
    }

    void HoldDialogClicks(bool hold)
    {
        g_allowed = hold && g_original;
    }

    void WatchDialogMenu(uint32_t now)
    {
        void* menu = OpenMenu();
        uint32_t ignore = menu ? At<uint32_t>(menu, kMenuIgnoreSince) : 0;
        if (ignore != g_ignoreValue)
        {
            g_ignoreValue = ignore;
            g_ignoreSeenAt = now;
        }
        if (g_isHeld && menu != g_held.menu)
            DropDialogClick("the conversation closed");
    }

    bool TakeHeldDialogClick(HeldDialogClick& out)
    {
        if (!g_isHeld || !g_new)
            return false;
        g_new = false;
        out = g_held.click;
        return true;
    }

    bool DialogClickHeld()
    {
        return g_isHeld;
    }

    const char* ReissueDialogClick()
    {
        if (!g_isHeld)
            return "no click held";
        void* menu = OpenMenu();
        const char* why = nullptr;
        if (menu != g_held.menu)
            why = "the conversation closed";
        else if (DialoguePartner() != g_held.partner)
            why = "the conversation partner changed";
        else if (At<uint32_t>(menu, kMenuState) != kStateWaiting)
            why = "the conversation isn't waiting for a choice";
        else if (At<uint32_t>(menu, kMenuIgnoreSince) != g_held.ignoreSince)
            why = "the list was shown again";
        else if (!InList(menu, g_held.tile))
            why = "the line isn't in the list anymore";
        else if (ListIndex(g_held.tile) != g_held.index || LineAt(menu, g_held.index) != g_held.line ||
                 FormId(g_held.line, layout::kMenuTopicInfo) != g_held.click.info)
            why = "the list changed";
        if (why)
        {
            DropDialogClick(why);
            return why;
        }
        g_isHeld = g_new = false;
        LOG_INFO("Dialogue speech: held click re-issued at %u ms (%u ms after the click)", GetTickCount(),
            GetTickCount() - g_held.click.at);
        g_reissuing = true;
        CallOriginal(g_held.menu, -1, g_held.tile);
        g_reissuing = false;
        g_held = {};
        return nullptr;
    }

    void DropDialogClick(const char* why)
    {
        if (!g_isHeld)
            return;
        LOG_INFO("Dialogue speech: held click dropped at %u ms (%s)", GetTickCount(), why);
        g_isHeld = g_new = false;
        g_held = {};
    }
}
