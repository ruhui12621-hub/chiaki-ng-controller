#pragma once

// One budget per OBS-managed session. A real handshake resets the budget.
class ObsRetry
{
public:
    enum class Phase { Idle, Discovering, Connecting, Connected, Backoff };
    Phase phase = Phase::Idle;
    int failures = 0;

    void start() { failures = 0; phase = Phase::Discovering; }
    void stop() { phase = Phase::Idle; }
    bool begin()
    {
        if (phase != Phase::Discovering) return false;
        phase = Phase::Connecting;
        return true;
    }
    void connected()
    {
        if (phase != Phase::Connecting) return;
        phase = Phase::Connected;
        failures = 0;
    }
    int failed()
    {
        if (phase != Phase::Connecting && phase != Phase::Connected) return 0;
        if (++failures > 3) {
            stop();
            return -1;
        }
        phase = Phase::Backoff;
        return 2000 << (failures - 1);
    }
    void resume()
    {
        if (phase == Phase::Backoff) phase = Phase::Discovering;
    }
};
