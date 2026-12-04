#pragma once
#include <array>
#include <cstdint>
#include <vector>
#include "DSPUtil.h"

namespace gp
{
// Four-channel looper-recorder ("virtual tape"): 128 clock ticks per loop,
// each tick up-sampled 96 times, four banks. Records the gate *and* its
// duration/velocity from the ADD/DEL sensors.
class Looper
{
public:
    static constexpr int kTicks = 128, kSub = 96, kSteps = kTicks * kSub, kBanks = 4, kCh = 4;

    struct Sensors
    {
        bool add[kCh] {}, del[kCh] {};
        bool L = false, M = false, bank = false;
    };

    struct ClockIn
    {
        bool masterTick = false;   // master clock advanced one tick this sample
        float masterFrac = 0.0f;   // phase inside the current master tick
        int64_t hostTick = -1;     // absolute host tick when host-synced, else -1
        bool masterRunning = true;
        bool lrst = false;         // rising edge on LRST / RST
        bool ext[kCh] {};          // channel's CLK pin driven externally
        float extV[kCh] {};        // voltage on the channel's CLK pin
    };

    Looper();
    void prepare (double sampleRate);
    void process (const Sensors& s, const int recMode[kCh], const ClockIn& clk, float gateOut[kCh]);

    // state access (message thread, while audio is suspended or via copies)
    std::vector<uint8_t>& memory() { return mem; }
    int getBank() const { return bank; }
    void setBank (int b) { bank = clampi (b, 0, kBanks - 1); }
    bool isRunning() const { return running; }
    int getTick (int ch) const { return chans[(size_t) ch].tick; }
    void clearAll();
    void loadDemoPattern();

private:
    static int clampi (int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
    uint8_t& cell (int b, int c, int s) { return mem[(size_t) ((b * kCh + c) * kSteps + s)]; }
    void start (int section);
    void quantize (int ch);
    float stepChannel (int c, int step, const Sensors& s, int mode, float vel);

    struct Chan
    {
        int tick = 0;
        int lastStep = -1;
        float frac = 0.0f;
        int samplesSinceEdge = 0;
        int period = 2000;
        Schmitt clkIn;
        float playback = 0.0f;
    };

    std::vector<uint8_t> mem;
    std::array<Chan, kCh> chans {};
    int bank = 0;
    int copyFrom = -1;
    bool running = true;
    int64_t hostOffset = 0;
    int64_t lastHostTick = -1;
    Sensors prev {};
    double fs = 48000.0;
};
} // namespace gp
