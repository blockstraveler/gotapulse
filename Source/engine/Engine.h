#pragma once
#include <array>
#include <atomic>
#include <memory>
#include <vector>
#include "DSPUtil.h"
#include "Fx.h"
#include "Looper.h"
#include "Params.h"
#include "PinTable.h"

namespace gp
{
struct Cable { int a = -1, b = -1; };

// Connectivity resolved from the cable list. Built on the message thread and
// handed to the audio thread.
struct Netlist
{
    std::array<int, NumPins> netOf {};
    int numNets = 0;
    std::vector<uint8_t> netHasGnd;
    std::vector<uint8_t> netHasDriver;
    std::array<uint8_t, NumPins> externallyDriven {}; // net holds a driver other than this pin
    std::array<uint8_t, NumPins> connected {};        // pin shares its net with another pin
    std::vector<int> drivers;                          // Out/Bi pins (incl. GND)

    static std::unique_ptr<Netlist> build (const std::vector<Cable>& cables);
};

enum LearnTarget : int
{
    L_BD = 0, L_BASS, L_SD, L_HHT, L_CV1, L_CV2, L_CV3, L_CV4, L_SHAPE, L_WARP, NumLearn
};

// Lock-free state shared between the UI and the audio thread.
struct UiState
{
    std::atomic<bool> add[4] {}, del[4] {};
    std::atomic<bool> L { false }, M { false }, bank { false };
    std::atomic<bool> rst { false };
    std::atomic<int> learnArm { -1 };
    std::atomic<bool> clearLearn { false }, panic { false };
    std::atomic<int> learn[NumLearn] {}; // packed: type<<16 | channel<<8 | number

    // indicators
    std::atomic<float> gateLed[4] {};
    std::atomic<int> bankLed { 0 };
    std::atomic<float> clockLed { 0 }, lfoLed { 0 }, shaosLed { 0 };
    std::atomic<int> midiLed { 0 }; // 0 off, 1 red (unassigned), 2 green (assigned)
    std::atomic<bool> clip { false };
    std::atomic<bool> looperRunning { true };
    std::atomic<float> pinV[NumPins] {};

    static int packLearn (int type, int ch, int num) { return (type << 16) | (ch << 8) | num; }
};

struct EngineOutputs
{
    float* mainL = nullptr; float* mainR = nullptr;
    float* direct[4] {};             // BD, BASS, SD, HHT
    float* fxL = nullptr; float* fxR = nullptr;
    float* jack[6] {};
};

struct HostTime
{
    bool valid = false;
    bool playing = false;
    double ppq = 0.0;    // at block start
    double bpm = 120.0;
};

struct MidiMsg { int offset; uint8_t b0, b1, b2; };

class Engine
{
public:
    Engine();
    void prepare (double sampleRate, int maxBlock);
    void reset();

    // audio thread
    void setNetlist (const Netlist* n) { net = n; }
    void process (int numSamples, const float* params, // NumParams values (choices as index)
                  const float* inL, const float* inR,
                  const MidiMsg* midi, int numMidi,
                  const HostTime& host, EngineOutputs& out);

    UiState ui;
    Looper looper;

    void setDefaultLearn();

private:
    struct Eg
    {
        float env = 0.0f;
        bool gate = false;
        bool trig = false;     // rising edge this sample
        float process (float level, float attTime, float relTime, float fs)
        {
            trig = false;
            if (level > 0.05f && ! gate) { gate = true; trig = true; }
            else if (level < 0.02f && gate) gate = false;
            if (gate)
            {
                if (env < level) env = std::min (level, env + 1.0f / std::max (1.0f, attTime * fs));
                else env += (level - env) * (1.0f - std::exp (-3.0f / (relTime * fs)));
            }
            else env -= env * (1.0f - std::exp (-3.0f / (relTime * fs)));
            return env;
        }
    };

    float inV (int pin) const;
    void solveNets();
    void handleMidi (const MidiMsg& m);
    void voiceBD (const float* p);
    void voiceBass (const float* p);
    void voiceSD (const float* p);
    void voiceHHT (const float* p);
    float diodeVf = 0.6f, diodeVt = 0.04f;
    uint32_t shState = 1;
    Svf distPushSvf[2];
    FxProcessor::Out fxOut;

    const Netlist* net = nullptr;
    Netlist emptyNet;
    double fs = 48000.0;

    std::array<float, NumPins> out {};
    std::vector<float> netV;
    float smoothed[NumParams] {};

    // ---- clock ----
    double clkPhase = 0.0;
    int clkCounter = 0;
    Schmitt clkExtIn, lrstIn;
    int clkSamplesSinceEdge = 0, clkPeriod = 4000;
    int64_t lastHostTick = -1;
    int64_t hostTickOffset = 0;
    bool prevRst = false;

    // ---- voices ----
    std::array<Eg, 4> eg {};
    std::array<float, 4> midiGate {};
    float bdPhase = 0, bdPitchEnv = 0, bdTri = 0;
    float bassPhase = 0, bassY = 0, bassY2 = 0, bassGlideNote = 48, bassSweep = 0;
    Svf bassLpf;
    float sdHold = 0, sdCount = 0, sdTime = 1;
    Svf sdBpf;
    PinkNoise sdPink, pink;
    float hhHold = 0, hhCount = 0;
    Svf hhHpf;
    Rng rng { 0xC0FFEEu };
    DcBlocker dcVoice[4];

    // ---- MIDI ----
    int bassNoteStack[16] {}; int bassNoteCount = 0;
    float bassBend = 0.0f;        // semitones
    float portaTime = 0.0f;       // seconds
    int lastBassNote = 48;
    float midiCv[4] {};
    float shapeCc = 0.0f, warpCc = 0.0f;
    float midiLedHold = 0.0f;

    // ---- utilities ----
    Schmitt pulseIn[2]; float pulseOut[2] {};
    OnePole capHpA[2], capHpB[2], capLp[2];

    // ---- SHAOS ----
    double shPhase = 0.0;
    uint32_t shReg = 0x2D, shA = 0x5, shB = 0x13, shMem16 = 0xB0F1;
    Schmitt shClkIn, shShIn;
    float shSh1 = 0, shSh3 = 0;
    int shPrevLen = 0;

    // ---- LFO ----
    double lfoPhase = 0.0;
    Schmitt lfoSync;

    // ---- FX & master ----
    FxProcessor fx;
    Svf distPush;
    OnePole distSlew[2];
    DcBlocker distDc[2];
    float crushHold[2] {}, crushPhase = 0.0f;
    OnePole crushGlueLp[2];
    float clipHold = 0.0f;
};
} // namespace gp
