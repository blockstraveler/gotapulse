#include "Looper.h"
#include <cmath>

namespace gp
{
Looper::Looper() : mem ((size_t) (kBanks * kCh * kSteps), 0) {}

void Looper::prepare (double sampleRate) { fs = sampleRate; }

void Looper::clearAll() { std::fill (mem.begin(), mem.end(), (uint8_t) 0); }

void Looper::loadDemoPattern()
{
    // A simple groove in bank 1: BD on quarters, SD on 2 & 4, HHT off-beat 8ths, BASS on a 3-3-2 figure.
    auto note = [this] (int c, int sixteenth, int lenSteps, uint8_t vel)
    {
        for (int bar = 0; bar < 4; ++bar)
        {
            const int s0 = (bar * 32 + sixteenth * 2) * kSub;
            for (int i = 0; i < lenSteps; ++i)
                cell (0, c, (s0 + i) % kSteps) = vel;
        }
    };
    for (int c = 0; c < kCh; ++c)
        for (int s = 0; s < kSteps; ++s)
            cell (0, c, s) = 0;
    for (int q = 0; q < 4; ++q) note (0, q * 4, kSub, 255);
    note (2, 4, kSub, 230); note (2, 12, kSub, 230);
    for (int e = 0; e < 8; ++e) note (3, e * 2 + 1, kSub / 2, (uint8_t) (e % 2 ? 200 : 140));
    note (1, 0, kSub * 2, 255); note (1, 6, kSub * 2, 200); note (1, 12, kSub, 220);
}

void Looper::start (int section)
{
    running = true;
    const int t = (section * kTicks / 8) & (kTicks - 1);
    for (auto& ch : chans) { ch.tick = t; ch.lastStep = t * kSub - 1; ch.frac = 0.0f; }
    if (lastHostTick >= 0)
        hostOffset = lastHostTick - t;
}

void Looper::quantize (int c)
{
    // Rebuild the channel with every note moved to the nearest 16th note.
    const int grid = kSteps / 64; // 16 notes per bar, 4 bars
    std::vector<uint8_t> src ((size_t) kSteps), dst ((size_t) kSteps, 0);
    for (int s = 0; s < kSteps; ++s) src[(size_t) s] = cell (bank, c, s);

    for (int s = 0; s < kSteps; ++s)
    {
        const int prevS = (s + kSteps - 1) % kSteps;
        if (src[(size_t) s] > 0 && src[(size_t) prevS] == 0)
        {
            int len = 0; uint8_t peak = 0;
            while (len < kSteps && src[(size_t) ((s + len) % kSteps)] > 0)
            {
                peak = std::max (peak, src[(size_t) ((s + len) % kSteps)]);
                ++len;
            }
            const int q = ((int) std::lround ((double) s / grid) * grid) % kSteps;
            for (int i = 0; i < std::min (len, kSteps); ++i)
                dst[(size_t) ((q + i) % kSteps)] = peak;
        }
    }
    for (int s = 0; s < kSteps; ++s) cell (bank, c, s) = dst[(size_t) s];
}

float Looper::stepChannel (int c, int step, const Sensors& s, int mode, float vel)
{
    uint8_t& m = cell (bank, c, step);
    if (copyFrom >= 0 && mode == 0 /*REC*/)
        m = cell (copyFrom, c, step);

    float v = (float) m * (1.0f / 255.0f);
    const bool addH = s.add[c] && ! s.bank;
    const bool delH = s.del[c] && ! s.bank;
    switch (mode)
    {
        case 0: // REC: overdub, DEL erases, DEL+ADD punches in
            if (addH) { m = (uint8_t) std::lround (vel * 255.0f); v = vel; }
            else if (delH) { m = 0; v = 0.0f; }
            break;
        case 2: // PLAY: DEL mutes, L/M scale playback
            if (delH) v = 0.0f;
            else if (s.L || s.M) v *= vel;
            break;
        default: v = 0.0f; break; // MUTE: loop keeps moving silently
    }
    return v;
}

void Looper::process (const Sensors& s, const int recMode[kCh], const ClockIn& clk, float gateOut[kCh])
{
    const float vel = (s.L && s.M) ? 1.0f : (s.L ? 0.3f : (s.M ? 0.6f : 1.0f));

    // ---- REC.CONT combinations (evaluated on sensor press edges) ----
    if (s.bank && s.L && ! s.M && (! prev.L || ! prev.bank))
        running = false;                                   // BANK + L = stop

    for (int c = 0; c < kCh; ++c)
    {
        const bool addEdge = s.add[c] && ! prev.add[c];
        const bool delEdge = s.del[c] && ! prev.del[c];
        if (! s.bank || ! (addEdge || delEdge))
            continue;
        if (s.L && s.M) { quantize (c); running = false; }          // BANK+L+M+sensor
        else if (s.M) start (c * 2 + (delEdge ? 1 : 0));             // BANK+M+sensor
        else if (s.add[c] && s.del[c]) { copyFrom = bank; bank = c; } // BANK+ADD+DEL = copy
        else bank = c;                                               // BANK+sensor
    }
    if (copyFrom >= 0)
    {
        bool still = s.bank && s.add[bank] && s.del[bank];
        if (! still) copyFrom = -1;
    }
    prev = s;

    // ---- clocks ----
    if (clk.lrst)
    {
        for (auto& ch : chans) { ch.tick = 0; ch.lastStep = -1; ch.frac = 0.0f; ch.samplesSinceEdge = 0; }
        if (clk.hostTick >= 0) hostOffset = clk.hostTick;
    }
    if (clk.hostTick >= 0) lastHostTick = clk.hostTick; else lastHostTick = -1;

    for (int c = 0; c < kCh; ++c)
    {
        Chan& ch = chans[(size_t) c];
        bool advanced = false;
        if (clk.ext[c])
        {
            ++ch.samplesSinceEdge;
            if (ch.clkIn.process (clk.extV[c], 2.0f, 1.0f) > 0)
            {
                ch.period = std::max (8, ch.samplesSinceEdge);
                ch.samplesSinceEdge = 0;
                ch.tick = (ch.tick + 1) & (kTicks - 1);
            }
            ch.frac = std::min (0.99f, (float) ch.samplesSinceEdge / (float) ch.period);
            advanced = true;
        }
        else
        {
            if (clk.hostTick >= 0)
                ch.tick = (int) ((clk.hostTick - hostOffset) & (int64_t) (kTicks - 1));
            else if (clk.masterTick)
                ch.tick = (ch.tick + 1) & (kTicks - 1);
            ch.frac = clk.masterFrac;
            advanced = clk.masterRunning;
        }

        const bool addH = s.add[c] && ! s.bank;
        const float live = addH ? vel : 0.0f;

        if (! running || ! advanced)
        {
            // stopped: sensor plays the generator directly (and REC writes at the frozen position)
            gateOut[c] = std::max (running ? ch.playback : 0.0f, live);
            if (! running) ch.playback = 0.0f;
            continue;
        }

        const int target = ch.tick * kSub + std::min (kSub - 1, (int) (ch.frac * kSub));
        const int d = ch.lastStep < 0 ? kSteps : (target - ch.lastStep + kSteps) % kSteps;
        if (d > 0)
        {
            if (d <= 400)
                for (int i = 1; i <= d; ++i)
                    ch.playback = stepChannel (c, (ch.lastStep + i + kSteps) % kSteps, s, recMode[c], vel);
            else
                ch.playback = stepChannel (c, target, s, recMode[c], vel);
            ch.lastStep = target;
        }
        gateOut[c] = std::max (ch.playback, live);
    }
}
} // namespace gp
