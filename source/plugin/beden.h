// Nosee Ink: which body the tattoos belong to, from what the game answers in every frame.
// Loading a save makes a new body, and the game drops our pictures with everything else it had loaded: only then are they
// handed over again. That another body is the player for a while proves nothing: the two switch, and other mods hook the
// game's answer and name somebody else for a frame or for seconds. Handing over and painting anew takes 16 ms and more.
#pragma once
#include "oyun.h"

namespace beden {
constexpr double kSure = 0.5; // seconds another body has to stay before it is believed
struct Watch {
    Ped body, maybe;
    uintptr_t at = 0;
    double since = 0;
    bool held = false; // this tick goes on with the body before
    bool gone = false; // another one, and the one before is no longer in the game
    bool other = false;
    // p, e: the body of this tick and its place in memory, changed to those that count. meant: we asked for another one ourselves.
    template <class Find> void see(Ped& p, uintptr_t& e, double dt, bool meant, Find&& find)
    {
        held = gone = other = false;
        if (!e) return;
        if (!body || p == body) return body = p, at = e, since = 0, maybe = {}, void();
        const uintptr_t still = find(body);
        if (!meant && still && still == at) {
            since = p == maybe ? since + dt : 0;
            maybe = p;
            if (since < kSure) return held = true, p = body, e = at, void();
        }
        other = true;
        gone = !meant && (!still || still != at);
        body = p, at = e, since = 0, maybe = {};
    }
};
} // namespace beden
