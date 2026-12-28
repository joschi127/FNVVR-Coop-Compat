// FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat), based on New Vegas Co-op by Zyrcxies
// (https://github.com/Zyrcxies/NewVegasCoop). Licence: see LICENSE (same licence as New Vegas Co-op).

#include "game/portal_graph.h"

#include "game/addresses.h"
#include "game/game.h"
#include "game/internal.h"
#include "log.h"

#include <cstdint>

namespace game
{
    namespace
    {
        using SetGraphFn = void(__thiscall*)(void* sceneNode, void* graph);
        SetGraphFn g_setGraphNext = nullptr;
        int g_keep = 0;  // main thread only, like attaching

        void __fastcall SetGraphHook(void* sceneNode, void*, void* graph)
        {
            void* now = *reinterpret_cast<void**>(static_cast<uint8_t*>(sceneNode) + layout::kSceneNodePortalGraph);
            if (g_keep > 0 && now)
                return;
            g_setGraphNext(sceneNode, graph);
        }
    }

    KeepPortalGraph::KeepPortalGraph() { ++g_keep; }
    KeepPortalGraph::~KeepPortalGraph() { --g_keep; }

    bool InstallPortalGraphGuard()
    {
        if (g_setGraphNext)
            return true;
        const auto* p = reinterpret_cast<const uint8_t*>(layout::kCellAttachSetGraphCall);
        uintptr_t target = layout::kCellAttachSetGraphCall + 5 + *reinterpret_cast<const int32_t*>(p + 1);
        if (p[0] != 0xE8)
        {
            LOG_ERROR("Far cells: the attach function's portal graph call isn't as expected (%02X); lamps indoors may go "
                "out while a friend is elsewhere", p[0]);
            return false;
        }
        g_setGraphNext = reinterpret_cast<SetGraphFn>(target);  // before the hook is in
        if (!HookCall(layout::kCellAttachSetGraphCall, reinterpret_cast<const void*>(&SetGraphHook)))
        {
            g_setGraphNext = nullptr;
            LOG_ERROR("Far cells: the attach function's portal graph call can't be hooked");
            return false;
        }
        if (target != layout::kSetPortalGraph)
            LOG_INFO("Far cells: another plugin hooks the portal graph call too; ours goes first and passes on");
        return true;
    }
}
