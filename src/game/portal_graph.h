// FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat), based on New Vegas Co-op by Zyrcxies
// (https://github.com/Zyrcxies/NewVegasCoop). Licence: see LICENSE (same licence as New Vegas Co-op).

#pragma once

namespace game
{
    // The world's scene node has one portal graph, that of the place the player is in. The game's attach function sets
    // it to the attached cell's, which drops every light linked through the old one: with a cell attached for a friend
    // elsewhere, the lamps of the interior our player is in went out for good. While one of these is alive, attaching
    // leaves the graph as it is (docs/behaviour.md, "Far cells").
    class KeepPortalGraph
    {
    public:
        KeepPortalGraph();
        ~KeepPortalGraph();
        KeepPortalGraph(const KeepPortalGraph&) = delete;
        KeepPortalGraph& operator=(const KeepPortalGraph&) = delete;
    };

    bool InstallPortalGraphGuard();
}
