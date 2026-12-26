// FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat), based on New Vegas Co-op by Zyrcxies
// (https://github.com/Zyrcxies/NewVegasCoop). Licence: see LICENSE (same licence as New Vegas Co-op).

#pragma once

// Arm sync: a VR player's head and hands relative to their body, and the maths to move a character's
// arms and head there (docs/adr/0002-arm-sync.md). Works without the game, so that tests and the fake
// friend can use it.

#include <cmath>
#include <cstdint>

namespace coop
{
    struct V3
    {
        float x = 0, y = 0, z = 0;
    };

    inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
    inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
    inline V3 operator*(V3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
    inline float Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
    inline V3 Cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
    inline float Length(V3 a) { return std::sqrt(Dot(a, a)); }
    inline V3 Lerp(V3 a, V3 b, float t) { return a + (b - a) * t; }

    inline V3 Normalized(V3 a, V3 fallback = {0, 1, 0})
    {
        float l = Length(a);
        return l > 1e-6f && std::isfinite(l) ? a * (1.0f / l) : fallback;
    }

    // Row-major 3x3 rotation: world = M * local, as the game's scene graph keeps it
    struct M3
    {
        float m[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    };

    inline M3 operator*(const M3& a, const M3& b)
    {
        M3 r;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j];
        return r;
    }

    inline V3 operator*(const M3& a, V3 v)
    {
        return {a.m[0][0] * v.x + a.m[0][1] * v.y + a.m[0][2] * v.z,
                a.m[1][0] * v.x + a.m[1][1] * v.y + a.m[1][2] * v.z,
                a.m[2][0] * v.x + a.m[2][1] * v.y + a.m[2][2] * v.z};
    }

    inline M3 Transposed(const M3& a)
    {
        M3 r;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                r.m[i][j] = a.m[j][i];
        return r;
    }

    // The shortest rotation that turns direction a into direction b (both need not be unit length)
    inline M3 RotationBetween(V3 a, V3 b)
    {
        a = Normalized(a);
        b = Normalized(b);
        V3 axis = Cross(a, b);
        float s = Length(axis), c = Dot(a, b);
        M3 r;
        if (s < 1e-6f)
        {
            if (c > 0)
                return r;
            // Opposite: half a turn about any axis at right angles to a
            V3 other = std::fabs(a.x) < 0.9f ? V3{1, 0, 0} : V3{0, 1, 0};
            axis = Normalized(Cross(a, other));
            s = 0;
            c = -1;
        }
        else
            axis = axis * (1.0f / s);
        float t = 1 - c;
        float x = axis.x, y = axis.y, z = axis.z;
        r.m[0][0] = t * x * x + c;     r.m[0][1] = t * x * y - s * z; r.m[0][2] = t * x * z + s * y;
        r.m[1][0] = t * x * y + s * z; r.m[1][1] = t * y * y + c;     r.m[1][2] = t * y * z - s * x;
        r.m[2][0] = t * x * z - s * y; r.m[2][1] = t * y * z + s * x; r.m[2][2] = t * z * z + c;
        return r;
    }

    // The body's frame: x right, y forward, z up, from where the character stands. The game's heading
    // turns clockwise from north (y): forward is (sin, cos).
    struct BodyFrame
    {
        V3 origin, right, forward, up{0, 0, 1};

        static BodyFrame Of(V3 origin, float heading)
        {
            BodyFrame f;
            f.origin = origin;
            f.forward = {std::sin(heading), std::cos(heading), 0};
            f.right = {std::cos(heading), -std::sin(heading), 0};
            return f;
        }
        V3 PointToBody(V3 world) const
        {
            V3 d = world - origin;
            return {Dot(d, right), Dot(d, forward), Dot(d, up)};
        }
        V3 DirToBody(V3 world) const { return {Dot(world, right), Dot(world, forward), Dot(world, up)}; }
        V3 PointToWorld(V3 body) const { return origin + DirToWorld(body); }
        V3 DirToWorld(V3 body) const { return right * body.x + forward * body.y + up * body.z; }
    };

    struct ArmPose
    {
        static constexpr uint8_t kHead = 0x01, kLeft = 0x02, kRight = 0x04, kAll = 0x07;
        static constexpr int kLeftHand = 0, kRightHand = 1;

        struct Hand
        {
            V3 pos;            // the grip
            V3 aim{0, 1, 0};   // where the hand points
            V3 up{0, 0, 1};
        };

        uint8_t valid = 0;
        V3 head;
        V3 look{0, 1, 0};
        Hand hands[2];
    };

    // A mirror image of the pose: what someone facing the player sees in a mirror held up between them.
    // The left hand takes the right hand's place on the other side, and the other way round.
    inline ArmPose Mirrored(const ArmPose& p)
    {
        auto flip = [](V3 v) { return V3{-v.x, v.y, v.z}; };
        ArmPose m;
        m.valid = static_cast<uint8_t>((p.valid & ArmPose::kHead) | ((p.valid & ArmPose::kLeft) ? ArmPose::kRight : 0) |
            ((p.valid & ArmPose::kRight) ? ArmPose::kLeft : 0));
        m.head = flip(p.head);
        m.look = flip(p.look);
        for (int i = 0; i < 2; ++i)
        {
            const ArmPose::Hand& from = p.hands[1 - i];
            m.hands[i] = {flip(from.pos), flip(from.aim), flip(from.up)};
        }
        return m;
    }

    // Moves a pose towards another by a share (0: stays, 1: there); directions stay unit length
    inline ArmPose Approached(const ArmPose& from, const ArmPose& to, float share)
    {
        if (!(share > 0))
            return from;
        if (share >= 1)
            return to;
        ArmPose r = to;
        if ((from.valid & to.valid & ArmPose::kHead) != 0)
        {
            r.head = Lerp(from.head, to.head, share);
            r.look = Normalized(Lerp(from.look, to.look, share), to.look);
        }
        for (int i = 0; i < 2; ++i)
        {
            uint8_t bit = i == 0 ? ArmPose::kLeft : ArmPose::kRight;
            if ((from.valid & to.valid & bit) == 0)
                continue;
            r.hands[i].pos = Lerp(from.hands[i].pos, to.hands[i].pos, share);
            r.hands[i].aim = Normalized(Lerp(from.hands[i].aim, to.hands[i].aim, share), to.hands[i].aim);
            r.hands[i].up = Normalized(Lerp(from.hands[i].up, to.hands[i].up, share), to.hands[i].up);
        }
        return r;
    }

    // FNVVR-Coop-Compat: a hand's place stretched forward from the shoulder (user 26.12.: playing seated, nobody holds
    // the arm straight, and the character's arm looked bent all the time). The part of shoulder->target along forward
    // (only when in front) grows by factor; the result stays within reach (most, game units).
    inline V3 ReachForward(V3 shoulder, V3 target, V3 forward, float factor, float most)
    {
        V3 d = target - shoulder;
        float along = Dot(d, forward);
        if (along <= 0 || factor <= 1)
            return target;
        V3 out = d + forward * (along * (factor - 1));
        float len = Length(out), keep = Length(d) > most ? Length(d) : most;
        if (len > keep && len > 0)
            out = out * (keep / len);
        return shoulder + out;
    }

    // Two bones from the shoulder: where the elbow goes so that the wrist reaches the target, bending
    // towards the pole. A target out of reach is pulled in to just within it (returned in reached).
    inline V3 ElbowFor(V3 shoulder, V3 target, float upper, float lower, V3 pole, V3* reached = nullptr)
    {
        V3 toTarget = target - shoulder;
        float d = Length(toTarget);
        V3 n = Normalized(toTarget, Normalized(pole, {0, 0, -1}));
        float most = (upper + lower) * 0.999f, least = std::fabs(upper - lower) * 1.001f + 1e-3f;
        d = d > most ? most : d < least ? least : d;
        if (reached)
            *reached = shoulder + n * d;
        float along = (upper * upper - lower * lower + d * d) / (2 * d);
        float h2 = upper * upper - along * along;
        float h = h2 > 0 ? std::sqrt(h2) : 0;
        V3 side = pole - n * Dot(pole, n);
        V3 bend = Normalized(side, Normalized(Cross(n, V3{0, 0, 1}), {1, 0, 0}));
        return shoulder + n * along + bend * h;
    }
}
