#pragma once

#include <chrono>

// Retry pacing for a lost graphics device. Attempts are spaced by at least
// kRetryInterval, even when the device is lost again right after a success.
class DeviceRecovery final {
public:
    using Clock = std::chrono::steady_clock;
    static constexpr std::chrono::milliseconds kRetryInterval{1500};

    bool IsLost() const noexcept { return lost_; }
    unsigned Attempts() const noexcept { return attempts_; }

    void MarkLost() noexcept {
        if (!lost_) attempts_ = 0;
        lost_ = true;
    }

    // Returns true when the caller should try to recreate the device now.
    bool BeginAttempt(Clock::time_point now) noexcept {
        if (!lost_ || (attempted_ && now - lastAttempt_ < kRetryInterval)) return false;
        attempted_ = true;
        lastAttempt_ = now;
        ++attempts_;
        return true;
    }

    void Succeeded() noexcept { lost_ = false; }

private:
    bool lost_ = false;
    bool attempted_ = false;
    unsigned attempts_ = 0;
    Clock::time_point lastAttempt_{};
};
