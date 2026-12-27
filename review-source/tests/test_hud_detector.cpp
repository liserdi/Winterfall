#include "hud_detector.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <vector>

namespace {
constexpr unsigned kWidth = 1200;
constexpr unsigned kHeight = 800;
constexpr unsigned kStride = kWidth * 4;

void SetPixel(std::vector<std::uint8_t>& pixels, int x, int y, std::uint8_t value) {
    if (x < 0 || y < 0 || x >= static_cast<int>(kWidth) || y >= static_cast<int>(kHeight)) return;
    auto* pixel = pixels.data() + static_cast<std::size_t>(y) * kStride + static_cast<std::size_t>(x) * 4u;
    pixel[0] = pixel[1] = pixel[2] = value;
    pixel[3] = 255;
}

void FillRect(std::vector<std::uint8_t>& pixels, int left, int top,
              int right, int bottom, std::uint8_t value) {
    for (int y = top; y < bottom; ++y)
        for (int x = left; x < right; ++x)
            SetPixel(pixels, x, y, value);
}

void DrawRing(std::vector<std::uint8_t>& pixels, int cx, int cy,
              float radius, std::uint8_t value) {
    for (int y = 0; y < static_cast<int>(kHeight); ++y) {
        for (int x = 0; x < static_cast<int>(kWidth); ++x) {
            const float dx = static_cast<float>(x - cx);
            const float dy = static_cast<float>(y - cy);
            const float distance = std::sqrt(dx * dx + dy * dy);
            if (std::abs(distance - radius) < 1.6f) SetPixel(pixels, x, y, value);
        }
    }
}

bool HasEdge(const std::vector<HudSurfaceCandidate>& found,
             int left, int right, int yMin, int yMax) {
    return std::any_of(found.begin(), found.end(), [&](const HudSurfaceCandidate& edge) {
        return edge.left <= left + 8 && edge.right >= right - 8 &&
               edge.y >= yMin && edge.y <= yMax;
    });
}
} // namespace

int main() {
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(kStride) * kHeight, 28);

    // Concentric scene trim is deliberately long and horizontal in places,
    // but it is curved and has no rectangular panel frame.
    DrawRing(pixels, 600, 430, 210.0f, 170);
    DrawRing(pixels, 600, 430, 250.0f, 155);
    DrawRing(pixels, 600, 430, 285.0f, 190);

    // Three framed UI regions: a side panel, a central dialog, and a bottom toolbar.
    FillRect(pixels, 910, 80, 1160, 280, 115);
    FillRect(pixels, 420, 315, 790, 520, 92);
    FillRect(pixels, 260, 710, 940, 790, 130);

    // UI-like short horizontal strokes representing digits and icon details.
    for (int row = 0; row < 4; ++row) {
        const int y = 8 + row * 6;
        for (int x = 40; x < 420; x += 24)
            FillRect(pixels, x, y, x + 11 + (row % 2) * 5, y + 2, 220);
    }

    HudSurfaceDetector detector;
    const auto found = detector.Detect(pixels.data(), kWidth, kHeight, kStride,
                                       0, 0, static_cast<int>(kWidth), static_cast<int>(kHeight));

    const bool sidePanel = HasEdge(found, 910, 1160, 75, 90);
    const bool centerDialog = HasEdge(found, 420, 790, 310, 325);
    const bool bottomToolbar = HasEdge(found, 260, 940, 705, 720);
    const bool rejectedTopGlyphs = std::none_of(found.begin(), found.end(), [](const auto& edge) {
        return edge.y < 32;
    });
    const bool rejectedCenterScene = std::none_of(found.begin(), found.end(), [](const auto& edge) {
        const float centerX = (edge.left + edge.right) * 0.5f;
        const bool belongsToDialog = edge.left <= 430 && edge.right >= 780 &&
                                     edge.y >= 300 && edge.y <= 535;
        return !belongsToDialog && centerX > 320.0f && centerX < 880.0f &&
               edge.y > 160 && edge.y < 670 && (edge.right - edge.left) > 100;
    });

    for (const auto& edge : found) {
        std::cout << "edge=" << edge.left << "," << edge.right << "," << edge.y << "\n";
    }
    std::cout << "qualified UI edges=" << found.size()
              << " sidePanel=" << sidePanel
              << " centerDialog=" << centerDialog
              << " bottomToolbar=" << bottomToolbar
              << " rejectedSceneContours=" << rejectedCenterScene
              << " rejectedTopGlyphs=" << rejectedTopGlyphs << "\n";

    return sidePanel && centerDialog && bottomToolbar && rejectedCenterScene && rejectedTopGlyphs ? 0 : 1;
}
