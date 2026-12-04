#include "Fx.h"
#include <cmath>

namespace gp
{
void FxProcessor::prepare (double sampleRate)
{
    fs = sampleRate;
    dl.init (1 << 18);
    dlyShift.init();
    revShift.init();
    static const float base[N] = { 1116, 1356, 1422, 1617, 1188, 1491, 1277, 1557 };
    for (int i = 0; i < N; ++i)
    {
        lines[(size_t) i].init (1 << 15);
        lineLen[(size_t) i] = base[i] * (float) (fs / 44100.0);
    }
    static const float dbase[4] = { 142, 107, 379, 277 };
    for (int i = 0; i < 4; ++i)
    {
        diff[(size_t) i].init (2048);
        diffLen[(size_t) i] = dbase[i] * (float) (fs / 44100.0);
    }
    reset();
}

void FxProcessor::reset()
{
    dl.clear();
    for (auto& l : lines) l.clear();
    for (auto& d : diff) d.clear();
    for (auto& d : damp) d.reset();
    fbFilter.reset();
    outDly = outRev = outL = outR = outTap2 = 0.0f;
    clkPhase = 0.0f;
}

FxProcessor::Out FxProcessor::process (float dlyIn, float revIn, const Params& p)
{
    Out o;
    // AD converter: hard clip at the converter's range
    o.clip = std::abs (dlyIn) > 6.0f || std::abs (revIn) > 6.0f;
    dlyIn = clampf (dlyIn, -7.0f, 7.0f);
    revIn = clampf (revIn, -7.0f, 7.0f);

    clkPhase += clampf (p.clockFactor, 1.0f / 7.0f, 1.0f);
    while (clkPhase >= 1.0f)
    {
        clkPhase -= 1.0f;
        tick (dlyIn, revIn, p);
    }
    o.dly = outDly; o.rev = outRev;
    o.stereo = p.mode == 1 && p.mad > 5.0f;
    o.l = outL; o.r = outR;
    return o;
}

void FxProcessor::tick (float dlyIn, float revIn, const Params& p)
{
    const float sr = (float) fs; // nominal rate of the DSP clock
    const float mad = clampf (p.mad / 10.0f, 0.0f, 1.0f);
    const bool madness = (p.mode != 1) && mad > 0.02f;

    // ---------------- delay channel ----------------
    float target1 = 0.01f * std::exp2 (clampf (p.time, 0.0f, 1.0f) * 7.0f); // 10 ms .. 1.28 s
    if (madness)
    {
        madTimer -= 1.0f / sr;
        if (madTimer <= 0.0f)
        {
            madTimer = (0.04f + 0.3f * rng.unipolar()) / (0.3f + mad);
            madTime = rng.unipolar();
        }
        target1 = lerp (target1, 0.005f + madTime * 1.2f, mad);
    }
    const float slew = 1.0f - std::exp (-1.0f / (0.08f * sr)); // tape-like time glide
    t1 += (target1 - t1) * slew;
    const float target2 = 0.01f * std::exp2 (clampf (p.tune, 0.0f, 1.0f) * 7.0f);
    t2 += (target2 - t2) * slew;

    const float tap1 = dl.read (t1 * sr);
    float wet = tap1, fbSig = tap1, tap2 = 0.0f;
    switch (p.mode)
    {
        case 0: // BPF in the feedback path
            fbFilter.set (150.0f * std::exp2 (clampf (p.tune, 0, 1) * 5.5f), 0.5f, sr);
            fbFilter.process (tap1, true);
            fbSig = fbFilter.bp * 1.6f;
            wet = tap1;
            break;
        case 1: // DBL: second tap set by TUNE
            tap2 = dl.read (t2 * sr);
            wet = 0.6f * (tap1 + tap2);
            fbSig = wet;
            break;
        default: // PCH: pitch shifter (+-1 octave) in the feedback
            fbSig = dlyShift.process (tap1, std::exp2 (clampf (p.tune, 0, 1) * 2.0f - 1.0f));
            wet = tap1;
            break;
    }
    const float fbGain = clampf (p.fb, 0.0f, 1.0f) * 1.12f + (madness ? 0.25f * mad : 0.0f);
    dl.write (dlyIn + 5.0f * softClip (fbSig * fbGain / 5.0f));
    outDly = dcD.process (wet);
    outTap2 = tap2;

    // ---------------- reverb channel ----------------
    float x = revIn * 0.35f;
    for (int i = 0; i < 4; ++i) // series allpass diffusers
    {
        auto& d = diff[(size_t) i];
        const float del = d.read (diffLen[(size_t) i]);
        const float v = x + 0.6f * del;
        d.write (v);
        x = del - 0.6f * v;
    }
    const float scale = (p.mode == 1) ? 1.55f : 2.3f;      // DBL: a smaller, brighter variant
    const float t60 = 0.4f * std::exp2 (clampf (p.fb, 0.0f, 1.0f) * 5.6f); // 0.4 .. ~19 s
    lfoPh += 0.7f / sr; if (lfoPh >= 1.0f) lfoPh -= 1.0f;

    if (p.mode == 2) // pitch-shifted feedback, opposite direction to the delay
        x += revShift.process (revFbSum * 0.25f, std::exp2 (1.0f - clampf (p.tune, 0, 1) * 2.0f)) * (0.3f + 0.6f * clampf (p.fb, 0, 1));

    std::array<float, N> o {};
    float sum = 0.0f;
    for (int i = 0; i < N; ++i)
    {
        float len = lineLen[(size_t) i] * scale;
        if (p.mode == 1) len *= 1.0f + 0.004f * std::sin (kTwoPi * (lfoPh + (float) i / N));
        const float g = std::pow (10.0f, -3.0f * len / (t60 * sr));
        damp[(size_t) i].setCutoff (p.mode == 1 ? 9000.0f : 5200.0f, sr);
        o[(size_t) i] = damp[(size_t) i].lp (lines[(size_t) i].read (len)) * std::min (g, 0.9995f);
        sum += o[(size_t) i];
    }
    revFbSum = sum;
    const float h = 2.0f / N * sum;
    for (int i = 0; i < N; ++i)
        lines[(size_t) i].write (5.0f * softClip ((o[(size_t) i] - h + x * ((i & 1) ? 1.0f : -1.0f)) / 5.0f));

    const float rl = o[0] + o[2] + o[4] + o[6];
    const float rr = o[1] + o[3] + o[5] + o[7];
    outRev = dcR.process (0.5f * (rl + rr));

    // DBL + MAD! > 5 V = stereo mix of double delay and reverb
    outL = 0.7f * tap1 + 0.6f * rl;
    outR = 0.7f * tap2 + 0.6f * rr;
}
} // namespace gp
