// FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat), based on New Vegas Co-op by Zyrcxies
// (https://github.com/Zyrcxies/NewVegasCoop). Licence: see LICENSE (same licence as New Vegas Co-op).

#pragma once

// Arm sync in the game (docs/adr/0002-arm-sync.md): reads this player's head and hands from FNVVR, and moves
// the arms and the head of other players' characters to theirs, after the game has animated them.

#include "coop/arm_pose.h"
#include "coop/smoothing.h"

#include <cstdint>

class TESObjectREFR;

namespace game
{
    // Hooks the game's step after an actor's animation. False if the game's code is not as expected.
    bool InstallArmSync();

    // This player's head and hands relative to their body (where they stand, their heading), from FNVVR's
    // export FNVVR_BodyPose. False without FNVVR, outside VR or while nothing is tracked. FNVVR turns the
    // player's heading with the head; when it gives the body's heading without the head's yaw, the head and
    // hands are relative to that, and bodyHeading (if not null) gets it, else it is left alone.
    // The body follows once the head turns farther than bodyTurn (radians) from it, and faces where the player looks
    // while moving, so that the moves fit the heading.
    bool ReadMyArms(const coop::Pose& me, coop::ArmPose& out, uint32_t now, float* bodyHeading = nullptr,
                    float bodyTurn = 1.0472f);

    // Main thread, each frame: the pose a character's arms and head go to, and how far (0: the game's own
    // animation, 1: the pose). A weight of 0 stops it for that character. While it sneaks, the hands go down with
    // its crouch (the sender stands taller than the crouched character). In any stance they go forward or back by
    // as much as the character's head bone is in front of the sent head, plus handForward (game units,
    // ArmSyncHandForward), so that hands beside the sender's head are beside the character's.
    void SetCharacterArms(TESObjectREFR* ref, const coop::ArmPose& pose, float weight, bool weaponOut,
                          bool sneaking = false, float handForward = 0, float reach = 1);

    // Main thread: forgets every character (leaving the game, or before their 3D goes away)
    void ForgetCharacterArms();
}
