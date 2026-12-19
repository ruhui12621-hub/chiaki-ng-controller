// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
#include "xboxdirect.h"
#include <cassert>
#include <cstdio>

int main()
{
    XboxDirect mixer;
    const XboxDirect::Power idle{};
    int16_t buffer[480][4]{};
    for (auto &frame : buffer)
        frame[0] = frame[1] = 32000;
    auto feed = [&](uint64_t t) { mixer.audio(reinterpret_cast<uint8_t *>(buffer), sizeof(buffer), t); };
    feed(10);
    assert(mixer.read(0, 0, 10) == idle);
    for (auto &frame : buffer) frame[2] = -32768;
    feed(20);
    auto power = mixer.read(0, 0, 20);
    assert(power[0] == std::nearbyint(65535 * 1.4 * std::sqrt(1 - std::exp(-0.5))) && !power[1]);
    mixer.rumble(12, 64, 20);
    assert(mixer.read(0, 0, 20)[0] == power[0] && mixer.read(0, 0, 20)[1] == 64 * 257);
    assert(mixer.read(0, 0, 121)[0] == 12 * 257);
    for (auto &frame : buffer) { frame[2] = 0; frame[3] = -32768; }
    feed(150);
    assert(mixer.read(0, 0, 150)[1] == power[0]);
    uint8_t left[10] = {60, 100, 90}, right[10] = {0, 2, 0, 0, 0, 56, 0, 0, 80};
    mixer.triggers(6, left, 0x26, right, 200);
    assert(!mixer.read(89, 229, 200)[2] && !mixer.read(89, 229, 200)[3]);
    assert(mixer.read(90, 255, 200)[2] == 25700 && mixer.read(90, 255, 200)[3] == 65535);
    uint8_t zone[10] = {1, 2, 56, 10};
    mixer.triggers(0x23, zone, 0x27, zone, 200);
    assert(mixer.read(100, 100, 200)[2] == 65535 && mixer.read(100, 100, 225)[2] == 0);
    assert(mixer.read(100, 100, 200)[3] == 8191 && mixer.read(100, 100, 300)[3] == 65535);
    assert(mixer.read(255, 255, 5201) == idle);
    mixer.intensity(true, 0);
    mixer.intensity(false, 0);
    mixer.rumble(255, 255, 5300);
    mixer.triggers(6, left, 6, left, 5300);
    feed(5300);
    assert(mixer.read(255, 255, 5300) == idle);
    mixer.intensity(true, 1);
    mixer.intensity(false, 1);
    mixer.rumble(255, 255, 5400);
    mixer.triggers(0x21, left, 5, left, 5400);
    assert(mixer.read(255, 255, 5400)[2] == 0);
    mixer.clear();
    assert(mixer.read(255, 255, 5400) == idle);
    std::puts("Xbox direct audio, rumble, trigger and release checks passed");
}
