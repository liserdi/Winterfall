#include "device_recovery.h"

#include <cstdlib>
#include <iostream>

namespace {
void Require(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << "\n";
        std::exit(1);
    }
}
} // namespace

int main() {
    using std::chrono::milliseconds;
    DeviceRecovery recovery;
    const auto start = DeviceRecovery::Clock::time_point{} + milliseconds(10000);
    const auto interval = DeviceRecovery::kRetryInterval;

    Require(!recovery.BeginAttempt(start), "no attempt while the device is healthy");

    recovery.MarkLost();
    Require(recovery.BeginAttempt(start), "first attempt after a loss is immediate");

    // One failed episode, polled every 10 ms for 6 seconds.
    int attempts = 0;
    for (int ms = 10; ms <= 6000; ms += 10) {
        recovery.MarkLost();
        if (recovery.BeginAttempt(start + milliseconds(ms))) ++attempts;
    }
    Require(attempts == 4, "failed attempts are spaced by the retry interval");
    Require(recovery.IsLost() && recovery.Attempts() == 5, "attempts are counted per loss");

    recovery.Succeeded();
    Require(!recovery.IsLost(), "success clears the lost state");

    // Lost again right after a success must not recreate on every iteration.
    const auto recovered = start + milliseconds(6000);
    recovery.MarkLost();
    Require(!recovery.BeginAttempt(recovered + milliseconds(1)), "quick re-loss is still paced");
    Require(recovery.BeginAttempt(recovered + interval), "quick re-loss retries after the interval");

    std::cout << "device recovery checks passed\n";
    return 0;
}
