#pragma once
#include <array>
#include "DSPUtil.h"

namespace gp
{
// Two-channel effects processor: channel 1 delay, channel 2 hall reverb.
// The whole processor runs on its own "DSP clock" that CLK MOD can slow down
// up to seven times, as in the hardware (lo-fi pitch/time warping, aliasing).
class FxProcessor
{
public:
    struct Params
    {
        int mode = 1;              // BPF / DBL / PCH
        float time = 0.5f, tune = 0.5f, fb = 0.4f;     // already include CV
        float clockFactor = 1.0f;  // 1 .. 1/7
        float mad = 0.0f;          // MAD! pin, volts
    };
    struct Out { float dly = 0, rev = 0, l = 0, r = 0; bool stereo = false; bool clip = false; };

    void prepare (double sampleRate);
    void reset();
    Out process (float dlyIn, float revIn, const Params& p);

private:
    void tick (float dlyIn, float revIn, const Params& p);

    double fs = 48000.0;
    float clkPhase = 0.0f;
    // held (zero-order) values between DSP-clock ticks
    float outDly = 0, outRev = 0, outL = 0, outR = 0, outTap2 = 0;

    // delay channel
    DelayLine dl;
    float t1 = 0.25f, t2 = 0.25f;    // smoothed times, seconds
    Svf fbFilter;
    PitchShifter dlyShift;
    float madTime = 0.0f, madTimer = 0.0f;
    Rng rng { 0xBADC0DEu };

    // reverb channel: 8-line FDN with input diffusers
    static constexpr int N = 8;
    std::array<DelayLine, N> lines;
    std::array<float, N> lineLen {};
    std::array<OnePole, N> damp;
    std::array<DelayLine, 4> diff;
    std::array<float, 4> diffLen {};
    PitchShifter revShift;
    float revFbSum = 0.0f;
    float lfoPh = 0.0f;
    DcBlocker dcD, dcR;
};
} // namespace gp
