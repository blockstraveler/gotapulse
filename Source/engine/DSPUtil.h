#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace gp
{
constexpr float kPi = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;

inline float clampf (float x, float lo, float hi) { return std::min (hi, std::max (lo, x)); }
inline float lerp (float a, float b, float t) { return a + (b - a) * t; }

inline float softClip (float x) // smooth, bounded to about +-1
{
    x = clampf (x, -3.0f, 3.0f);
    return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}

inline float fastExp2 (float x) { return std::exp2 (x); }

// Asymmetrical clipper: the positive half saturates softly, the negative half
// hits a lower, harder ceiling. asym = 0 -> symmetric, 1 -> strongly lopsided.
inline float asymClip (float x, float asym)
{
    if (x >= 0.0f)
        return std::tanh (x);
    // negative half: lower ceiling and a sharper knee -> even harmonics
    const float ceiling = 1.0f - 0.7f * asym;
    const float n = 2.0f + 8.0f * asym;
    const float u = -x * (1.0f + 2.0f * asym) / ceiling;
    return -ceiling * u / std::pow (1.0f + std::pow (u, n), 1.0f / n);
}

struct Rng
{
    uint32_t s = 0x12345678u;
    explicit Rng (uint32_t seed = 0x12345678u) : s (seed ? seed : 1u) {}
    inline uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    inline float bipolar() { return (float) (int32_t) next() * (1.0f / 2147483648.0f); }
    inline float unipolar() { return (float) (next() >> 8) * (1.0f / 16777216.0f); }
};

struct PinkNoise // Paul Kellet's economy filter
{
    float b0 = 0, b1 = 0, b2 = 0;
    inline float process (float white)
    {
        b0 = 0.99765f * b0 + white * 0.0990460f;
        b1 = 0.96300f * b1 + white * 0.2965164f;
        b2 = 0.57000f * b2 + white * 1.0526913f;
        return (b0 + b1 + b2 + white * 0.1848f) * 0.2f;
    }
};

struct OnePole
{
    float z = 0.0f, a = 1.0f;
    void setCutoff (float hz, float fs) { a = 1.0f - std::exp (-kTwoPi * clampf (hz, 1.0f, 0.49f * fs) / fs); }
    void setTau (float seconds, float fs) { a = 1.0f - std::exp (-1.0f / std::max (1.0e-6f, seconds * fs)); }
    inline float lp (float x) { z += a * (x - z); return z; }
    inline float hp (float x) { z += a * (x - z); return x - z; }
    void reset (float v = 0.0f) { z = v; }
};

struct DcBlocker
{
    float x1 = 0, y1 = 0, r = 0.995f;
    inline float process (float x) { const float y = x - x1 + r * y1; x1 = x; y1 = y; return y; }
};

// Topology-preserving state-variable filter with optional saturation in the
// integrators so it can self-oscillate safely.
struct Svf
{
    float ic1 = 0, ic2 = 0;
    float g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0;
    float lp = 0, bp = 0, hp = 0;

    void set (float hz, float kDamp, float fs)
    {
        hz = clampf (hz, 10.0f, 0.45f * fs);
        g = std::tan (kPi * hz / fs);
        k = kDamp;
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    inline void process (float v0, bool saturate = true)
    {
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        if (saturate) { ic1 = 2.5f * softClip (ic1 * 0.4f); ic2 = 2.5f * softClip (ic2 * 0.4f); }
        lp = v2; bp = v1; hp = v0 - k * v1 - v2;
        if (! std::isfinite (ic1) || ! std::isfinite (ic2)) { ic1 = ic2 = 0; }
    }
    void reset() { ic1 = ic2 = lp = bp = hp = 0; }
};

// Resonance knob (0..1) -> SVF damping. Reaches slight negative damping at the
// top so the (saturated) filter self-oscillates like the hardware.
inline float resoToDamping (float q)
{
    q = clampf (q, 0.0f, 1.0f);
    return 1.6f * std::pow (1.0f - q, 1.6f) + 0.02f - 0.05f * q * q * q * q;
}

struct Schmitt
{
    bool high = false;
    // returns +1 on rising edge, -1 on falling edge, 0 otherwise
    inline int process (float v, float hi = 2.5f, float lo = 1.0f)
    {
        if (! high && v > hi) { high = true; return 1; }
        if (high && v < lo) { high = false; return -1; }
        return 0;
    }
};

struct DelayLine
{
    std::vector<float> buf;
    int mask = 0, w = 0;
    void init (int sizePow2) { buf.assign ((size_t) sizePow2, 0.0f); mask = sizePow2 - 1; w = 0; }
    inline void write (float x) { buf[(size_t) w] = x; w = (w + 1) & mask; }
    inline float read (float delaySamples) const // linear interpolation, delay >= 1
    {
        delaySamples = clampf (delaySamples, 1.0f, (float) (mask - 2));
        const float rp = (float) w - delaySamples;
        int i = (int) std::floor (rp);
        const float f = rp - (float) i;
        const float a = buf[(size_t) (i & mask)];
        const float b = buf[(size_t) ((i + 1) & mask)];
        return a + (b - a) * f;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); }
};

// Two-tap rotating-window pitch shifter.
struct PitchShifter
{
    DelayLine dl;
    float phase = 0.0f;
    float window = 2048.0f;
    void init() { dl.init (8192); phase = 0.0f; }
    inline float process (float x, float ratio)
    {
        dl.write (x);
        phase += (1.0f - ratio) / window;
        phase -= std::floor (phase);
        const float p2 = phase + 0.5f - std::floor (phase + 0.5f);
        const float a = dl.read (phase * window + 2.0f);
        const float b = dl.read (p2 * window + 2.0f);
        return a * std::sin (kPi * phase) + b * std::sin (kPi * p2);
    }
};
} // namespace gp
