#include "snow_engine.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include <d2d1helper.h>

namespace {
constexpr float kPi = 3.14159265358979323846f;
}

std::size_t SnowEngine::HeightCellCount(float width) {
    return static_cast<std::size_t>(std::max(1, static_cast<int>(std::ceil(width / kCellWidth))));
}

bool SnowEngine::Initialize(ID2D1DeviceContext* context, int screenWidth, int screenHeight) {
    if (!context || screenWidth <= 0 || screenHeight <= 0) return false;
    width_ = screenWidth;
    height_ = screenHeight;
    flakes_.resize(kFlakeCount);
    for (auto& flake : flakes_) Respawn(flake, width_, height_, true);
    return RecreateRenderResources(context);
}

bool SnowEngine::RecreateRenderResources(ID2D1DeviceContext* context) {
    if (!context) return false;
    flakeBrush_.Reset();
    snowFillBrush_.Reset();
    snowCrustBrush_.Reset();
    HRESULT hr = context->CreateSolidColorBrush(
        D2D1::ColorF(0.92f, 0.97f, 1.0f, 0.88f), flakeBrush_.ReleaseAndGetAddressOf());
    if (FAILED(hr)) return false;
    hr = context->CreateSolidColorBrush(
        D2D1::ColorF(0.82f, 0.91f, 0.99f, 0.96f), snowFillBrush_.ReleaseAndGetAddressOf());
    if (FAILED(hr)) return false;
    hr = context->CreateSolidColorBrush(
        D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.98f), snowCrustBrush_.ReleaseAndGetAddressOf());
    return SUCCEEDED(hr);
}

void SnowEngine::Respawn(Flake& flake, int screenWidth, int screenHeight, bool aboveScreen) {
    const float r = unit_(random_);
    flake.layer = static_cast<uint8_t>(r < 0.48f ? 0 : (r < 0.84f ? 1 : 2));
    if (flake.layer == 0) {
        flake.radius = 0.55f + unit_(random_) * 0.45f;
        flake.speed = 17.0f + unit_(random_) * 18.0f;
        flake.alpha = 0.28f + unit_(random_) * 0.18f;
        flake.sway = 4.0f + unit_(random_) * 6.0f;
    } else if (flake.layer == 1) {
        flake.radius = 0.9f + unit_(random_) * 0.65f;
        flake.speed = 27.0f + unit_(random_) * 25.0f;
        flake.alpha = 0.42f + unit_(random_) * 0.24f;
        flake.sway = 7.0f + unit_(random_) * 9.0f;
    } else {
        flake.radius = 1.35f + unit_(random_) * 0.95f;
        flake.speed = 38.0f + unit_(random_) * 30.0f;
        flake.alpha = 0.62f + unit_(random_) * 0.28f;
        flake.sway = 10.0f + unit_(random_) * 12.0f;
    }
    flake.x = unit_(random_) * static_cast<float>(std::max(1, screenWidth));
    flake.y = aboveScreen
        ? -unit_(random_) * 180.0f - flake.radius
        : unit_(random_) * static_cast<float>(std::max(1, screenHeight));
    flake.previousY = flake.y;
    flake.phase = unit_(random_) * 2.0f * kPi;
}

