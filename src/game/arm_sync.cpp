// FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat), based on New Vegas Co-op by Zyrcxies
// (https://github.com/Zyrcxies/NewVegasCoop). Licence: see LICENSE (same licence as New Vegas Co-op).

#include "game/arm_sync.h"

#include "coop/clock.h"
#include "game/addresses.h"
#include "game/internal.h"
#include "log.h"
#include "nvse/GameObjects.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>
#include <windows.h>

namespace game
{
    namespace
    {
        using coop::ArmPose;
        using coop::BodyFrame;
        using coop::M3;
        using coop::V3;

        // The game's step after an actor's animation (Actor::HandlePostAnimationActions, __thiscall, no
        // argument) and the two places that call it for other actors than the player: an actor's own update,
        // and the update of the process lists. Found in the running game (FNVVR-Coop-Compat run c75).
        constexpr uintptr_t kPostAnimation = 0x008BA600;
        constexpr uintptr_t kPostAnimationActorCall = 0x00947A25;
        constexpr uintptr_t kPostAnimationListCall = 0x00978269;

        // Scene graph (NiAVObject): name, parent, local rotation (row-major, world = parent * local), world
        // rotation and translation; NiNode's children (entries, used size) and its GetAsNiNode vtable slot
        constexpr uint32_t kName = 0x08, kParent = 0x18, kLocalRotate = 0x34, kWorldRotate = 0x68,
                           kWorldTranslate = 0x8C, kChildren = 0xA0, kChildCount = 0xA6, kAsNodeSlot = 0x0C;

        constexpr float kWristBehindGrip = 6.0f;     // game units from the controller's grip back to the wrist
        constexpr float kEyeAboveHeadBone = 6.0f;    // sent head over the head bone until it is learned (game units)
        constexpr float kEyeOffsetLearn = 0.02f;     // share of each standing frame's measurement learned
        constexpr float kMostCrouchShift = 80.0f;    // hands lowered at most this far for a crouch (game units)
        constexpr float kMostCrouchRaise = 80.0f;    // and raised at most this far (game units)
        constexpr float kMostCrouchForward = 50.0f;  // hands moved forward at most this far for a crouch (game units)
        constexpr float kHeadBoneForward = 4.5f;     // the head bone in front of the feet while standing, until learned
        constexpr float kMostHeadAlign = 30.0f;      // hands moved forward or back at most this far to the head bone
        constexpr float kMostLookYaw = 1.31f;        // 75 degrees each way from the body
        constexpr float kMostLookPitch = 1.05f;      // 60 degrees up or down

        enum Bone { kLeftUpper, kLeftFore, kLeftHand, kLeftFinger, kRightUpper, kRightFore, kRightHand, kRightFinger,
                    kHead, kBones };
        const char* const kBoneNames[kBones] = {"Bip01 L UpperArm", "Bip01 L Forearm", "Bip01 L Hand",
            "Bip01 L Finger2", "Bip01 R UpperArm", "Bip01 R Forearm", "Bip01 R Hand", "Bip01 R Finger2", "Bip01 Head"};

        // A bone turned by a change on top of its animation (the head, the hand): what was written and what the
        // animation had, so that a frame in which the animation leaves the bone alone does not add the turn again
        struct Turned
        {
            bool has = false;
            float written[9] = {};
            float animated[9] = {};
        };
        enum { kTurnedHead, kTurnedLeftHand, kTurnedRightHand, kTurnedCount };

        struct Slot
        {
            TESObjectREFR* ref = nullptr;
            void* root = nullptr;
            std::array<char*, kBones> bones{};
            ArmPose pose;
            float weight = 0;
            bool weaponOut = false;
            bool sneaking = false;
            // The sent head's height above the character's head bone, learned while the character stands: sneaking
            // crouches the character far lower than the sender's head goes (docs/adr/0002-arm-sync.md)
            bool hasEyeOffset = false;
            float eyeOffset = 0;
            // The head bone's distance in front of the feet while standing, learned like eyeOffset: a crouch leans the
            // body and its shoulders forward, so the hands go forward by as much as the head bone did
            bool hasHeadForward = false;
            float headForward = 0;
            // How far the head bone is in front of the sent head (the sender's eyes), learned while the character
            // stands: the hands go forward by as much, so that hands beside the sender's head are beside the
            // character's head too (they were about 12 cm behind it, standing and crouched, headset session h23)
            bool hasHeadAlign = false;
            float headAlign = 0;
            float handForward = 0;  // ArmSyncHandForward, game units
            float reach = 1;        // ArmSyncReach / 100: hands stretched forward from the shoulder
            float lastShift = 0;
            std::array<Turned, kTurnedCount> turned{};
        };

