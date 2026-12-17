#pragma once
#include <math.h>
#include <stdint.h>
#include "RingBuffer.h"

// Turns a stream of raw IR readings into heartbeats.
//
// The pipeline, one sample at a time:
//   1. Finger check   - no finger means a tiny IR reading; reset and wait.
//   2. Remove DC      - a slow moving average tracks the steady baseline;
//                       subtracting it leaves only the pulse ("AC") part.
//   3. Smooth         - a light low-pass filter knocks off sample noise.
//   4. Detect         - a Schmitt trigger: arm when the wave dips below -h,
//                       fire a beat when it rises back above +h. h adapts to
//                       the signal's own amplitude, so it works for any skin,
//                       finger pressure or LED brightness.
//   5. Rate           - BPM is the average of the last few beat intervals.
class BeatDetector {
public:
    // Feed one sample. Returns true if it completed a heartbeat.
    bool update(uint32_t ir, uint32_t tMs) {
        if (ir < kFingerThreshold) {
            reset();
            return false;
        }
        if (!primed_) {  // start the baseline at the first reading, not at 0
            dc_ = ir;
            primed_ = true;
        }

        dc_ += (ir - dc_) * kDcAlpha;
        float ac = dc_ - ir;  // inverted: more blood absorbs more light, so the pulse is a dip in IR
        wave_ += (ac - wave_) * kSmoothAlpha;

        float size = fabsf(wave_);
        amplitude_ = size > amplitude_ ? size : amplitude_ * kAmplitudeDecay;
        float h = amplitude_ * 0.3f;
        if (h < kMinHysteresis) h = kMinHysteresis;

        if (wave_ < -h) armed_ = true;
        if (!armed_ || wave_ < h) return false;
        armed_ = false;

        uint32_t interval = tMs - lastBeatMs_;
        if (seenBeat_ && interval < kMinIntervalMs) return false;  // too soon: noise, not a heart
        bool plausible = seenBeat_ && interval <= kMaxIntervalMs;  // a long gap means we missed some
        lastBeatMs_ = tMs;
        seenBeat_ = true;
        if (!plausible) return false;

        intervals_.push(interval);
        return true;
    }

    // Beats per minute, averaged over recent beats. 0 until the first beat.
    float bpm() const {
        if (intervals_.size() == 0) return 0;
        uint32_t total = 0;
        for (size_t i = 0; i < intervals_.size(); i++) total += intervals_[i];
        return 60000.0f * intervals_.size() / total;
    }

    bool fingerPresent() const { return primed_; }

    void reset() { *this = BeatDetector(); }

private:
    static constexpr uint32_t kFingerThreshold = 50000;
    static constexpr float kDcAlpha = 0.02f;        // ~0.5 s time constant at 100 Hz
    static constexpr float kSmoothAlpha = 0.3f;
    static constexpr float kAmplitudeDecay = 0.995f;
    static constexpr float kMinHysteresis = 20.0f;  // ADC counts: ignore wiggles smaller than this
    static constexpr uint32_t kMinIntervalMs = 300;   // 200 BPM
    static constexpr uint32_t kMaxIntervalMs = 2000;  // 30 BPM

    bool primed_ = false;
    bool armed_ = false;
    bool seenBeat_ = false;
    float dc_ = 0, wave_ = 0, amplitude_ = 0;
    uint32_t lastBeatMs_ = 0;
    RingBuffer<uint32_t, 4> intervals_;
};
