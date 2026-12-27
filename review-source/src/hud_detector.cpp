#include "hud_detector.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <iterator>

namespace {
float Luminance(const std::uint8_t* pixel) noexcept {
    return 0.114f * pixel[0] + 0.587f * pixel[1] + 0.299f * pixel[2];
}

float PixelLuminance(const std::uint8_t* pixels, unsigned stride, int x, int y) noexcept {
    const auto* pixel = pixels + static_cast<std::size_t>(y) * stride + static_cast<std::size_t>(x) * 4u;
    return Luminance(pixel);
}

bool Overlaps(const HudSurfaceCandidate& a, const HudSurfaceCandidate& b) noexcept {
    const int overlap = std::max(0, std::min(a.right, b.right) - std::max(a.left, b.left));
    const int shorter = std::max(1, std::min(a.right - a.left, b.right - b.left));
    return static_cast<float>(overlap) / static_cast<float>(shorter) >= 0.78f;
}

bool HasVerticalSupport(const std::uint8_t* pixels, unsigned width, unsigned height,
                        unsigned stride, int edgeX, int edgeY) noexcept {
    if (edgeX < 4 || edgeX >= static_cast<int>(width) - 4) return false;

    const int top = std::max(3, edgeY - 10);
    const int bottom = std::min(static_cast<int>(height) - 3, edgeY + 10);
    int strong = 0;
    int sampled = 0;
    for (int y = top; y <= bottom; y += 2) {
        const float left = PixelLuminance(pixels, stride, edgeX - 4, y);
        const float right = PixelLuminance(pixels, stride, edgeX + 4, y);
        if (std::abs(left - right) >= 12.0f) ++strong;
        ++sampled;
    }
    return sampled >= 6 && strong * 2 >= sampled;
}

} // namespace

