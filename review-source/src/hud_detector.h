#pragma once

#include <cstdint>
#include <vector>

struct HudSurfaceCandidate {
    int left = 0;
    int right = 0;
    int y = 0;
    float confidence = 0.0f;
    std::uint64_t id = 0;
};

// Finds visible horizontal edges in captured desktop pixels only.
// It does not inspect process memory, application internals, or game files.
class HudSurfaceDetector final {
public:
    std::vector<HudSurfaceCandidate> Detect(const std::uint8_t* bgra,
                                            unsigned width,
                                            unsigned height,
                                            unsigned stride,
                                            int roiLeft,
                                            int roiTop,
                                            int roiRight,
                                            int roiBottom) const;
};