        std::mutex g_mutex;
        std::array<Slot, 4> g_slots;
        std::atomic<bool> g_any{false};
        uintptr_t g_actorCallWas = 0, g_listCallWas = 0;
        std::atomic<int> g_saidThread{0};

        template <typename T> T& Field(char* node, uint32_t at) { return *reinterpret_cast<T*>(node + at); }

        M3 ReadRotation(char* node, uint32_t at)
        {
            M3 r;
            std::memcpy(r.m, node + at, sizeof(r.m));
            return r;
        }
        V3 WorldPos(char* node)
        {
            const float* t = reinterpret_cast<const float*>(node + kWorldTranslate);
            return {t[0], t[1], t[2]};
        }

        void UpdateNode(char* node)
        {
            struct { float time = 0; uint8_t flags[12] = {}; } update;
            using Fn = void(__thiscall*)(void*, void*);
            reinterpret_cast<Fn>(addr::kNiAVObjectUpdate)(node, &update);
        }

        // Turns a bone in the world and updates it and what hangs on it
        void SetWorldRotation(char* node, const M3& world)
        {
            char* parent = Field<char*>(node, kParent);
            if (!parent)
                return;
            M3 local = Transposed(ReadRotation(parent, kWorldRotate)) * world;
            std::memcpy(node + kLocalRotate, local.m, sizeof(local.m));
            UpdateNode(node);
        }

        // Turns a bone so that the way to its child points along a direction
        void Swing(char* node, V3 childPos, V3 direction)
        {
            V3 now = childPos - WorldPos(node);
            if (coop::Length(now) < 1e-3f || coop::Length(direction) < 1e-3f)
                return;
            SetWorldRotation(node, coop::RotationBetween(now, direction) * ReadRotation(node, kWorldRotate));
        }

        // Puts back what the animation had, if the bone still holds the turn written last time
        void UndoOwnTurn(char* node, Turned& t)
        {
            if (t.has && std::memcmp(node + kLocalRotate, t.written, sizeof(t.written)) == 0)
            {
                std::memcpy(node + kLocalRotate, t.animated, sizeof(t.animated));
                UpdateNode(node);
            }
            t.has = false;
        }

        // Turns a bone in the world on top of its animation, and remembers both for UndoOwnTurn
        void TurnOnTop(char* node, Turned& t, const M3& world)
        {
            std::memcpy(t.animated, node + kLocalRotate, sizeof(t.animated));
            SetWorldRotation(node, world);
            std::memcpy(t.written, node + kLocalRotate, sizeof(t.written));
            t.has = true;
        }

        char* AsNode(char* object)
        {
            using Fn = char*(__thiscall*)(char*);
            void** vtable = *reinterpret_cast<void***>(object);
            return reinterpret_cast<Fn>(vtable[kAsNodeSlot / 4])(object);
        }

        void FindBones(char* node, std::array<char*, kBones>& out, int depth)
        {
            if (!node || depth > 40)
                return;
            const char* name = Field<const char*>(node, kName);
            if (name)
                for (int i = 0; i < kBones; ++i)
                    if (!out[i] && _stricmp(name, kBoneNames[i]) == 0)
                        out[i] = node;
            char** children = Field<char**>(node, kChildren);
            uint16_t count = Field<uint16_t>(node, kChildCount);
            for (uint16_t i = 0; children && i < count && i < 256; ++i)
                if (children[i])
                    if (char* child = AsNode(children[i]))
                        FindBones(child, out, depth + 1);
        }