std::vector<HudSurfaceCandidate> HudSurfaceDetector::Detect(
    const std::uint8_t* bgra, unsigned width, unsigned height, unsigned stride,
    int roiLeft, int roiTop, int roiRight, int roiBottom) const {
    std::vector<HudSurfaceCandidate> raw;
    if (!bgra || width < 80 || height < 40 || stride < width * 4u) return raw;

    roiLeft = std::clamp(roiLeft, 3, static_cast<int>(width) - 4);
    roiRight = std::clamp(roiRight, roiLeft + 1, static_cast<int>(width) - 3);
    roiTop = std::clamp(roiTop, 3, static_cast<int>(height) - 4);
    roiBottom = std::clamp(roiBottom, roiTop + 1, static_cast<int>(height) - 3);

    // The detector intentionally favours the clear, continuous borders of UI panels.
    // Small text strokes, number glyphs, and isolated scene contours are not surfaces.
    constexpr int kXStep = 2;
    constexpr int kYStep = 2;
    constexpr float kContrastThreshold = 13.0f;
    constexpr int kMinimumRunWidth = 76;
    constexpr int kMaximumGap = 6;

    for (int y = roiTop; y < roiBottom; y += kYStep) {
        int runStart = -1;
        int lastStrongX = -1;
        int runSamples = 0;
        int gap = 0;
        float contrastSum = 0.0f;

        const auto finishRun = [&]() {
            if (runStart >= 0 && lastStrongX - runStart >= kMinimumRunWidth) {
                const int runWidth = lastStrongX - runStart + kXStep;
                const float density = static_cast<float>(runSamples * kXStep) /
                                      static_cast<float>(std::max(1, runWidth));
                if (density >= 0.78f) {
                    const float averageContrast = contrastSum / static_cast<float>(std::max(1, runSamples));
                    raw.push_back({
                        runStart,
                        std::min(lastStrongX + kXStep, roiRight),
                        y,
                        std::clamp((averageContrast / 64.0f) * density, 0.0f, 1.0f)
                    });
                }
            }
            runStart = -1;
            lastStrongX = -1;
            runSamples = 0;
            gap = 0;
            contrastSum = 0.0f;
        };

        for (int x = roiLeft; x < roiRight; x += kXStep) {
            const float above = PixelLuminance(bgra, stride, x, y - 1);
            const float below = PixelLuminance(bgra, stride, x, y + 1);
            const float contrast = std::abs(above - below);
            if (contrast >= kContrastThreshold) {
                if (runStart < 0) runStart = x;
                lastStrongX = x;
                ++runSamples;
                contrastSum += contrast;
                gap = 0;
            } else if (runStart >= 0) {
                gap += kXStep;
                if (gap > kMaximumGap) finishRun();
            }
        }
        finishRun();

    }

    // Merge close scan rows before testing panel geometry.
    std::sort(raw.begin(), raw.end(), [](const auto& a, const auto& b) {
        if (a.y != b.y) return a.y < b.y;
        return a.left < b.left;
    });
    std::vector<HudSurfaceCandidate> merged;
    merged.reserve(raw.size());
    for (const auto& candidate : raw) {
        auto found = merged.end();
        for (auto it = merged.rbegin(); it != merged.rend(); ++it) {
            if (candidate.y - it->y > 5) break;
            if (Overlaps(*it, candidate)) {
                found = std::prev(it.base());
                break;
            }
        }
        if (found == merged.end()) {
            merged.push_back(candidate);
        } else {
            const float oldWeight = std::max(1.0f, static_cast<float>(found->right - found->left));
            const float newWeight = static_cast<float>(candidate.right - candidate.left);
            found->y = static_cast<int>((found->y * oldWeight + candidate.y * newWeight) /
                                        (oldWeight + newWeight));
            found->left = std::min(found->left, candidate.left);
            found->right = std::max(found->right, candidate.right);
            found->confidence = std::max(found->confidence, candidate.confidence);
        }
    }

    std::vector<HudSurfaceCandidate> accepted;
    accepted.reserve(std::min<std::size_t>(merged.size(), 64));
    for (const auto& candidate : merged) {
        const bool leftWall = HasVerticalSupport(bgra, width, height, stride, candidate.left, candidate.y);
        const bool rightWall = HasVerticalSupport(bgra, width, height, stride, candidate.right, candidate.y);
        const int runWidth = candidate.right - candidate.left;
        const float xLeft = static_cast<float>(candidate.left) / static_cast<float>(width);
        const float xRight = static_cast<float>(candidate.right) / static_cast<float>(width);
        const float yRatio = static_cast<float>(candidate.y) / static_cast<float>(height);

        // UI is usually attached to a screen edge. In the central area, require
        // a real framed panel: both vertical sides must continue past the horizontal edge.
        // This rejects long but curved floor trim and isolated scene decorations.
        const bool leftDocked = xLeft <= 0.12f && runWidth >= 112 && yRatio >= 0.07f && yRatio <= 0.82f;
        const bool rightDocked = xRight >= 0.82f && runWidth >= 112 && yRatio >= 0.04f && yRatio <= 0.82f;
        const bool bottomDocked = yRatio >= 0.87f && runWidth >= 132;
        const bool topBorder = candidate.y <= 4 && runWidth >= static_cast<int>(width * 0.28f);
        const bool framedPanel = runWidth >= 132 && leftWall && rightWall;

        if ((yRatio >= 0.04f && (leftDocked || rightDocked || bottomDocked || framedPanel)) || topBorder) {
            accepted.push_back(candidate);
        }
    }

    // Prefer strong, broad UI ledges. The cap bounds per-frame collision work.
    std::sort(accepted.begin(), accepted.end(), [](const auto& a, const auto& b) {
        if (a.confidence != b.confidence) return a.confidence > b.confidence;
        return (a.right - a.left) > (b.right - b.left);
    });
    if (accepted.size() > 64) accepted.resize(64);
    std::sort(accepted.begin(), accepted.end(), [](const auto& a, const auto& b) {
        if (a.y != b.y) return a.y < b.y;
        return a.left < b.left;
    });
    return accepted;
}
