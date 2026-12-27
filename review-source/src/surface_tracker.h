#pragma once

#include "hud_detector.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// Keeps a visual UI edge stable across small pixel/coordinate changes and
// short detection dropouts. IDs are stable for the lifetime of a monitor.
class HudSurfaceTracker final {
public:
    explicit HudSurfaceTracker(std::uint64_t idPrefix = 0) noexcept;

    std::vector<HudSurfaceCandidate> Update(
        const std::vector<HudSurfaceCandidate>& detections);
    void Reset() noexcept;
    std::size_t ActiveCount() const noexcept;

private:
    struct Track {
        HudSurfaceCandidate edge;
        unsigned hits = 0;
        unsigned misses = 0;
        bool confirmed = false;
    };

    std::uint64_t idPrefix_ = 0;
    std::uint64_t nextId_ = 1;
    std::vector<Track> tracks_;
};