void SnowEngine::SetSurfaces(const std::vector<SnowSurface>& surfaces) {
    std::vector<SurfaceState> updated;
    updated.reserve(std::min<std::size_t>(surfaces.size(), 256));
    std::vector<bool> reusedPrevious(surfaces_.size(), false);

    for (const auto& bounds : surfaces) {
        const float surfaceWidth = bounds.right - bounds.left;
        if (surfaceWidth < 42.0f || bounds.y < -10000.0f || updated.size() >= 256) continue;

        SurfaceState state;
        state.bounds = bounds;
        std::size_t bestIndex = surfaces_.size();
        float bestScore = std::numeric_limits<float>::max();

        // Stable tracker IDs take priority over approximate geometry. This is
        // what keeps a minimap's snow profile when pixels inside it animate.
        if (bounds.id != 0) {
            for (std::size_t i = 0; i < surfaces_.size(); ++i) {
                if (reusedPrevious[i] || surfaces_[i].heights.empty()) continue;
                if (surfaces_[i].bounds.id == bounds.id) {
                    bestIndex = i;
                    break;
                }
            }
        } else {
            // Keep the legacy geometric fallback for future manually-authored
            // surfaces that do not yet have persistent IDs.
            for (std::size_t i = 0; i < surfaces_.size(); ++i) {
                if (reusedPrevious[i] || surfaces_[i].heights.empty()) continue;
                const auto& previous = surfaces_[i];
                const float dy = std::abs(previous.bounds.y - bounds.y);
                const float dl = std::abs(previous.bounds.left - bounds.left);
                const float dr = std::abs(previous.bounds.right - bounds.right);
                if (dy > 14.0f || dl > 96.0f || dr > 96.0f) continue;
                const float score = dy * 4.0f + dl + dr;
                if (score < bestScore) {
                    bestScore = score;
                    bestIndex = i;
                }
            }
        }

        if (bestIndex != surfaces_.size()) {
            reusedPrevious[bestIndex] = true;
            state.heights = std::move(surfaces_[bestIndex].heights);
            state.relaxed = std::move(surfaces_[bestIndex].relaxed);
        } else {
            state.heights.assign(HeightCellCount(surfaceWidth), 0.0f);
            state.relaxed = state.heights;
        }

        const std::size_t desiredCount = HeightCellCount(surfaceWidth);
        if (state.heights.size() != desiredCount && !state.heights.empty()) {
            const auto old = state.heights;
            state.heights.assign(desiredCount, 0.0f);
            for (std::size_t i = 0; i < desiredCount; ++i) {
                const float t = desiredCount > 1
                    ? static_cast<float>(i) / static_cast<float>(desiredCount - 1) : 0.0f;
                const float oldPos = t * static_cast<float>(old.size() - 1);
                const auto left = static_cast<std::size_t>(oldPos);
                const auto right = std::min(left + 1, old.size() - 1);
                const float fraction = oldPos - static_cast<float>(left);
                state.heights[i] = old[left] * (1.0f - fraction) + old[right] * fraction;
            }
            state.relaxed = state.heights;
        }
        updated.push_back(std::move(state));
    }
    surfaces_ = std::move(updated);
}

void SnowEngine::DepositSnow(SurfaceState& surface, float xLocal, float amount) {
    if (surface.heights.empty() || xLocal < 0.0f) return;
    const auto index = static_cast<std::size_t>(xLocal / kCellWidth);
    if (index >= surface.heights.size()) return;
    surface.heights[index] = std::min(kMaxSnowHeight, surface.heights[index] + amount);
}

void SnowEngine::RelaxSnow(SurfaceState& surface, float deltaSeconds) {
    if (surface.heights.size() < 3) return;
    surface.relaxed = surface.heights;
    constexpr float repose = 2.2f;
    const float transferRate = 0.10f * std::min(deltaSeconds, 0.8f);
    for (std::size_t i = 0; i + 1 < surface.heights.size(); ++i) {
        const float difference = surface.heights[i] - surface.heights[i + 1];
        if (difference > repose) {
            const float transfer = (difference - repose) * transferRate;
            surface.relaxed[i] -= transfer;
            surface.relaxed[i + 1] += transfer;
        } else if (difference < -repose) {
            const float transfer = (-difference - repose) * transferRate;
            surface.relaxed[i] += transfer;
            surface.relaxed[i + 1] -= transfer;
        }
    }
    for (float& value : surface.relaxed) value = std::clamp(value, 0.0f, kMaxSnowHeight);
    surface.heights.swap(surface.relaxed);
}