        // The direction the character's animation aims or looks: its heading, tilted by its pitch (down positive)
        V3 AnimatedAim(const BodyFrame& body, float pitch)
        {
            return body.forward * std::cos(pitch) - body.up * std::sin(pitch);
        }

        // How far the hands go down so that they stay at the crouched character's body: while it stands, nothing (and
        // the sent head's height over its head bone is learned); while it sneaks, the sent head is put back where the
        // head bone is now. Negative: down, in game units.
        // How far the hands move for a crouch: down (negative z) so that they stay at the crouched character's body,
        // and forward (y) as far as the crouch leans its head and shoulders forward. While the character stands,
        // nothing (and the sent head's height over the head bone and the head bone's place in front of the feet are
        // learned); while it sneaks, the sent head is put back where the head bone is now. Game units, body frame.
        // FNVVR-Coop-Compat: and in any stance, forward or back by the learned distance from the sent head to the head
        // bone (headAlign), plus handForward from the INI (ArmSyncHandForward).
        struct Crouch { float down = 0, forward = 0; };

        Crouch CrouchShift(Slot& s, const BodyFrame& body, float handForward)
        {
            char* head = s.bones[kHead];
            if (!head || !(s.pose.valid & ArmPose::kHead))
                return {};
            V3 bone = body.DirToBody(WorldPos(head) - body.origin);
            float measured = s.pose.head.z - bone.z;
            Crouch c;
            if (!s.sneaking)
            {
                if (s.weight >= 1)
                {
                    s.eyeOffset = s.hasEyeOffset ? s.eyeOffset + (measured - s.eyeOffset) * kEyeOffsetLearn : measured;
                    s.hasEyeOffset = true;
                    s.headForward = s.hasHeadForward ? s.headForward + (bone.y - s.headForward) * kEyeOffsetLearn : bone.y;
                    s.hasHeadForward = true;
                    float align = bone.y - s.pose.head.y;
                    s.headAlign = s.hasHeadAlign ? s.headAlign + (align - s.headAlign) * kEyeOffsetLearn : align;
                    s.hasHeadAlign = true;
                }
            }
            else
            {
                float eye = s.hasEyeOffset ? s.eyeOffset : kEyeAboveHeadBone;
                // FNVVR-Coop-Compat: also up, when the sent head is lower than the crouched head bone: sneaking with
                // the sneak button, the game lowers the sender's camera, and with it the sent head and hands, further
                // than the character's crouch lowers its head bone
                c.down = std::fmax(-kMostCrouchShift, std::fmin(kMostCrouchRaise, bone.z + eye - s.pose.head.z));
                float standing = s.hasHeadForward ? s.headForward : kHeadBoneForward;
                c.forward = std::fmax(0.0f, std::fmin(kMostCrouchForward, bone.y - standing));
            }
            float align = s.hasHeadAlign ? std::fmax(-kMostHeadAlign, std::fmin(kMostHeadAlign, s.headAlign)) : 0.0f;
            c.forward += align + handForward;
            return c;
        }

