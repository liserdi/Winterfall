#pragma once

#include <windows.h>
#include <d2d1_1.h>
#include <wrl/client.h>

#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

struct SnowSurface {
    float left = 0.0f;
    float right = 0.0f;
    float y = 0.0f;
    std::uint64_t id = 0;
};

class SnowEngine final {
public:
    SnowEngine() = default;
    ~SnowEngine() = default;
    SnowEngine(const SnowEngine&) = delete;
    SnowEngine& operator=(const SnowEngine&) = delete;

    bool Initialize(ID2D1DeviceContext* context, int screenWidth, int screenHeight);
    bool RecreateRenderResources(ID2D1DeviceContext* context);
    void SetSurfaces(const std::vector<SnowSurface>& surfaces);
    void Update(float deltaSeconds, int screenWidth, int screenHeight);
    void Render(ID2D1DeviceContext* context);

    void SetPaused(bool paused) noexcept { paused_ = paused; }
    bool IsPaused() const noexcept { return paused_; }
    std::size_t SurfaceCount() const noexcept { return surfaces_.size(); }
    std::uint64_t CollisionCount() const noexcept { return collisionCount_; }

private:
    struct Flake {
        float x = 0.0f;
        float y = 0.0f;
        float previousY = 0.0f;
        float radius = 1.0f;
        float speed = 30.0f;
        float sway = 1.0f;
        float phase = 0.0f;
        float alpha = 0.5f;
        uint8_t layer = 0;
    };

    struct SurfaceState {
        SnowSurface bounds;
        std::vector<float> heights;
        std::vector<float> relaxed;
        Microsoft::WRL::ComPtr<ID2D1PathGeometry> fillGeometry;
        Microsoft::WRL::ComPtr<ID2D1PathGeometry> topGeometry;
        bool geometryDirty = true;
    };

    void Respawn(Flake& flake, int screenWidth, int screenHeight, bool aboveScreen);
    void RelaxSnow(SurfaceState& surface, float deltaSeconds);
    void DepositSnow(SurfaceState& surface, float xLocal, float amount);
    static std::size_t HeightCellCount(float width);

    static constexpr float kCellWidth = 5.0f;
    static constexpr float kMaxSnowHeight = 20.0f;
    static constexpr std::size_t kFlakeCount = 360;

    std::mt19937 random_{std::random_device{}()};
    std::uniform_real_distribution<float> unit_{0.0f, 1.0f};
    std::vector<Flake> flakes_;
    std::vector<SurfaceState> surfaces_;
    float windPhase_ = 0.0f;
    int width_ = 1;
    int height_ = 1;
    bool paused_ = false;
    std::uint64_t collisionCount_ = 0;

    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> flakeBrush_;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> snowFillBrush_;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> snowCrustBrush_;
};
