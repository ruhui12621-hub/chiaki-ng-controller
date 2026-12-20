#pragma once

// Standalone retries end at the first handshake. OBS can also recover a lost session.
class ObsRetry
{
public:
    enum class Phase { Idle, Discovering, Connecting, Connected, Backoff };
    Phase phase = Phase::Idle;
    int failures = 0;

    bool manual = false;
    void start(bool standalone = false) { manual = standalone; failures = 0; phase = Phase::Discovering; }
    void stop() { manual = false; phase = Phase::Idle; }
    bool begin()
    {
        if (phase != Phase::Discovering) return false;
        phase = Phase::Connecting;
        return true;
    }
    void connected()
    {
        if (phase != Phase::Connecting) return;
        if (manual) return stop();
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
