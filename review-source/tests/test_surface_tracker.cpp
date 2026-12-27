#include "surface_tracker.h"

#include <cstdlib>
#include <iostream>
#include <vector>

namespace {
void Require(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << "\n";
        std::exit(1);
    }
}

HudSurfaceCandidate Edge(int left, int right, int y, float confidence = 0.85f) {
    HudSurfaceCandidate edge;
    edge.left = left;
    edge.right = right;
    edge.y = y;
    edge.confidence = confidence;
    return edge;
}
} // namespace

int main() {
    HudSurfaceTracker tracker(0x1234000000000000ull);

    // A new edge must be seen twice before it becomes a physical surface.
    auto active = tracker.Update({Edge(100, 420, 160)});
    Require(active.empty(), "new one-frame detections are not yet confirmed");

    active = tracker.Update({Edge(101, 421, 161)});
    Require(active.size() == 1, "repeated detection becomes active");
    const std::uint64_t stableId = active.front().id;
    Require(stableId != 0, "tracker assigns a stable non-zero ID");
    Require((stableId & 0xFFFFFFFF00000000ull) == 0x1234000000000000ull,
            "tracker retains its monitor-specific ID prefix");

    // Small geometry changes update the same track rather than creating a new one.
    active = tracker.Update({Edge(104, 424, 163)});
    Require(active.size() == 1 && active.front().id == stableId,
            "small edge movement preserves identity");
    Require(active.front().y >= 160 && active.front().y <= 163,
            "geometry is smoothed instead of jumping");

    // Temporary detection misses retain the existing surface and its ID.
    for (int i = 0; i < 6; ++i) {
        active = tracker.Update({});
        Require(active.size() == 1 && active.front().id == stableId,
                "short dropout preserves the surface");
    }

    // Reappearance before the grace period expires resumes the same track.
    active = tracker.Update({Edge(108, 428, 164)});
    Require(active.size() == 1 && active.front().id == stableId,
            "surface reacquisition preserves identity and snow binding");

    // A second distant edge receives its own ID and cannot steal the first track.
    tracker.Update({Edge(108, 428, 164), Edge(700, 1030, 500)});
    active = tracker.Update({Edge(108, 428, 164), Edge(700, 1030, 500)});
    Require(active.size() == 2, "distinct ledges remain distinct");
    Require(active[0].id != active[1].id, "distinct ledges receive different IDs");

    // Expired surfaces are eventually removed instead of lingering forever.
    HudSurfaceTracker expiryTracker(0x5678000000000000ull);
    expiryTracker.Update({Edge(50, 300, 100)});
    expiryTracker.Update({Edge(50, 300, 100)});
    for (int i = 0; i < 8; ++i) active = expiryTracker.Update({});
    Require(active.size() == 1, "surface remains through the configured grace period");
    active = expiryTracker.Update({});
    Require(active.empty(), "surface is removed after the grace period");

    // A foreground-window change resets surface identity but keeps IDs unique.
    tracker.Reset();
    active = tracker.Update({Edge(100, 420, 160)});
    Require(active.empty(), "reset tracker requires fresh confirmation");
    active = tracker.Update({Edge(100, 420, 160)});
    Require(active.size() == 1, "surface is reacquired after reset");
    Require(active.front().id != stableId, "reset does not recycle a previous surface ID");

    std::cout << "surface tracker checks passed\n";
    return 0;
}