        void MoveArm(Slot& s, const BodyFrame& body, int hand, float pitch, const Crouch& shift)
        {
            char* upper = s.bones[hand ? kRightUpper : kLeftUpper];
            char* fore = s.bones[hand ? kRightFore : kLeftFore];
            char* wrist = s.bones[hand ? kRightHand : kLeftHand];
            char* finger = s.bones[hand ? kRightFinger : kLeftFinger];
            if (!upper || !fore || !wrist)
                return;
            const ArmPose::Hand& h = s.pose.hands[hand];
            Turned& turned = s.turned[hand ? kTurnedRightHand : kTurnedLeftHand];
            UndoOwnTurn(wrist, turned);
            V3 shoulder = WorldPos(upper), elbow0 = WorldPos(fore), wrist0 = WorldPos(wrist);
            float upperLength = coop::Length(elbow0 - shoulder), lowerLength = coop::Length(wrist0 - elbow0);
            if (upperLength < 1 || lowerLength < 1)
                return;
            M3 handAnimated = ReadRotation(wrist, kWorldRotate);
            V3 aim = body.DirToWorld(h.aim);
            V3 target = body.PointToWorld(h.pos) - aim * kWristBehindGrip + body.up * shift.down + body.forward * shift.forward;
            target = coop::ReachForward(shoulder, target, body.forward, s.reach, (upperLength + lowerLength) * 0.98f);
            // The elbow hangs down, a little out to its side and back
            V3 pole = body.DirToWorld({hand ? 0.6f : -0.6f, -0.4f, -1.0f});
            V3 reached;
            V3 elbow = coop::ElbowFor(shoulder, target, upperLength, lowerLength, pole, &reached);
            elbow = coop::Lerp(elbow0, elbow, s.weight);
            reached = coop::Lerp(wrist0, reached, s.weight);

            Swing(upper, WorldPos(fore), elbow - shoulder);
            Swing(fore, WorldPos(wrist), reached - WorldPos(fore));
            if (hand == ArmPose::kRightHand && s.weaponOut)
            {
                // The weapon turns from where the animation aims it to where the hand points
                V3 animated = AnimatedAim(body, pitch);
                V3 wanted = coop::Normalized(coop::Lerp(animated, aim, s.weight), animated);
                TurnOnTop(wrist, turned, coop::RotationBetween(animated, wanted) * handAnimated);
            }
            else if (finger)
            {
                V3 now = coop::Normalized(WorldPos(finger) - WorldPos(wrist));
                V3 wanted = coop::Normalized(coop::Lerp(now, aim, s.weight), now);
                TurnOnTop(wrist, turned, coop::RotationBetween(now, wanted) * ReadRotation(wrist, kWorldRotate));
            }
        }

        void MoveHead(Slot& s, const BodyFrame& body, float pitch)
        {
            char* head = s.bones[kHead];
            if (!head)
                return;
            Turned& turned = s.turned[kTurnedHead];
            UndoOwnTurn(head, turned);
            V3 look = coop::Normalized(s.pose.look);
            float yaw = std::atan2(look.x, look.y), up = std::asin(std::fmax(-1.0f, std::fmin(1.0f, look.z)));
            yaw = std::fmax(-kMostLookYaw, std::fmin(kMostLookYaw, yaw));
            up = std::fmax(-kMostLookPitch, std::fmin(kMostLookPitch, up));
            V3 wanted = body.DirToWorld({std::sin(yaw) * std::cos(up), std::cos(yaw) * std::cos(up), std::sin(up)});
            V3 animated = AnimatedAim(body, pitch);
            wanted = coop::Normalized(coop::Lerp(animated, wanted, s.weight), animated);
            TurnOnTop(head, turned, coop::RotationBetween(animated, wanted) * ReadRotation(head, kWorldRotate));
        }

        void Apply(TESObjectREFR* actor)
        {
            if (!g_any.load(std::memory_order_relaxed))
                return;
            // Held throughout: the main thread may stop the character meanwhile (at most four, a few bones each)
            std::lock_guard lock(g_mutex);
            auto it = std::find_if(g_slots.begin(), g_slots.end(), [&](const Slot& x) { return x.ref == actor; });
            if (it == g_slots.end() || it->weight <= 0)
                return;
            Slot& s = *it;
            NoteThread("Arm sync", g_saidThread);
            void* root = actor->GetNiNode();
            if (!root)
                return;
            if (root != s.root)
            {
                s.root = root;
                s.turned = {};
            }
            // Found again each frame from the character's own skeleton: kept ones could be freed meanwhile when the
            // character is rebuilt (a few dozen nodes, at most four characters)
            s.bones = {};
            FindBones(static_cast<char*>(root), s.bones, 0);
            BodyFrame body = BodyFrame::Of({actor->posX, actor->posY, actor->posZ}, actor->rotZ);
            float pitch = actor->rotX;
            Crouch shift = CrouchShift(s, body, s.handForward);
            if ((std::fabs(shift.down) > 1) != (std::fabs(s.lastShift) > 1))
                LOG_DEBUG("Arm sync: %08X's hands %s (%.0f down, %.0f forward; head bone learned %s, %.1f under the eye, "
                          "%.1f in front, %.1f in front of the sent head)", actor->refID,
                          shift.down < -1 ? "go down with its crouch"
                          : shift.down > 1 ? "go up with its crouch (the sent head is lower)" : "back at standing height",
                          shift.down,
                          shift.forward, s.hasEyeOffset ? "yes" : "no", s.eyeOffset, s.headForward, s.headAlign);
            s.lastShift = shift.down;
            if (s.pose.valid & ArmPose::kLeft)
                MoveArm(s, body, ArmPose::kLeftHand, pitch, shift);
            if (s.pose.valid & ArmPose::kRight)
                MoveArm(s, body, ArmPose::kRightHand, pitch, shift);
            if (s.pose.valid & ArmPose::kHead)
                MoveHead(s, body, pitch);
        }

