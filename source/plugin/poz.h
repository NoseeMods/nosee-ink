// Nosee Ink: holds the player's body in a T while a tattoo is placed. The game builds every bone from an animation
// frame; for the player's skeleton it is given an empty frame instead, in which every bone falls back to its rest
// pose, and only the arms, what surrounds the shoulders and the thighs get a rotation of their own: the legs stand a
// little apart, or a tattoo between them could be seen from nowhere. The skin then has the shape the tattoo surface was
// made from. While the player draws on the skin the arms and legs stay at rest too. The bones under the skin of the shoulder turn along: with the arm alone the shoulder caves in.
#pragma once
#include "oyun.h"
#include "yerlesim.h"

namespace poz {
using yer::V3;

struct Q { float x = 0, y = 0, z = 0, w = 1; };
inline Q operator*(Q a, Q b)
{
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
inline Q inv(Q q) { return {-q.x, -q.y, -q.z, q.w}; }
inline V3 rot(Q q, V3 v)
{
    const V3 u{q.x, q.y, q.z}, t = yer::cross(u, v) * 2;
    return v + t * q.w + yer::cross(u, t);
}
inline Q about(V3 v) // a turn about v, as many radians as v is long
{
    const float a = yer::len(v), s = a > 1e-6f ? std::sin(a / 2) / a : 0.5f;
    return {v.x * s, v.y * s, v.z * s, std::cos(a / 2)};
}
inline Q between(V3 a, V3 b) // the shortest turn from a to b
{
    a = yer::norm(a); b = yer::norm(b);
    const float d = yer::dot(a, b);
    if (d < -0.9999f) return {0, 0, 1, 0};
    const V3 c = yer::cross(a, b);
    const float s = std::sqrt((1 + d) * 2);
    return {c.x / s, c.y / s, c.z / s, s / 2};
}

constexpr int kMaxBones = 4096;
enum Bone { L_UPPER, L_FORE, L_HAND, R_UPPER, R_FORE, R_HAND, kArmBones, L_THIGH = kArmBones, L_CALF, L_FOOT, R_THIGH, R_CALF, R_FOOT, kBones };
// The tag of a bone is made from its name: the ELF hash of "SKEL_L_THIGH" and so on, modulo 0xFE8F, plus 0x170.
constexpr uint32_t kTags[kBones] = {0x93f1, 0xd1ab, 0x872e, 0xb3f1, 0xd3ab, 0x590e, 0xffc6, 0xd750, 0xb18e, 0x1ae4, 0xa930, 0x836e};
constexpr float kDroop = 0.2792527f; // 16 degrees: the arms hang a little below level, a shoulder has no room for more
constexpr float kTwist[2] = {-0.05533f, 0.05882f}; // upper and lower arm, about their own length
// Turns of the bones around the left shoulder, as a vector in degrees in the ped's own space; the right side is its mirror
// image. arac/omuz.py finds those that stretch and bend the skin of both bodies the least.
struct Soft { const char* name; float v[3]; };
constexpr Soft kSoft[] = {
    {"SKEL_L_Clavicle", {-2.12f, 4.01f, -1.80f}},
    {"BM_L_Forearm", {-17.84f, 3.30f, -21.42f}},
    {"BM_L_Brachioradialis", {0.89f, -2.03f, 3.45f}},
    {"MH_L_ElbowCrease", {1.75f, 2.83f, -1.42f}},
    {"MH_L_ElbowUpper", {-0.68f, 2.16f, -2.48f}},
    {"BM_L_UpperArm", {1.14f, 1.74f, -1.75f}},
    {"MH_L_Bicep", {-0.70f, 4.48f, -1.43f}},
    {"BM_L_UpperArmLo", {4.06f, -0.54f, 1.82f}},
    {"MH_L_TricepLower", {-0.67f, 1.52f, -1.83f}},
    {"BM_L_Bicep", {1.99f, 3.14f, -0.96f}},
    {"BM_L_Tricep", {1.94f, 2.46f, -1.69f}},
    {"BM_L_Clavicle", {2.45f, -6.75f, 0.33f}},
    {"MH_L_ArmPit", {0.37f, 0.47f, 0.29f}},
    {"BM_L_DeltoidMid", {5.20f, -4.23f, -1.71f}},
    {"MH_L_HumerusHead", {-1.42f, 3.24f, -1.18f}},
    {"BM_L_DeltoidFront", {-0.97f, -1.74f, 2.03f}},
    {"BM_L_DeltoidBack", {0.22f, -4.19f, -1.10f}},
    {"BM_L_Scapula", {-1.57f, -2.60f, 1.04f}},
    {"BM_L_Trapezius", {-2.53f, -3.71f, 2.04f}},
    {"MH_L_Teres", {2.20f, 0.17f, 1.64f}},
    {"BM_L_Pectoralis", {1.63f, -0.04f, -1.10f}},
    {"BM_L_PectoralisLo", {-4.02f, 1.54f, -12.44f}},
    {"BM_L_Spine4", {-0.41f, -0.34f, -0.77f}},
    {"BM_L_Spine3", {0.30f, 2.44f, -2.24f}},
    {"MH_L_Latissimus", {2.15f, 11.32f, 1.07f}},
};
constexpr int kSofts = int(std::size(kSoft)), kSoftBones = kSofts * 2;
constexpr uint32_t tag_of(const char* name, bool right)
{
    uint32_t h = 0;
    for (int i = 0; name[i]; ++i) {
        char c = name[i];
        if (right && c == 'L' && i && name[i - 1] == '_' && name[i + 1] == '_') c = 'R';
        if (c >= 'a' && c <= 'z') c -= 32;
        h = (h << 4) + uint8_t(c);
        if (const uint32_t g = h & 0xF0000000) h ^= g >> 24, h &= ~g;
    }
    return h % 0xFE8F + 0x170;
}
static_assert(tag_of("SKEL_L_UpperArm", false) == 0x93f1 && tag_of("SKEL_L_UpperArm", true) == 0xb3f1);
constexpr float kApart = 0.2443461f; // 14 degrees, each leg

struct Arm { V3 s, e, w, s2, e2; Q upper, fore; }; // shoulder, elbow, wrist at rest; shoulder and elbow in the T; the two turns
inline Arm g_arm[2];
struct Leg { V3 h, a, a2; Q turn; }; // hip and ankle at rest, the ankle afterwards, the turn
inline Leg g_leg[2];
inline std::atomic<bool> g_legs{false}; // they were found and are turned
inline std::atomic<uintptr_t> g_skel{0};
inline std::atomic<bool> g_on{false}, g_ready{false}, g_failed{false};
inline std::atomic<uint32_t> g_runs{0};
inline std::atomic<bool> g_rest{false};  // hold the rest pose itself: there the skin lies exactly where the surface is, see posed_now() in nosee_ink.cpp
inline std::atomic<bool> g_known{false}; // g_arm holds this body's arms
inline int g_restarts = 0;
inline int g_bone[kBones] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1}; // set before g_on
inline Q g_local[kBones];
inline V3 g_at_rest[kBones];            // where these bones are in the rest pose, in the ped's space
inline std::atomic<uint32_t> g_rest_known{0}; // which of them, a bit each
inline std::array<int, kSoftBones> g_soft_bone = [] { std::array<int, kSoftBones> a; a.fill(-1); return a; }(); // left, right, left ...; -1: this body has none, or it is left as it is
inline Q g_soft[kSoftBones];
inline int g_count = 0;

using FnPose = void (*)(uintptr_t skel, const void* values, const void* places);
inline FnPose o_pose = nullptr;

inline int bones(uintptr_t s)
{
    int n = 0;
    const uint32_t parts = *reinterpret_cast<uint32_t*>(s + 0x14);
    if (parts > 8) return 0;
    for (uint32_t i = 0; i < parts; ++i) n += *reinterpret_cast<uint16_t*>(*reinterpret_cast<uintptr_t*>(s + 0x18 + 8 * i) + 0x6C);
    return n;
}
inline int parent(uintptr_t s, int i)
{
    const int split = *reinterpret_cast<int*>(s + 0x1D0);
    const uintptr_t t = split <= i ? s + 0x198 : *reinterpret_cast<uintptr_t*>(s + 0x18) + 0x40;
    return (*reinterpret_cast<const int16_t**>(t))[i - (split <= i ? split : 0)];
}
struct Xf { Q r; V3 p; float pad; V3 s; float pad2; };
static_assert(sizeof(Xf) == 48);
inline const Xf* object(uintptr_t s, int i) // where the last build put bone i
{
    const uintptr_t b = *reinterpret_cast<uintptr_t*>(s);
    const intptr_t n = *reinterpret_cast<int*>(s + 0x1D8);
    const int16_t k = reinterpret_cast<const int16_t*>(b + n * 96 + 0x30)[i];
    return k < 0 ? nullptr : reinterpret_cast<const Xf*>(b + n * 48 + 0x30) + k;
}

// From the rest pose the skeleton is in now: the turns that put both arms out to the sides.
inline bool solve(uintptr_t s)
{
    for (int a = 0; a < 2; ++a) {
        const int u = g_bone[a * 3], f = g_bone[a * 3 + 1], h = g_bone[a * 3 + 2];
        if (u < 0 || f < 0 || h < 0 || std::max({u, f, h}) >= g_count) return false;
        const int pu = parent(s, u), pf = parent(s, f), ph = parent(s, h);
        if (pu < 0 || pf < 0 || ph < 0) return false;
        const Xf *xu = object(s, u), *xf = object(s, f), *xh = object(s, h), *xpu = object(s, pu), *xpf = object(s, pf), *xph = object(s, ph);
        if (!xu || !xf || !xh || !xpu || !xpf || !xph) return false;
        Arm& r = g_arm[a];
        r.s = xu->p; r.e = xf->p; r.w = xh->p;
        const float l1 = yer::len(r.e - r.s), l2 = yer::len(r.w - r.e);
        if (!(l1 > 0.15f && l1 < 0.45f && l2 > 0.12f && l2 < 0.45f) || std::fabs(r.s.x) < 0.05f) return false;
        const float side = r.s.x < 0 ? -1.f : 1.f;
        const V3 out{side * std::cos(kDroop), 0, -std::sin(kDroop)};
        r.upper = about(out * (side * kTwist[0])) * between(r.e - r.s, out);
        r.fore = about(out * (side * kTwist[1])) * between(r.w - r.e, out);
        // the collarbone carries the arm; the others are helpers under the skin
        Q collar;
        r.s2 = r.s;
        for (int k = 0; k < kSofts; ++k) {
            int& b = g_soft_bone[k * 2 + (side < 0)];
            const int pb = b < 0 || b >= g_count ? -1 : parent(s, b);
            const Xf *xb = pb < 0 ? nullptr : object(s, b), *xpb = pb < 0 ? nullptr : object(s, pb);
            if (!xb || !xpb || (k == 0 && b != pu)) { b = -1; continue; }
            const float* v = kSoft[k].v;
            const Q turn = about(V3{v[0], v[1] * side, v[2] * side} * 0.01745329f);
            g_soft[k * 2 + (side < 0)] = inv(xpb->r) * (turn * xb->r);
            if (k == 0) collar = turn, r.s2 = xb->p + rot(turn, r.s - xb->p);
        }
        r.e2 = r.s2 + rot(r.upper, r.e - r.s);
        // object = parent * local; what hangs between shoulder and elbow turns with the upper arm, below it with the lower
        g_local[a * 3] = inv(collar * xpu->r) * (r.upper * xu->r);
        g_local[a * 3 + 1] = inv(r.upper * xpf->r) * (r.fore * xf->r);
        g_local[a * 3 + 2] = inv(r.fore * xph->r) * (r.fore * xh->r);
    }
    return true;
}

// The same for the legs. The feet stay level. Without them the pose holds with the legs as they are.
inline bool solve_legs(uintptr_t s)
{
    for (int l = 0; l < 2; ++l) {
        const int* b = g_bone + L_THIGH + l * 3;
        for (int i = 0; i < 3; ++i) if (b[i] < 0 || b[i] >= g_count) return false;
        const int pt = parent(s, b[0]), pf = parent(s, b[2]);
        if (pt < 0 || pf < 0) return false;
        const Xf *t = object(s, b[0]), *c = object(s, b[1]), *f = object(s, b[2]), *xt = object(s, pt), *xf = object(s, pf);
        if (!t || !c || !f || !xt || !xf) return false;
        const float up = t->p.z - c->p.z, low = c->p.z - f->p.z, side = t->p.x < 0 ? -1.f : 1.f;
        if (!(up > 0.25f && up < 0.6f && low > 0.25f && low < 0.6f) || std::fabs(t->p.x) < 0.03f || std::fabs(t->p.x) > 0.2f || (l && (t->p.x < 0) == (g_leg[0].h.x < 0))) return false;
        Leg& r = g_leg[l];
        r.h = t->p; r.a = f->p;
        r.turn = between({0, 0, -1}, {side * std::sin(kApart), 0, -std::cos(kApart)});
        r.a2 = r.h + rot(r.turn, r.a - r.h);
        g_local[L_THIGH + l * 3] = inv(xt->r) * (r.turn * t->r);
        g_local[L_FOOT + l * 3] = inv(r.turn * xf->r) * f->r;
    }
    return true;
}

alignas(16) inline uint16_t g_none[kMaxBones * 6]; // every bone: "value 0", which is the empty one
inline bool hold(uintptr_t s)
{
    __try {
        static thread_local uint16_t places[kMaxBones * 6];
        alignas(16) float v[(1 + kBones + kSoftBones) * 4];
        memset(v, 0xFF, 16);
        const int n = bones(s);
        if (n <= 0 || n > kMaxBones) return false;
        if (!g_ready.load(std::memory_order_acquire)) {
            g_count = n;
            o_pose(s, v, g_none);
            uint32_t known = 0;
            for (int i = 0; i < kBones; ++i) if (g_bone[i] >= 0 && g_bone[i] < n) if (const Xf* x = object(s, g_bone[i])) g_at_rest[i] = x->p, known |= 1u << i;
            g_rest_known.store(known, std::memory_order_release);
            if (!solve(s)) return false;
            g_legs.store(solve_legs(s), std::memory_order_release);
            g_known.store(true, std::memory_order_release);
            g_ready.store(true, std::memory_order_release);
        }
        if (n != g_count) return false;
        if (g_rest.load(std::memory_order_acquire)) {
            o_pose(s, v, g_none);
            g_runs.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
        memcpy(v + 4, g_local, sizeof g_local);
        memcpy(v + 4 * (1 + kBones), g_soft, sizeof g_soft);
        const bool legs = g_legs.load(std::memory_order_relaxed);
        auto ours = [&](int i) { return i < kArmBones || (legs && i != L_CALF && i != R_CALF); };
        for (int i = 0; i < kBones; ++i) if (ours(i)) places[g_bone[i] * 6 + 1] = uint16_t(4 * (i + 1));
        for (int i = 0; i < kSoftBones; ++i) if (g_soft_bone[i] >= 0) places[g_soft_bone[i] * 6 + 1] = uint16_t(4 * (1 + kBones + i));
        o_pose(s, v, places);
        for (int i = 0; i < kBones; ++i) if (ours(i)) places[g_bone[i] * 6 + 1] = 0;
        for (int b : g_soft_bone) if (b >= 0) places[b * 6 + 1] = 0;
        g_runs.fetch_add(1, std::memory_order_relaxed);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline void h_pose(uintptr_t skel, const void* values, const void* places)
{
    if (g_on.load(std::memory_order_acquire) && skel == g_skel.load(std::memory_order_acquire) && !g_failed.load(std::memory_order_relaxed)) {
        if (hold(skel)) return;
        g_failed.store(true);
    }
    o_pose(skel, values, places);
}
inline bool install() { return hook(S_POSE, reinterpret_cast<void*>(&h_pose), reinterpret_cast<void**>(&o_pose), "poz"); }

inline bool begin(const Ped& p, uintptr_t entity)
{
    g_on.store(false);
    g_ready.store(false);
    g_failed.store(false);
    g_runs.store(0);
    g_skel.store(seh_ptr(S_SKEL, entity));
    if (!o_pose || !g_skel.load()) return false;
    for (int i = 0; i < kBones; ++i) {
        Call c(0x41A551CEC0BD72F7, {p.lo, p.hi, kTags[i]});
        g_bone[i] = int(c.u32(uint32_t(-1)));
        if (i < kArmBones && (g_bone[i] < 0 || g_bone[i] >= kMaxBones)) return logf("kemik %x bulunamadi", kTags[i]), false;
    }
    for (int i = 0; i < kSoftBones; ++i) {
        Call c(0x41A551CEC0BD72F7, {p.lo, p.hi, tag_of(kSoft[i / 2].name, i & 1)});
        g_soft_bone[i] = int(c.u32(uint32_t(-1)));
        if (g_soft_bone[i] >= kMaxBones) g_soft_bone[i] = -1;
    }
    g_on.store(true, std::memory_order_release);
    return true;
}
inline void end() { g_on.store(false); }
// Other clothes give the body another skeleton, with other bone numbers: start over on the new one. True: it did.
inline bool keep(const Ped& p, uintptr_t entity, double dt)
{
    static double wait = 0;
    if (!o_pose || (wait -= dt) > 0) return false;
    const uintptr_t now = seh_ptr(S_SKEL, entity);
    if (!now || (now == g_skel.load() && !g_failed.load() && g_on.load()) || g_restarts >= 40) return false;
    wait = 0.1;
    ++g_restarts;
    const uint32_t runs = g_runs.load();
    const bool ok = begin(p, entity);
    g_runs.store(runs);
    return ok;
}

// --- from the surface at rest to the body in the T ------------------------------------------------------------

struct Frame { // which way the surface stands in the ped's own space
    float c = -1, s = 0;
    V3 turn(V3 v) const { return {v.x * c - v.y * s, v.x * s + v.y * c, v.z}; }
};
inline float smooth(float a, float b, float x) { const float t = std::clamp((x - a) / (b - a), 0.f, 1.f); return t * t * (3 - 2 * t); }

inline V3 leg_to_ped(V3 q)
{
    if (!g_legs.load(std::memory_order_acquire)) return q;
    for (const Leg& l : g_leg) {
        if ((q.x < 0) != (l.h.x < 0)) continue;
        const float w1 = smooth(-0.04f, 0.10f, l.h.z - q.z), w2 = smooth(-0.04f, 0.03f, l.a.z - q.z);
        if (w1 <= 0) return q;
        const V3 leg = l.h + rot(l.turn, q - l.h), foot = l.a2 + (q - l.a);
        return q + (leg + (foot - leg) * w2 - q) * w1;
    }
    return q;
}
inline V3 to_ped(const Frame& f, V3 p, bool posed)
{
    const V3 q = f.turn(p);
    if (!posed) return q;
    for (const Arm& a : g_arm) {
        if ((q.x < 0) != (a.s.x < 0)) continue;
        const V3 du = yer::norm(a.e - a.s), df = yer::norm(a.w - a.e);
        const float t = yer::dot(q - a.s, du);
        auto off = [&](V3 from, V3 dir, float most) { return yer::len(q - from - dir * std::clamp(yer::dot(q - from, dir), 0.f, most)); };
        const float away = std::min(off(a.s, du, yer::len(a.e - a.s)), off(a.e, df, yer::len(a.w - a.e) + 0.18f)); // the hip is no arm
        const float w1 = smooth(0, 0.09f, t) * smooth(-0.02f, 0.05f, std::fabs(q.x) - std::fabs(a.s.x)) * (1 - smooth(0.13f, 0.18f, away));
        if (w1 <= 0) return leg_to_ped(q);
        const float w2 = smooth(-0.04f, 0.04f, yer::dot(q - a.e, df));
        const V3 p1 = a.s2 + rot(a.upper, q - a.s), p2 = a.e2 + rot(a.fore, q - a.e);
        const V3 arm = p1 + (p2 - p1) * w2;
        return q + (arm - q) * w1;
    }
    return leg_to_ped(q);
}
// The surface's facing against the skeleton's: the joints of both arms lie inside the surface only one way round.
inline Frame facing(const yer::Mesh& m)
{
    Frame best;
    float cost = FLT_MAX, worst = 0;
    for (int k = 0; k < 4; ++k) {
        const Frame f{k == 0 ? 1.f : k == 2 ? -1.f : 0.f, k == 1 ? 1.f : k == 3 ? -1.f : 0.f};
        float sum = 0;
        for (const Arm& a : g_arm) for (V3 j : {a.s, a.e, a.w}) {
            float d = FLT_MAX;
            for (V3 v : m.np) d = std::min(d, yer::len(f.turn(v) - j));
            sum += d / 6;
        }
        worst = std::max(worst, sum);
        if (sum < cost) cost = sum, best = f;
    }
    logf("govde yonu: cos %.0f sin %.0f, eklem uzakligi %.3f m (en kotu %.3f)", best.c, best.s, cost, worst);
    return best;
}

} // namespace poz
