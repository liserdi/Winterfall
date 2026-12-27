#include "surface_tracker.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace {
constexpr int kMaximumVerticalDrift = 14;
constexpr int kMaximumEndpointDrift = 128;
constexpr unsigned kDropoutGraceFrames = 8;
constexpr unsigned kConfirmationHits = 2;
constexpr float kGeometrySmoothing = 0.38f;

float OverlapRatio(const HudSurfaceCandidate& a, const HudSurfaceCandidate& b) noexcept {
    const int overlap = std::max(0, std::min(a.right, b.right) - std::max(a.left, b.left));
    const int shorterWidth = std::max(1, std::min(a.right - a.left, b.right - b.left));
    return static_cast<float>(overlap) / static_cast<float>(shorterWidth);
}

float WidthRatio(const HudSurfaceCandidate& a, const HudSurfaceCandidate& b) noexcept {
    const float aWidth = static_cast<float>(std::max(1, a.right - a.left));
    const float bWidth = static_cast<float>(std::max(1, b.right - b.left));
    return std::max(aWidth, bWidth) / std::min(aWidth, bWidth);
}

bool CanMatch(const HudSurfaceCandidate& previous,
              const HudSurfaceCandidate& current) noexcept {
    if (std::abs(previous.y - current.y) > kMaximumVerticalDrift) return false;
    if (WidthRatio(previous, current) > 1.65f) return false;

    const int leftDelta = std::abs(previous.left - current.left);
    const int rightDelta = std::abs(previous.right - current.right);
    const float overlap = OverlapRatio(previous, current);

    // Overlap handles small resizing and normal UI animation. The bounded
    // endpoint path also allows a panel to shift without losing its identity.
    return overlap >= 0.42f ||
           (leftDelta <= kMaximumEndpointDrift && rightDelta <= kMaximumEndpointDrift &&
            leftDelta + rightDelta <= 176);
}

float MatchScore(const HudSurfaceCandidate& previous,
                 const HudSurfaceCandidate& current) noexcept {
    const float leftDelta = static_cast<float>(std::abs(previous.left - current.left));
    const float rightDelta = static_cast<float>(std::abs(previous.right - current.right));
    const float verticalDelta = static_cast<float>(std::abs(previous.y - current.y));
    const float overlapPenalty = (1.0f - OverlapRatio(previous, current)) * 48.0f;
    return verticalDelta * 4.0f + (leftDelta + rightDelta) * 0.45f + overlapPenalty;
}
} // namespace

HudSurfaceTracker::HudSurfaceTracker(std::uint64_t idPrefix) noexcept
    : idPrefix_(idPrefix & 0xFFFFFFFF00000000ull) {}

std::vector<HudSurfaceCandidate> HudSurfaceTracker::Update(
    const std::vector<HudSurfaceCandidate>& detections) {
    std::vector<bool> matched(tracks_.size(), false);

    // Process the strongest candidates first so noisy short-lived edges do not
    // steal an existing track from a more convincing panel border.
    std::vector<HudSurfaceCandidate> ordered = detections;
    std::stable_sort(ordered.begin(), ordered.end(), [](const auto& a, const auto& b) {
        if (a.confidence != b.confidence) return a.confidence > b.confidence;
        const int widthA = a.right - a.left;
        const int widthB = b.right - b.left;
        return widthA > widthB;
    });

    for (const auto& detection : ordered) {
        if (detection.right - detection.left < 42) continue;

        std::size_t bestIndex = tracks_.size();
        float bestScore = std::numeric_limits<float>::max();
        for (std::size_t i = 0; i < tracks_.size(); ++i) {
            if (matched[i] || !CanMatch(tracks_[i].edge, detection)) continue;
            const float score = MatchScore(tracks_[i].edge, detection);
            if (score < bestScore) {
                bestScore = score;
                bestIndex = i;
            }
        }

        if (bestIndex == tracks_.size()) {
            if (tracks_.size() >= 128) continue;
            Track track;
            track.edge = detection;
            track.edge.id = idPrefix_ | (nextId_++ & 0xFFFFFFFFull);
            track.hits = 1;
            tracks_.push_back(track);
            matched.push_back(true);
            continue;
        }

        matched[bestIndex] = true;
        Track& track = tracks_[bestIndex];
        track.edge.left = static_cast<int>(std::lround(
            track.edge.left * (1.0f - kGeometrySmoothing) + detection.left * kGeometrySmoothing));
        track.edge.right = static_cast<int>(std::lround(
            track.edge.right * (1.0f - kGeometrySmoothing) + detection.right * kGeometrySmoothing));
        track.edge.y = static_cast<int>(std::lround(
            track.edge.y * (1.0f - kGeometrySmoothing) + detection.y * kGeometrySmoothing));
        track.edge.confidence = std::max(track.edge.confidence * 0.75f, detection.confidence);
        track.hits = std::min(track.hits + 1, 1000u);
        track.misses = 0;
        if (track.hits >= kConfirmationHits) track.confirmed = true;
    }

    // Keep the last known geometry during brief capture/detection dropouts.
    // This prevents SnowEngine from deleting a surface and its snow profile.
    for (std::size_t i = tracks_.size(); i > 0; --i) {
        Track& track = tracks_[i - 1];
        if (i - 1 < matched.size() && matched[i - 1]) continue;
        ++track.misses;
        if (track.misses > kDropoutGraceFrames) {
            tracks_.erase(tracks_.begin() + static_cast<std::ptrdiff_t>(i - 1));
        }
    }

    std::vector<HudSurfaceCandidate> active;
    active.reserve(tracks_.size());
    for (const auto& track : tracks_) {
        if (!track.confirmed || track.misses > kDropoutGraceFrames) continue;
        HudSurfaceCandidate edge = track.edge;
        // Confidence fades only for diagnostics/ranking; the physical surface
        // remains available for the full dropout grace period.
        edge.confidence *= 1.0f - 0.035f * static_cast<float>(track.misses);
        active.push_back(edge);
    }

    std::sort(active.begin(), active.end(), [](const auto& a, const auto& b) {
        if (a.y != b.y) return a.y < b.y;
        return a.left < b.left;
    });
    return active;
}

void HudSurfaceTracker::Reset() noexcept {
    tracks_.clear();
    nextId_ = 1;
}

std::size_t HudSurfaceTracker::ActiveCount() const noexcept {
    return static_cast<std::size_t>(std::count_if(tracks_.begin(), tracks_.end(), [](const Track& track) {
        return track.confirmed && track.misses <= kDropoutGraceFrames;
    }));
}