        void __fastcall AfterActorAnimation(TESObjectREFR* actor, void*)
        {
            reinterpret_cast<void(__thiscall*)(void*)>(g_actorCallWas)(actor);
            Apply(actor);
        }

        void __fastcall AfterListAnimation(TESObjectREFR* actor, void*)
        {
            reinterpret_cast<void(__thiscall*)(void*)>(g_listCallWas)(actor);
            Apply(actor);
        }
    }

    bool InstallArmSync()
    {
        // Both sites must call the game's function or another plugin's that passes on: ours goes first
        auto target = [](uintptr_t site) -> uintptr_t {
            const uint8_t* at = reinterpret_cast<const uint8_t*>(site);
            if (at[0] != 0xE8)
                return 0;
            int32_t rel;
            std::memcpy(&rel, at + 1, 4);
            return site + 5 + rel;
        };
        if (!target(kPostAnimationActorCall) || !target(kPostAnimationListCall))
            return false;
        if (target(kPostAnimationActorCall) != kPostAnimation || target(kPostAnimationListCall) != kPostAnimation)
            LOG_INFO("Arm sync: another plugin hooks the game's step after animations too; ours goes first and passes on");
        // Known before the call is patched: a thread may reach it at once
        g_actorCallWas = target(kPostAnimationActorCall);
        g_listCallWas = target(kPostAnimationListCall);
        return HookCall(kPostAnimationActorCall, reinterpret_cast<const void*>(&AfterActorAnimation)) == g_actorCallWas &&
               HookCall(kPostAnimationListCall, reinterpret_cast<const void*>(&AfterListAnimation)) == g_listCallWas;
    }

    namespace
    {
        // An angle in -pi..pi, and in 0..2pi as the game's heading
        float WrapAngle(float a)
        {
            return std::remainder(a, 6.28318531f);
        }

        float WrapPositive(float a)
        {
            a = std::fmod(a, 6.28318531f);
            return a < 0 ? a + 6.28318531f : a;
        }
    }

