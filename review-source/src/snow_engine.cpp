#include "snow_engine.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include <d2d1helper.h>

namespace {
constexpr float kPi = 3.14159265358979323846f;

void AddSmoothSegments(ID2D1GeometrySink* sink,
                       const std::vector<D2D1_POINT_2F>& points) noexcept {
    if (!sink || points.size() < 2) return;
    for (std::size_t i = 0; i + 1 < points.size(); ++i) {
        const auto& p0 = points[i];
        const auto& p1 = points[i + 1];
        const auto& previous = i == 0 ? points[i] : points[i - 1];
        const auto& next = i + 2 < points.size() ? points[i + 2] : points[i + 1];
        D2D1_BEZIER_SEGMENT segment{};
        segment.point1 = D2D1::Point2F(
            p0.x + (p1.x - previous.x) / 6.0f,
            p0.y + (p1.y - previous.y) / 6.0f);
        segment.point2 = D2D1::Point2F(
            p1.x - (next.x - p0.x) / 6.0f,
            p1.y - (next.y - p0.y) / 6.0f);
        segment.point3 = p1;
        sink->AddBezier(segment);
    }
}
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
    if (amount <= 0.0f) return;
    const float position = xLocal / kCellWidth - 0.5f;
    bool changed = false;
    const auto add = [&](std::size_t index, float weight) {
        if (weight <= 0.0f || index >= surface.heights.size()) return;
        const float previous = surface.heights[index];
        surface.heights[index] = std::min(
            kMaxSnowHeight, previous + amount * weight);
        changed = changed || surface.heights[index] > previous;
    };
    if (position <= 0.0f) {
        add(0, 1.0f);
    } else if (position >= static_cast<float>(surface.heights.size() - 1)) {
        add(surface.heights.size() - 1, 1.0f);
    } else {
        const auto left = static_cast<std::size_t>(position);
        const float fraction = position - static_cast<float>(left);
        add(left, 1.0f - fraction);
        add(left + 1, fraction);
    }
    if (changed) surface.geometryDirty = true;
}

void SnowEngine::RelaxSnow(SurfaceState& surface, float deltaSeconds) {
    if (surface.heights.size() < 3) return;
    surface.relaxed = surface.heights;
    constexpr float repose = 0.9f;
    const float transferRate = 1.2f * std::min(deltaSeconds, 0.033f);
    bool changed = false;
    for (std::size_t i = 0; i + 1 < surface.heights.size(); ++i) {
        const float difference = surface.heights[i] - surface.heights[i + 1];
        if (difference > repose) {
            const float transfer = (difference - repose) * transferRate;
            surface.relaxed[i] -= transfer;
            surface.relaxed[i + 1] += transfer;
            changed = changed || transfer > 0.001f;
        } else if (difference < -repose) {
            const float transfer = (-difference - repose) * transferRate;
            surface.relaxed[i] += transfer;
            surface.relaxed[i + 1] -= transfer;
            changed = changed || transfer > 0.001f;
        }
    }
    for (float& value : surface.relaxed) value = std::clamp(value, 0.0f, kMaxSnowHeight);
    if (changed) surface.geometryDirty = true;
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

    Microsoft::WRL::ComPtr<ID2D1Factory> factory;
    context->GetFactory(factory.GetAddressOf());
    if (!factory) return;

    for (auto& surface : surfaces_) {
        if (surface.heights.empty()) continue;
        float maxHeight = 0.0f;
        for (const float height : surface.heights) maxHeight = std::max(maxHeight, height);
        if (maxHeight < 0.10f) continue;

        if (surface.geometryDirty || !surface.fillGeometry || !surface.topGeometry) {
            surface.fillGeometry.Reset();
            surface.topGeometry.Reset();
            std::vector<D2D1_POINT_2F> points;
            points.reserve(surface.heights.size());
            for (std::size_t i = 0; i < surface.heights.size(); ++i) {
                const float x = std::min(
                    surface.bounds.right,
                    surface.bounds.left + (static_cast<float>(i) + 0.5f) * kCellWidth);
                points.push_back(D2D1::Point2F(x, surface.bounds.y - surface.heights[i]));
            }

            Microsoft::WRL::ComPtr<ID2D1PathGeometry> fillGeometry;
            Microsoft::WRL::ComPtr<ID2D1GeometrySink> fillSink;
            HRESULT hr = factory->CreatePathGeometry(fillGeometry.GetAddressOf());
            if (SUCCEEDED(hr)) hr = fillGeometry->Open(fillSink.GetAddressOf());
            if (SUCCEEDED(hr)) {
                fillSink->BeginFigure(
                    D2D1::Point2F(surface.bounds.left, surface.bounds.y),
                    D2D1_FIGURE_BEGIN_FILLED);
                fillSink->AddLine(points.front());
                AddSmoothSegments(fillSink.Get(), points);
                fillSink->AddLine(D2D1::Point2F(surface.bounds.right, surface.bounds.y));
                fillSink->EndFigure(D2D1_FIGURE_END_CLOSED);
                hr = fillSink->Close();
            }

            Microsoft::WRL::ComPtr<ID2D1PathGeometry> topGeometry;
            Microsoft::WRL::ComPtr<ID2D1GeometrySink> topSink;
            if (SUCCEEDED(hr)) hr = factory->CreatePathGeometry(topGeometry.GetAddressOf());
            if (SUCCEEDED(hr)) hr = topGeometry->Open(topSink.GetAddressOf());
            if (SUCCEEDED(hr)) {
                topSink->BeginFigure(points.front(), D2D1_FIGURE_BEGIN_HOLLOW);
                AddSmoothSegments(topSink.Get(), points);
                topSink->EndFigure(D2D1_FIGURE_END_OPEN);
                hr = topSink->Close();
            }
            if (SUCCEEDED(hr)) {
                surface.fillGeometry = std::move(fillGeometry);
                surface.topGeometry = std::move(topGeometry);
                surface.geometryDirty = false;
            } else {
                continue;
            }
        }

        snowFillBrush_->SetOpacity(0.88f);
        context->FillGeometry(surface.fillGeometry.Get(), snowFillBrush_.Get());
        snowCrustBrush_->SetOpacity(0.46f + std::min(0.48f, maxHeight / 28.0f));
        context->DrawGeometry(surface.topGeometry.Get(), snowCrustBrush_.Get(), 0.8f);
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
