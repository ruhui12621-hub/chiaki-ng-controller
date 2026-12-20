// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
// Xbox feedback references: hifihedgehog/PadForge (PadForge Contributors,
// 2025-2026, CC BY-NC-SA 4.0), via PadForgeTest. See docs/xbox-feedback.md
// for source revisions, C++ changes, license scope and verification.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <mutex>

// Direct Remote Play events, without a virtual HID report or audio device.
// All SDL writes belong to the GUI thread. Network callbacks only update values.
class XboxDirect
{
public:
    using Power = std::array<uint16_t, 4>; // low, high, left impulse, right impulse
private:
    // Vibration modes and time gates follow AtToImpulseTranslator.Evaluate.
    struct Effect {
        uint8_t mode = 0;
        uint8_t params[10] = {};
        uint16_t evaluate(uint8_t travel, uint64_t now) const {
            const auto *p = params;
            const unsigned region = travel * 10u / 256;
            unsigned speed = 0, gain = 0, divisor = 2;
            switch (mode) {
            case 0x06: // vibration above a travel threshold
                if (travel < p[2]) return 0;
                speed = p[0];
                gain = 257u * p[1];
                break;
            case 0x26: { // ten independent zones, three bits of amplitude each
                const unsigned zones = p[0] + 256u*p[1];
                if (!(zones & (1u << region))) return 0;
                const unsigned shift = 3*region;
                const unsigned word = p[2+shift/8] + 256u*p[3+shift/8];
                gain = (1+((word >> (shift%8)) & 7))*65535/8;
                speed = p[8];
                break;
            }
            case 0x23:
            case 0x27: {
                // Both endpoints of the active range must bracket this position.
                const unsigned zones = (p[0] + 256u*p[1]) & 1023;
                if (!(zones >> region) || !(zones & ((2u << region)-1))) return 0;
                speed = p[3];
                if (!speed) return 0;
                if (mode == 0x27) {
                    const unsigned a = 1+(p[2]&7), b = 1+((p[2]>>3)&7);
                    if (speed >= 50) return (a+b)*65535/16;
                    return ((now/(1000/speed))%2 ? b : a)*65535/8;
                }
                gain = 65535;
                divisor = 4;
                break;
            }
            default: return 0; // Xbox motors cannot apply a static resistance.
            }
            if (!speed) return 0;
            if (speed < 50) {
                const unsigned cycle = 1000/speed;
                if (now%cycle >= cycle/divisor) return 0;
            }
            return uint16_t(gain);
        }
    };
    std::mutex guard;
    Effect effects[2];
    double power[2] = {};
    uint8_t body[2] = {};
    uint64_t lastAudio = 0, lastBody = 0, lastEffect = 0;
    float bodyScale = 1, triggerScale = 1;
public:
    void clear() {
        std::lock_guard<std::mutex> lock(guard);
        lastAudio = lastEffect = lastBody = 0;
        for (int i=0;i<2;++i) { effects[i]={}; power[i]=0; body[i]=0; }
    }
    void intensity(bool triggers, float scale) {
        std::lock_guard<std::mutex> lock(guard);
        if (triggers) triggerScale=scale;
        else bodyScale=scale;
        if (scale == 0) {
            if (triggers) effects[0]=effects[1]=Effect{};
            else { power[0]=power[1]=0; body[0]=body[1]=0; }
        }
    }
    void rumble(uint8_t low, uint8_t high, uint64_t now) {
        std::lock_guard<std::mutex> lock(guard);
        if (!bodyScale) return;
        body[0]=low; body[1]=high; lastBody=now;
    }
    void triggers(uint8_t lm, const uint8_t *lp, uint8_t rm, const uint8_t *rp, uint64_t now) {
        std::lock_guard<std::mutex> lock(guard);
        if (!triggerScale) return;
        effects[0].mode=lm; effects[1].mode=rm;
        std::memcpy(effects[0].params,lp,10);
        std::memcpy(effects[1].params,rp,10);
        lastEffect=now;
    }
    // Chiaki's existing corrected 48 kHz S16 buffer, rear pair only.
    void audio(const uint8_t *bytes, int length, uint64_t now) {
        if (!bytes || length<=0 || length%8) return;
        std::lock_guard<std::mutex> lock(guard);
        if (!bodyScale) return;
        if (now-lastAudio>100) power[0]=power[1]=0;
        lastAudio=now;
        // PersonaHapticRumble.Follow at 48 kHz. Level and the silence floor
        // from HapticToneReducer are applied when the motors are read.
        static const double weight = 1-std::exp(-1./960.); // 20 ms
        for (int i=4; i<length; i+=8) {
            int16_t stereo[2];
            std::memcpy(stereo,bytes+i,4);
            for (int k=0;k<2;++k) {
                double amplitude = stereo[k]/32768.;
                power[k] += (amplitude*amplitude-power[k])*weight;
            }
        }
    }
    Power read(uint8_t l2, uint8_t r2, uint64_t now) {
        std::lock_guard<std::mutex> lock(guard);
        Power result{};
        for (int i=0;i<2;++i) {
            double audioGain = now-lastAudio<=100 ? 1.4*std::sqrt(power[i]) : 0;
            double normal = now-lastBody<=5000 ? body[i]/255. : 0;
            double magnitude = std::max(normal, audioGain<.02 ? 0. : std::min(1.,audioGain));
            result[i]=uint16_t(std::nearbyint(65535*magnitude*bodyScale));
            if (now-lastEffect<=5000)
                result[i+2]=uint16_t(effects[i].evaluate(i?r2:l2,now)*triggerScale);
        }
        return result;
    }
};