void SnowEngine::Update(float deltaSeconds, int screenWidth, int screenHeight) {
    if (paused_) return;
    width_ = std::max(1, screenWidth);
    height_ = std::max(1, screenHeight);
    const float dt = std::clamp(deltaSeconds, 0.001f, 0.033f);
    windPhase_ += dt * 0.28f;
    const float wind = std::sin(windPhase_) * 7.5f + std::sin(windPhase_ * 0.37f) * 3.5f;

    for (auto& flake : flakes_) {
        flake.previousY = flake.y;
        flake.phase += dt * (0.7f + static_cast<float>(flake.layer) * 0.25f);
        flake.x += (wind + std::sin(flake.phase) * flake.sway) * dt;
        flake.y += flake.speed * dt;

        SurfaceState* hitSurface = nullptr;
        float hitY = static_cast<float>(height_) + 1.0f;
        float hitX = 0.0f;
        const float previousBottom = flake.previousY + flake.radius * 0.75f;
        const float currentBottom = flake.y + flake.radius * 0.75f;

        for (auto& surface : surfaces_) {
            if (surface.heights.empty() || flake.x < surface.bounds.left || flake.x >= surface.bounds.right) continue;
            const float relativeX = flake.x - surface.bounds.left;
            const auto sample = std::min(
                static_cast<std::size_t>(relativeX / kCellWidth), surface.heights.size() - 1);
            const float collisionY = surface.bounds.y - surface.heights[sample];
            if (previousBottom <= collisionY + 1.0f && currentBottom >= collisionY - 1.0f && collisionY < hitY) {
                hitSurface = &surface;
                hitY = collisionY;
                hitX = relativeX;
            }
        }

        if (hitSurface) {
            DepositSnow(*hitSurface, hitX, 0.42f + flake.radius * 0.17f);
            ++collisionCount_;
            Respawn(flake, width_, height_, true);
            continue;
        }
        if (flake.y > static_cast<float>(height_) + 16.0f ||
            flake.x < -24.0f || flake.x > static_cast<float>(width_) + 24.0f) {
            Respawn(flake, width_, height_, true);
        }
    }

    for (auto& surface : surfaces_) RelaxSnow(surface, dt);
}

void SnowEngine::Render(ID2D1DeviceContext* context) {
    if (!context || !flakeBrush_ || !snowFillBrush_ || !snowCrustBrush_) return;

    for (const auto& surface : surfaces_) {
        for (std::size_t i = 0; i < surface.heights.size(); ++i) {
            const float height = surface.heights[i];
            if (height < 0.10f) continue;
            const float x0 = surface.bounds.left + static_cast<float>(i) * kCellWidth;
            const float x1 = std::min(surface.bounds.right, x0 + kCellWidth + 1.0f);
            const float y0 = surface.bounds.y - height;
            const D2D1_ROUNDED_RECT mound{
                D2D1::RectF(x0, y0, x1, surface.bounds.y + 1.0f),
                2.0f, std::min(2.0f, height * 0.45f)
            };
            snowFillBrush_->SetOpacity(0.88f);
            context->FillRoundedRectangle(mound, snowFillBrush_.Get());
            snowCrustBrush_->SetOpacity(0.46f + std::min(0.48f, height / 28.0f));
            context->DrawLine(D2D1::Point2F(x0 + 0.6f, y0 + 0.35f),
                              D2D1::Point2F(x1 - 0.6f, y0 + 0.35f),
                              snowCrustBrush_.Get(), 0.8f);
        }
    }

    for (const auto& flake : flakes_) {
        flakeBrush_->SetOpacity(flake.alpha);
        const D2D1_ELLIPSE dot{
            D2D1::Point2F(flake.x, flake.y), flake.radius, flake.radius
        };
        context->FillEllipse(dot, flakeBrush_.Get());
        if (flake.layer == 2 && flake.radius > 1.8f) {
            context->DrawLine(
                D2D1::Point2F(flake.x - flake.radius * 1.5f, flake.y),
                D2D1::Point2F(flake.x + flake.radius * 1.5f, flake.y),
                flakeBrush_.Get(), 0.45f);
        }
    }
}
