#include "../app/streaming/video/decodertracking.h"
#include <cassert>
#include <cstdint>
struct Timing { uint64_t submit; uint32_t rtp; };
int main() {
    eclipse::FrameTracker<Timing, 32> tracker;
    Timing timing {};
    tracker.insert(1, {100, 0xffffffffu});
    tracker.insert(2, {200, 0});
    assert(tracker.take(2, timing) && timing.submit == 200 && timing.rtp == 0);
    assert(tracker.take(1, timing) && timing.submit == 100);
    assert(!tracker.take(1, timing));
    for (int i = 3; i < 36; ++i) tracker.insert(i, {uint64_t(i), 0});
    assert(tracker.size() == 32);
    assert(!tracker.take(3, timing));
    assert(tracker.take(35, timing));
    assert(tracker.take(4, timing));
    tracker.clear();
    assert(!tracker.take(5, timing));
    tracker.insert(36, {400, 1});
    assert(tracker.take(36, timing) && timing.submit == 400);
    uint64_t delta = 0;
    assert(!eclipse::latencyDelta(0, 100, delta));
    assert(!eclipse::latencyDelta(200, 100, delta));
    assert(eclipse::latencyDelta(100, 100, delta) && delta == 0);
    assert(eclipse::latencyDelta(100, 120, delta) && delta == 20);
}