    bool ReadMyArms(const coop::Pose& me, ArmPose& out, uint32_t now, float* bodyHeading, float bodyTurn)
    {
        struct Export
        {
            uint32_t size, frame, valid;
            float head[9];
            float hands[2][9];
            float bodyHeading;  // FNVVR's second version (bit 3); an older FNVVR leaves the bit off
        };
        using Fn = int(__stdcall*)(Export*);
        static Fn s_fn = nullptr;
        static uint32_t s_nextLook = 0;
        static bool s_said = false;
        if (!s_fn && coop::IsDue(now, s_nextLook))
        {
            s_nextLook = now + 5000;
            if (HMODULE d3d9 = GetModuleHandleA("d3d9.dll"))
                s_fn = reinterpret_cast<Fn>(GetProcAddress(d3d9, "FNVVR_BodyPose"));
            if (s_fn && !s_said)
            {
                s_said = true;
                LOG_INFO("Arm sync: FNVVR gives the head and hands; others see them on this player's character");
            }
        }
        // Says (debug) why there is no pose whenever that changes
        static const char* s_why = "";
        auto none = [](const char* why) {
            if (std::strcmp(why, s_why) != 0)
                LOG_DEBUG("Arm sync: %s", why);
            s_why = why;
            return false;
        };
        Export e{sizeof(Export)};
        int got = s_fn ? s_fn(&e) : -1;
        if (got != 1)
            return none(got == 0 ? "no pose from FNVVR (not in the game, or the view is moved)" : "no FNVVR pose export");
        // A pose FNVVR has not written again for a while is old (frames it does not draw)
        static uint32_t s_frame = 0, s_frameAt = 0;
        if (e.frame != s_frame)
        {
            s_frame = e.frame;
            s_frameAt = now;
        }
        else if (now - s_frameAt > 200)
            return none("FNVVR's pose is old (no frame drawn for 200 ms)");
        none("pose from FNVVR");
        // The body's heading: the player's heading is it plus the head's yaw
        bool hasBody = (e.valid & 0x08) != 0 && std::isfinite(e.bodyHeading);
        float heading = me.heading;
        if (hasBody)
        {
            // FNVVR's body turns only with the stick. The body sent here keeps an offset to it: it follows the head
            // turned farther than bodyTurn (turning round in the room), and faces the look while moving (the moves
            // are relative to the look, so the character does not slide sideways)
            static float s_offset = 0;
            if ((me.moves & 0x0F) != 0)
                s_offset = WrapAngle(me.heading - e.bodyHeading);
            else
            {
                float look = WrapAngle(me.heading - (e.bodyHeading + s_offset));
                if (std::fabs(look) > bodyTurn)
                    s_offset = WrapAngle(s_offset + look - std::copysign(bodyTurn, look));
            }
            heading = WrapPositive(e.bodyHeading + s_offset);
            if (bodyHeading)
                *bodyHeading = heading;
        }
        BodyFrame body = BodyFrame::Of({me.x, me.y, me.z}, heading);
        auto v = [](const float* f) { return V3{f[0], f[1], f[2]}; };
        out = ArmPose{};
        if (e.valid & 0x01)
        {
            out.head = body.PointToBody(v(e.head));
            out.look = coop::Normalized(body.DirToBody(v(e.head + 3)));
            out.valid |= ArmPose::kHead;
        }
        for (int h = 0; h < 2; ++h)
            if (e.valid & (0x02u << h))
            {
                out.hands[h] = {body.PointToBody(v(e.hands[h])), coop::Normalized(body.DirToBody(v(e.hands[h] + 3))),
                    coop::Normalized(body.DirToBody(v(e.hands[h] + 6)), {0, 0, 1})};
                out.valid |= h ? ArmPose::kRight : ArmPose::kLeft;
            }
        return out.valid != 0;
    }

    void SetCharacterArms(TESObjectREFR* ref, const ArmPose& pose, float weight, bool weaponOut, bool sneaking,
                          float handForward, float reach)
    {
        if (!ref)
            return;
        // Only a character still in the game is looked at: one being stopped may be gone already
        void* root = weight > 0 ? ref->GetNiNode() : nullptr;
        std::lock_guard lock(g_mutex);
        Slot* slot = nullptr;
        for (Slot& s : g_slots)
            if (s.ref == ref)
                slot = &s;
        if (weight <= 0 || !root)
        {
            if (slot)
                *slot = Slot{};
        }
        else
        {
            if (!slot)
                for (Slot& s : g_slots)
                    if (!s.ref)
                    {
                        slot = &s;
                        break;
                    }
            if (!slot)
                return;
            if (slot->ref != ref || slot->root != root)
            {
                *slot = Slot{};
                slot->ref = ref;
                slot->root = root;
                FindBones(static_cast<char*>(root), slot->bones, 0);
                int found = 0;
                for (char* b : slot->bones)
                    found += b != nullptr;
                LOG_INFO("Arm sync: %08X's skeleton has %d of %d bones%s", ref->refID, found, kBones,
                    slot->bones[kLeftUpper] && slot->bones[kRightUpper] ? "" : " (no arms: left as animated)");
            }
            slot->pose = pose;
            slot->weight = weight > 1 ? 1 : weight;
            slot->weaponOut = weaponOut;
            slot->sneaking = sneaking;
            slot->handForward = handForward;
            slot->reach = reach;
        }
        bool any = false;
        for (const Slot& s : g_slots)
            any |= s.ref != nullptr;
        g_any.store(any, std::memory_order_relaxed);
    }

    void ForgetCharacterArms()
    {
        std::lock_guard lock(g_mutex);
        g_slots = {};
        g_any.store(false, std::memory_order_relaxed);
    }
}
