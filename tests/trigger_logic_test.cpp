#include "trigger_logic.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace leon;
int main() {
    AimBounds box{{-.3, 0, 3}, {.3, 1.8, 3.6}};
    assert(std::abs(TriggerRayDistance({0, 1.6, 0}, {0, 0, 1}, box, 4) - 3) < 1e-9);
    assert(TriggerRayDistance({1, 1.6, 0}, {0, 0, 1}, box, 4) < 0);
    assert(TriggerRayDistance({0, 1.6, 0}, {0, 0, 1}, box, 2.9) < 0);
    assert(TriggerRayDistance({0, 1.6, 3.2}, {0, 0, -1}, box, 4) == 0);
    TriggerRhythm timing;
    assert(!timing.Ready(false, .8, false, 8, 14, 0));
    assert(timing.Ready(false, .9, false, 8, 14, 0));
    assert(!timing.Ready(false, .8999, true, 8, 14, 0));
    assert(timing.Ready(false, .9, true, 8, 14, 0));
    assert(timing.Ready(false, .95, true, 8, 14, 0));
    assert(timing.Ready(false, 1, true, 8, 14, 0));
    for (int mode = 0; mode < 3; ++mode) {
        timing.Reset();
        int hits = 0;
        for (int tick = 0; tick < 2000; ++tick)
            hits += timing.Ready(true, 0, false, 8, 14, mode) ? 1 : 0;
        assert(hits >= 799 && hits <= 1400);
    }
    for (int cps : {1, 8, 14, 20}) {
        timing.Reset();
        int hits = 0;
        for (int tick = 0; tick < 2000; ++tick)
            hits += timing.Ready(true, 0, false, cps, cps, 0) ? 1 : 0;
        assert(std::abs(hits - cps * 100) <= 1);
    }
    for (int index = 0; index < 1000; ++index) {
        timing.Hit(true);
        assert(timing.Threshold(false) >= .848 && timing.Threshold(false) <= .944);
        assert(timing.Threshold(true) == .9);
    }
    timing.Reset();
    assert(!timing.Ready(true, 1, false, 1, 1, 0));
    TriggerAirTiming air(73);
    air.Observe(false, 1000);
    assert(air.Delay() >= 409 && air.Delay() <= 417);
    assert(!air.Allowed(true, false, 1001, .899, true));
    assert(!air.Allowed(true, false, 1001, .9, false));
    assert(air.Allowed(true, false, 1001, .9, true));
    assert(air.Allowed(true, false, 1379.99, .9, true));
    assert(!air.Allowed(true, false, 1380, .9, true));
    assert(!air.Allowed(true, false, 1408.9, 1, true));
    assert(air.Allowed(true, false, 1417, .9, false));
    assert(air.Allowed(false, false, 1001, .5, false));
    air.Observe(true, 1420);
    assert(air.Allowed(true, true, 1420, .9, false));
    air.Observe(false, 1450);
    assert(air.Duration(1451) == 1);
    air.Reset();
    air.Observe(false, 2000, 200, 200);
    assert(air.Delay() == 200);
    assert(air.Allowed(true, false, 2099, .9, true, 100));
    assert(!air.Allowed(true, false, 2100, .9, true, 100));
    assert(air.Allowed(true, false, 2200, .9, false, 100));
    timing.Hit(true, .75, .75);
    assert(timing.Threshold(false) == .75 && timing.Threshold(true) == .9);
    std::printf("Trigger ray intersection, range, cooldown, critical threshold, CPS rhythms and "
                "reset passed\n");
}
