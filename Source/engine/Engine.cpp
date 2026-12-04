#include "Engine.h"
#include <cmath>
#include <cstring>
#include <numeric>

namespace gp
{
// ============================================================================
// Netlist
// ============================================================================
std::unique_ptr<Netlist> Netlist::build (const std::vector<Cable>& cables)
{
    auto n = std::make_unique<Netlist>();
    int parent[NumPins];
    std::iota (parent, parent + NumPins, 0);
    auto find = [&parent] (int x)
    {
        while (parent[x] != x) { parent[x] = parent[parent[x]]; x = parent[x]; }
        return x;
    };
    auto unite = [&] (int a, int b)
    {
        if (a < 0 || b < 0 || a >= NumPins || b >= NumPins) return;
        a = find (a); b = find (b);
        if (a != b) parent[b] = a;
    };
    for (const auto& c : cables) unite (c.a, c.b);
    for (int i = 0; i < 8; ++i) unite (MJ1_JACK + i, MJ1_PIN + i); // jack and its pin are one node

    int rootToNet[NumPins];
    std::fill (rootToNet, rootToNet + NumPins, -1);
    int count = 0;
    for (int p = 0; p < NumPins; ++p)
    {
        const int r = find (p);
        if (rootToNet[r] < 0) rootToNet[r] = count++;
        n->netOf[(size_t) p] = rootToNet[r];
    }
    n->numNets = count;
    n->netHasGnd.assign ((size_t) count, 0);
    n->netHasDriver.assign ((size_t) count, 0);
    std::vector<int> size ((size_t) count, 0), drv ((size_t) count, 0);

    auto isDriver = [] (int p) { auto k = pinInfo (p).kind; return k == PinKind::Out || k == PinKind::Bi; };
    for (int p = 0; p < NumPins; ++p)
    {
        const int net = n->netOf[(size_t) p];
        ++size[(size_t) net];
        if (isDriver (p)) { ++drv[(size_t) net]; n->drivers.push_back (p); }
        if (p == GND) n->netHasGnd[(size_t) net] = 1;
    }
    for (int p = 0; p < NumPins; ++p)
    {
        const int net = n->netOf[(size_t) p];
        n->netHasDriver[(size_t) net] = drv[(size_t) net] > 0;
        n->externallyDriven[(size_t) p] = (drv[(size_t) net] - (isDriver (p) ? 1 : 0)) > 0;
        n->connected[(size_t) p] = size[(size_t) net] > 1;
    }
    return n;
}

// ============================================================================
// Engine
// ============================================================================
Engine::Engine()
{
    emptyNet = *Netlist::build ({});
    netV.assign (NumPins, 0.0f);
    for (int i = 0; i < NumParams; ++i) smoothed[i] = paramDef (i).defaultValue;
    setDefaultLearn();
}

void Engine::setDefaultLearn()
{
    // GM-style drum notes on channel 10, the BASS keyboard on channel 2.
    ui.learn[L_BD]   = UiState::packLearn (1, 10, 36);
    ui.learn[L_BASS] = UiState::packLearn (1, 2, 36);
    ui.learn[L_SD]   = UiState::packLearn (1, 10, 38);
    ui.learn[L_HHT]  = UiState::packLearn (1, 10, 42);
    for (int i = L_CV1; i < NumLearn; ++i) ui.learn[i] = 0;
}

void Engine::prepare (double sampleRate, int)
{
    fs = sampleRate;
    looper.prepare (fs);
    fx.prepare (fs);
    const float f = (float) fs;
    capHpA[0].setTau (0.01f, f); capHpB[0].setTau (0.01f, f);   // 0.1 uF into ~100k
    capHpA[1].setTau (1.0f, f);  capHpB[1].setTau (1.0f, f);    // 10 uF
    capLp[0].setCutoff (1600.0f, f);                             // to ground through ~1k
    capLp[1].setCutoff (16.0f, f);
    for (auto& d : dcVoice) d.r = 1.0f - 2.0f * kPi * 8.0f / f;
    for (auto& d : distDc) d.r = 1.0f - 2.0f * kPi * 10.0f / f;
    reset();
}

void Engine::reset()
{
    out.fill (0.0f);
    std::fill (netV.begin(), netV.end(), 0.0f);
    fx.reset();
    bassLpf.reset(); sdBpf.reset(); hhHpf.reset();
    for (auto& e : eg) e = Eg();
    midiGate.fill (0.0f);
    clkPhase = 0.0; clkCounter = 0;
}

float Engine::inV (int pin) const
{
    const Netlist& N = net ? *net : emptyNet;
    float v = netV[(size_t) N.netOf[(size_t) pin]];
    if (pinInfo (pin).kind == PinKind::Bi) v -= out[(size_t) pin];
    return clampf (v, -20.0f, 20.0f);
}

void Engine::solveNets()
{
    const Netlist& N = net ? *net : emptyNet;
    std::fill (netV.begin(), netV.begin() + N.numNets, 0.0f);
    for (int p : N.drivers)
        netV[(size_t) N.netOf[(size_t) p]] += out[(size_t) p];

    // Capacitors: to ground they low-pass the other side, in series they pass
    // only changes (an RC high-pass), so steps turn into decaying envelopes.
    const int capPins[2][2] = { { CAP01_A, CAP01_B }, { CAP10_A, CAP10_B } };
    float capAdd[2][2] {};
    for (int c = 0; c < 2; ++c)
    {
        const int a = N.netOf[(size_t) capPins[c][0]], b = N.netOf[(size_t) capPins[c][1]];
        if (a == b || (! N.connected[(size_t) capPins[c][0]] && ! N.connected[(size_t) capPins[c][1]])) continue;
        const bool ga = N.netHasGnd[(size_t) a], gb = N.netHasGnd[(size_t) b];
        if (ga != gb)
        {
            const int other = ga ? b : a;
            netV[(size_t) other] = capLp[c].lp (netV[(size_t) other]);
            continue;
        }
        const float hpa = capHpA[c].hp (netV[(size_t) a]);
        const float hpb = capHpB[c].hp (netV[(size_t) b]);
        if (N.netHasDriver[(size_t) a]) capAdd[c][1] = hpa;
        if (N.netHasDriver[(size_t) b]) capAdd[c][0] = hpb;
    }
    for (int c = 0; c < 2; ++c)
    {
        netV[(size_t) N.netOf[(size_t) capPins[c][0]]] += capAdd[c][0];
        netV[(size_t) N.netOf[(size_t) capPins[c][1]]] += capAdd[c][1];
    }

    // Diode with a smooth (Shockley-like) knee. Silicon ~0.6 V, germanium ~0.25 V.
    {
        const int a = N.netOf[DIODE_A], k = N.netOf[DIODE_K];
        if (a != k)
        {
            float& va = netV[(size_t) a];
            float& vk = netV[(size_t) k];
            const float u = (va - vk - diodeVf) / diodeVt;
            const float cond = diodeVt * (u > 20.0f ? u : std::log1p (std::exp (u))); // softplus
            const bool da = N.netHasDriver[(size_t) a], dk = N.netHasDriver[(size_t) k];
            if (da && dk) { va -= 0.5f * cond; vk += 0.5f * cond; }
            else if (da) vk += cond;
        }
    }

    for (int n = 0; n < N.numNets; ++n)
        if (N.netHasGnd[(size_t) n]) netV[(size_t) n] = 0.0f;
}

static void unpackLearn (int v, int& type, int& ch, int& num)
{
    type = (v >> 16) & 0xFF; ch = (v >> 8) & 0xFF; num = v & 0xFF;
}

void Engine::handleMidi (const MidiMsg& m)
{
    const int status = m.b0 & 0xF0;
    const int ch = (m.b0 & 0x0F) + 1;
    const bool noteOn = status == 0x90 && m.b2 > 0;
    const bool noteOff = status == 0x80 || (status == 0x90 && m.b2 == 0);
    const bool cc = status == 0xB0;
    const bool pb = status == 0xE0;
    if (! (noteOn || noteOff || cc || pb)) return;

    const int arm = ui.learnArm.load();
    if (arm >= 0 && arm < NumLearn && (noteOn || cc))
    {
        ui.learn[arm] = UiState::packLearn (noteOn ? 1 : 2, ch, m.b1);
        ui.learnArm = -1;
    }

    bool assigned = false;
    int t, c, n;
    auto matches = [&] (int slot, bool& isNote)
    {
        unpackLearn (ui.learn[slot].load(), t, c, n);
        isNote = t == 1;
        if (t == 0 || c != ch) return false;
        if (t == 1) return (noteOn || noteOff) && n == m.b1;
        return cc && n == m.b1;
    };
    auto value = [&] (bool isNote) { return isNote ? (noteOn ? m.b2 / 127.0f : 0.0f) : m.b2 / 127.0f; };

    // drum voices
    for (int v : { (int) L_BD, (int) L_SD, (int) L_HHT })
    {
        bool isNote;
        if (matches (v, isNote)) { midiGate[(size_t) v] = value (isNote); assigned = true; }
    }

    // BASS
    int bt, bch, bnum;
    unpackLearn (ui.learn[L_BASS].load(), bt, bch, bnum);
    const int mode = (int) smoothed[P_BASS_MODE];
    if (bt == 1 && ch == bch)
    {
        bool shared = false;
        for (int v : { (int) L_BD, (int) L_SD, (int) L_HHT })
        {
            int vt, vc, vn; unpackLearn (ui.learn[v].load(), vt, vc, vn);
            if (vt != 0 && vc == bch) shared = true;
        }
        const bool chromatic = mode == BASS_MIDI || (mode == BASS_PRC && ! shared);
        if (noteOn || noteOff)
        {
            if (chromatic)
            {
                if (noteOn && bassNoteCount < 16) { bassNoteStack[bassNoteCount++] = m.b1; lastBassNote = m.b1; midiGate[1] = m.b2 / 127.0f; }
                if (noteOff)
                {
                    for (int i = 0; i < bassNoteCount; ++i)
                        if (bassNoteStack[i] == m.b1) { for (int j = i; j < bassNoteCount - 1; ++j) bassNoteStack[j] = bassNoteStack[j + 1]; --bassNoteCount; break; }
                    if (bassNoteCount == 0) midiGate[1] = 0.0f;
                    else lastBassNote = bassNoteStack[bassNoteCount - 1];
                }
                assigned = true;
            }
            else if (m.b1 == bnum)
            {
                midiGate[1] = noteOn ? m.b2 / 127.0f : 0.0f;
                assigned = true;
            }
        }
        if (pb) { bassBend = (float) (((m.b2 << 7) | m.b1) - 8192) / 8192.0f * 12.0f; assigned = true; }
        if (cc && m.b1 == 5) { portaTime = std::pow (m.b2 / 127.0f, 2.0f) * 2.0f; assigned = true; }
    }
    else
    {
        bool isNote;
        if (matches (L_BASS, isNote)) { midiGate[1] = value (isNote); assigned = true; }
        if (bt != 0 && ch == bch && pb) { bassBend = (float) (((m.b2 << 7) | m.b1) - 8192) / 8192.0f * 12.0f; assigned = true; }
        if (bt != 0 && ch == bch && cc && m.b1 == 5) { portaTime = std::pow (m.b2 / 127.0f, 2.0f) * 2.0f; assigned = true; }
    }

    // MIDI -> CV converters
    for (int i = 0; i < 4; ++i)
    {
        bool isNote;
        if (matches (L_CV1 + i, isNote)) { midiCv[i] = value (isNote) * 10.0f; assigned = true; }
    }
    // SHAPE / WARP
    {
        bool isNote;
        if (matches (L_SHAPE, isNote)) { shapeCc = value (isNote); assigned = true; }
        if (matches (L_WARP, isNote)) { warpCc = value (isNote); assigned = true; }
    }

    if (noteOn || cc)
    {
        ui.midiLed = assigned ? 2 : 1;
        midiLedHold = 0.12f;
    }
}

// ----------------------------------------------------------------------------
// Voices
// ----------------------------------------------------------------------------
static inline float attTime (float k) { return 0.0003f * std::exp2 (k * 13.0f); }   // 0.3 ms .. 2.5 s
static inline float relTime (float k) { return 0.005f * std::exp2 (k * 10.5f); }    // 5 ms .. 7 s
static inline float volCurve (float k) { return k * k * 1.2f; }
static inline float cv01 (float v) { return clampf (v * 0.1f, 0.0f, 1.0f); }

void Engine::voiceBD (const float* p)
{
    const float f = (float) fs;
    const float env = eg[0].env;
    float freq = 20.0f * std::exp2 (p[P_BD_TUNE] * 4.3f);
    freq += p[P_BD_AMT] * cv01 (inV (BD_MOD)) * 800.0f;            // linear volt/hertz

    if (eg[0].trig) bdPitchEnv = 1.0f;
    const float tau = 0.004f + p[P_BD_PITCH] * p[P_BD_PITCH] * 0.12f;
    bdPitchEnv += inV (BD_WTF) * 0.0015f;                           // circuit bending node
    bdPitchEnv = clampf (bdPitchEnv * std::exp (-1.0f / (tau * f)), -1.0f, 3.0f);
    out[BD_WTF] = clampf (bdPitchEnv * 10.0f, 0.0f, 10.0f);
    freq *= std::exp2 (bdPitchEnv * p[P_BD_PITCH] * 4.5f);

    bdPhase += clampf (freq, 0.0f, 0.45f * f) / f + inV (BD_OMG) * 0.0005f;
    bdPhase -= std::floor (bdPhase);
    const float tri = 1.0f - 4.0f * std::abs (bdPhase - 0.5f);      // -1..1
    out[BD_OMG] = (tri + 1.0f) * 5.0f;

    float x = tri + inV (BD_EXT) * 0.2f;
    const float d = p[P_BD_DRIVE];
    float y;
    if (d < 0.5f)
        y = lerp (x, std::sin (0.5f * kPi * clampf (x, -1.0f, 1.0f)), d * 2.0f); // triangle -> sine
    else
    {
        const float s = (d - 0.5f) * 2.0f, g = 1.0f + s * 18.0f;     // sine -> square
        y = std::tanh (std::sin (0.5f * kPi * clampf (x, -1.0f, 1.0f)) * g) / std::tanh (g);
    }
    out[BD_OUT] = 5.0f * y * env;
}

void Engine::voiceBass (const float* p)
{
    const float f = (float) fs;
    const int mode = (int) p[P_BASS_MODE];
    const float env = eg[1].env;
    const float shape = clampf (p[P_BASS_SHAPE] + inV (BASS_SHAPE_MOD) * 0.1f + shapeCc, 0.0f, 1.0f);
    const float warp = clampf (p[P_BASS_WARP] + inV (BASS_WARP_MOD) * 0.1f + warpCc, 0.0f, 1.0f);

    float freq;
    if (mode == BASS_MIDI)
    {
        const float target = (float) lastBassNote + bassBend + (p[P_BASS_TUNE] - 0.5f);
        const float a = portaTime > 0.001f ? 1.0f - std::exp (-1.0f / (portaTime * f)) : 1.0f;
        bassGlideNote += (target - bassGlideNote) * a;
        freq = 440.0f * std::exp2 ((bassGlideNote - 69.0f) / 12.0f);
    }
    else
    {
        freq = 27.5f * std::exp2 (p[P_BASS_TUNE] * 5.0f);
        if (mode == BASS_CV)
            freq *= std::exp2 (clampf (inV (BASS_CVIN), 0.0f, 4.0f));
        else
        {
            int bt, bc, bn; unpackLearn (ui.learn[L_BASS].load(), bt, bc, bn);
            freq *= std::exp2 (((float) (lastBassNote - (bt == 1 ? bn : lastBassNote)) + bassBend) / 12.0f);
            if (eg[1].trig) bassSweep = 1.0f;
            bassSweep *= std::exp (-1.0f / ((0.005f + (1.0f - warp) * 0.15f) * f));
            freq *= std::exp2 (bassSweep * shape * 5.0f);
        }
    }

    const float pm = mode != BASS_PRC ? p[P_BASS_AMT] * inV (BASS_TUNE_MOD) * 0.1f : 0.0f;
    bassPhase += clampf (freq, 0.0f, 0.45f * f) / f;
    bassPhase -= std::floor (bassPhase);
    const float fb = mode == BASS_PRC ? 0.3f + shape * 1.2f : shape * 1.6f;
    float y = std::sin (kTwoPi * (bassPhase + pm) + fb * 0.5f * (bassY + bassY2)); // recursive (feedback) DCO
    bassY2 = bassY; bassY = y;
    if (mode == BASS_PRC) y = lerp (y, rng.bipolar(), warp * 0.6f);
    y = lerp (y, std::sin (0.5f * kPi * y * (1.0f + 5.0f * warp)), warp);  // WARP waveshaper
    y += inV (BASS_EXT) * 0.2f;

    const float fc = 30.0f * std::exp2 (p[P_BASS_LPF] * 9.2f + cv01 (inV (BASS_LPF_MOD)) * 5.0f);
    bassLpf.set (fc, resoToDamping (p[P_BASS_Q]), f);
    bassLpf.process (softClip (y * 1.4f));                          // saturation into the filter
    y = bassLpf.lp * env;
    if (mode == BASS_PRC) y *= 1.0f - p[P_BASS_AMT] * cv01 (inV (BASS_TUNE_MOD)); // sidechain input
    out[BASS_OUT] = 5.0f * y;
}

void Engine::voiceSD (const float* p)
{
    const float f = (float) fs;
    const float env = eg[2].env;
    const float rate = 300.0f * std::exp2 (p[P_SD_TUNE] * 6.0f + p[P_SD_AMT] * cv01 (inV (SD_TUNE_MOD)) * 4.0f);
    sdCount += rate / f;
    if (sdCount >= 1.0f) { sdCount -= std::floor (sdCount); sdHold = rng.bipolar(); }
    const float white = rng.bipolar();
    float n = lerp (sdPink.process (white) * 2.0f, sdHold, p[P_SD_MIX]);

    // CLAP splits the attack into several bursts
    if (eg[2].trig) sdTime = 0.0f;
    sdTime += 1.0f / f;
    float clapMul = 1.0f;
    const float c = p[P_SD_CLAP];
    if (c > 0.001f)
    {
        const float spacing = 0.004f + c * 0.014f;
        float amp = 1.0f;
        if (sdTime < 3.0f * spacing) amp = std::exp (-std::fmod (sdTime, spacing) / (spacing * 0.25f));
        clapMul = lerp (1.0f, amp, std::min (1.0f, c * 3.0f));
    }
    n += inV (SD_EXT) * 0.2f;

    const float fc = 100.0f * std::exp2 (p[P_SD_BPF] * 6.5f + cv01 (inV (SD_BPF_MOD)) * 5.0f);
    const float k = resoToDamping (p[P_SD_Q]);
    sdBpf.set (fc, k, f);
    sdBpf.process (n * 0.5f + white * 1.0e-4f);
    out[SD_OUT] = 5.0f * sdBpf.bp * (0.8f + 0.6f / (std::abs (k) + 0.3f)) * 1.6f * env * clapMul;
}

void Engine::voiceHHT (const float* p)
{
    const float f = (float) fs;
    const float env = eg[3].env;
    const float rate = 1000.0f * std::exp2 (p[P_HHT_TUNE] * 5.5f + cv01 (inV (HHT_TUNE_MOD)) * 4.0f);
    hhCount += rate / f;
    if (hhCount >= 1.0f) { hhCount -= std::floor (hhCount); hhHold = rng.bipolar(); }
    float n = hhHold;
    const float w = p[P_HHT_WARP];
    n = lerp (n, std::sin (n * (1.0f + w * 12.0f) * 1.5f), w);       // WARP: spectral folding
    n += inV (HHT_EXT) * 0.2f;
    const float fc = 300.0f * std::exp2 (p[P_HHT_HPF] * 5.7f + cv01 (inV (HHT_HPF_MOD)) * 5.0f);
    const float k = resoToDamping (p[P_HHT_Q]);
    hhHpf.set (fc, k, f);
    hhHpf.process (n * 0.7f);
    out[HHT_OUT] = 5.0f * hhHpf.hp * (0.8f + 0.4f / (std::abs (k) + 0.3f)) * 1.3f * env;
}

// ----------------------------------------------------------------------------
// Main process
// ----------------------------------------------------------------------------
void Engine::process (int numSamples, const float* params, const float* inL, const float* inR,
                      const MidiMsg* midi, int numMidi, const HostTime& host, EngineOutputs& o)
{
    const float f = (float) fs;
    const Netlist& N = net ? *net : emptyNet;
    float* p = smoothed;
    const float smoothA = 1.0f - std::exp (-1.0f / (0.01f * f));

    if (ui.clearLearn.exchange (false)) { for (auto& l : ui.learn) l = 0; ui.panic = true; }
    if (ui.panic.exchange (false))
    {
        midiGate.fill (0.0f); bassNoteCount = 0; shapeCc = warpCc = 0.0f;
        for (auto& v : midiCv) v = 0.0f;
    }

    Looper::Sensors sens;
    for (int i = 0; i < 4; ++i) { sens.add[i] = ui.add[i].load(); sens.del[i] = ui.del[i].load(); }
    sens.L = ui.L.load(); sens.M = ui.M.load(); sens.bank = ui.bank.load();
    const bool rstNow = ui.rst.load();
    const bool rstEdge = rstNow && ! prevRst;
    prevRst = rstNow;

    diodeVf = params[P_DIODE_TYPE] >= 0.5f ? 0.25f : 0.6f;
    diodeVt = params[P_DIODE_TYPE] >= 0.5f ? 0.08f : 0.04f;

    int midiIdx = 0;
    bool clipAny = false;

    for (int i = 0; i < numSamples; ++i)
    {
        while (midiIdx < numMidi && midi[midiIdx].offset <= i) handleMidi (midi[midiIdx++]);

        for (int k = 0; k < NumParams; ++k)
        {
            if (paramDef (k).numChoices > 0) p[k] = params[k];
            else p[k] += (params[k] - p[k]) * smoothA;
        }

        solveNets();

        // ---------------- CLOCK ----------------
        const int src = (int) p[P_CLK_SRC];
        const bool hostMode = src == CLK_HOST && host.valid;
        Looper::ClockIn ci;
        float clkOut = 0.0f, frac = 0.0f;
        bool tick = false, running = true;
        if (src == CLK_EXT)
        {
            ++clkSamplesSinceEdge;
            if (clkExtIn.process (inV (CLK_CLK), 3.0f, 1.5f) > 0)
            {
                clkPeriod = std::max (8, clkSamplesSinceEdge); clkSamplesSinceEdge = 0;
                tick = true; clkCounter = (clkCounter + 1) & 127;
            }
            frac = std::min (0.99f, (float) clkSamplesSinceEdge / (float) clkPeriod);
        }
        else if (hostMode)
        {
            if (host.playing)
            {
                const double ppq = host.ppq + (double) i * host.bpm / 60.0 / fs;
                const double t = ppq * 8.0;                       // 32nd-note ticks
                const int64_t tk = (int64_t) std::floor (t);
                frac = (float) (t - (double) tk);
                if (tk != lastHostTick) { tick = true; lastHostTick = tk; }
                clkCounter = (int) ((tk - hostTickOffset) & 127);
                ci.hostTick = tk;
                clkOut = frac < 0.5f ? 10.0f : 0.0f;
            }
            else running = false;
        }
        else
        {
            const float hz = std::pow (200.0f, p[P_CLK_TEMP]) * std::exp2 (p[P_CLK_AMT] * cv01 (inV (CLK_MOD)) * 4.0f);
            clkPhase += hz / f;
            if (clkPhase >= 1.0) { clkPhase -= std::floor (clkPhase); tick = true; clkCounter = (clkCounter + 1) & 127; }
            frac = (float) clkPhase;
            clkOut = frac < 0.5f ? 10.0f : 0.0f;
        }
        const bool lrstEdge = lrstIn.process (inV (LRST)) > 0;
        if (rstEdge && i == 0)
        {
            clkCounter = 0; clkPhase = 0.0;
            if (hostMode) hostTickOffset = lastHostTick;
        }
        out[CLK_CLK] = clkOut;
        const Pin divs[7] = { CLK_D16, CLK_D8, CLK_D4, CLK_D2, CLK_D1, CLK_D05, CLK_D025 };
        for (int b = 0; b < 7; ++b) out[divs[b]] = ((clkCounter >> b) & 1) ? 10.0f : 0.0f;

        // ---------------- LOOPER ----------------
        ci.masterTick = tick; ci.masterFrac = frac; ci.masterRunning = running;
        ci.lrst = lrstEdge || (rstEdge && i == 0);
        int recModes[4] = { (int) p[P_BD_REC], (int) p[P_BASS_REC], (int) p[P_SD_REC], (int) p[P_HHT_REC] };
        for (int v = 0; v < 4; ++v)
        {
            const Pin clkPin = voicePins (v).clk;
            ci.ext[v] = N.externallyDriven[(size_t) clkPin];
            ci.extV[v] = inV (clkPin);
        }
        float gates[4];
        looper.process (sens, recModes, ci, gates);

        // ---------------- ENVELOPES ----------------
        const int attP[4] = { P_BD_ATT, P_BASS_ATT, P_SD_ATT, P_HHT_ATT };
        const int relP[4] = { P_BD_REL, P_BASS_REL, P_SD_REL, P_HHT_REL };
        for (int v = 0; v < 4; ++v)
        {
            const VoicePins& vp = voicePins (v);
            out[vp.trig] = gates[v] * 10.0f;
            const float level = clampf (std::max ({ gates[v], inV (vp.trig) * 0.1f, midiGate[(size_t) v] }), 0.0f, 1.0f);
            eg[(size_t) v].process (level, attTime (p[attP[v]]), relTime (p[relP[v]]), f);
            out[vp.env] = eg[(size_t) v].env * 10.0f;
        }

        voiceBD (p); voiceBass (p); voiceSD (p); voiceHHT (p);

        // ---------------- UTILITIES ----------------
        const int attIn[4] = { ATT1_IN, ATT2_IN, ATT3_IN, ATT4_IN }, attOut[4] = { ATT1_OUT, ATT2_OUT, ATT3_OUT, ATT4_OUT };
        for (int a = 0; a < 4; ++a) out[(size_t) attOut[a]] = inV (attIn[a]) * p[P_ATT1 + a];

        const int pIn[2] = { PULSE1_IN, PULSE2_IN }, pOut[2] = { PULSE1_OUT, PULSE2_OUT };
        for (int k = 0; k < 2; ++k)
        {
            const float v = inV (pIn[k]);
            if (pulseIn[k].process (v) > 0) pulseOut[k] = clampf (v, 0.0f, 10.0f);
            pulseOut[k] *= std::exp (-1.0f / (0.003f * f));
            out[(size_t) pOut[k]] = pulseOut[k];
        }

        out[VCA1_OUT] = inV (VCA1_IN) * cv01 (inV (VCA1_CV));
        out[VCA2_OUT] = inV (VCA2_IN) * cv01 (inV (VCA2_CV));
        out[INV_OUT] = 10.0f - inV (INV_IN);
        out[CINV_OUT] = ((inV (CINV_IN) > 2.5f) != (inV (CINV_CV) > 5.0f)) ? 10.0f : 0.0f;
        out[SW1_OUT] = inV (SW1_CV) > 5.0f ? inV (SW1_IN) : 0.0f;
        out[SW2_OUT] = inV (SW2_CV) > 5.0f ? inV (SW2_IN) : 0.0f;
        const float white = rng.bipolar();
        out[NOISE] = clampf (pink.process (white) * 8.0f, -10.0f, 10.0f);
        out[P10V] = 10.0f;
        out[GND] = 0.0f;
        out[TOUCH1] = p[P_TOUCH1] * 10.0f;
        out[TOUCH2] = p[P_TOUCH2] * 10.0f;
        out[MJ1_JACK] = inL ? inL[i] * 5.0f : 0.0f;
        out[MJ2_JACK] = inR ? inR[i] * 5.0f : 0.0f;

        // MIDI -> CV (output 1 doubles as BASS key tracking)
        {
            int t1, c1, n1, bt, bc, bn;
            unpackLearn (ui.learn[L_CV1].load(), t1, c1, n1);
            unpackLearn (ui.learn[L_BASS].load(), bt, bc, bn);
            const bool ktr = t1 == 1 && bt == 1 && c1 == bc;
            out[MIDICV1] = ktr ? clampf (((float) lastBassNote + bassBend) / 12.0f, 0.0f, 10.0f) : midiCv[0];
            out[MIDICV2] = midiCv[1]; out[MIDICV3] = midiCv[2]; out[MIDICV4] = midiCv[3];
        }

        // ---------------- SHAOS ----------------
        {
            const int len = (int) p[P_SHAOS_LEN];
            bool clockEdge;
            if (N.externallyDriven[SH_CLK]) clockEdge = shClkIn.process (inV (SH_CLK)) > 0;
            else
            {
                shPhase += 0.2 * std::exp2 (p[P_SHAOS_FREQ] * 16.0f + cv01 (inV (SH_MOD)) * 6.0f) / fs;
                clockEdge = shPhase >= 1.0;
                if (clockEdge) shPhase -= std::floor (shPhase);
            }
            if (clockEdge)
            {
                if (len == SH_16 && shPrevLen != SH_16) shMem16 = (shState * 0x9E37u + 0x1234u) & 0xFFFFu;
                shPrevLen = len;
                if (len == SH_63)
                {
                    const uint32_t bit = ((shReg >> 5) ^ (shReg >> 4)) & 1u;
                    shReg = ((shReg << 1) | bit) & 63u; if (! shReg) shReg = 1;
                    shState = shReg | (shReg << 6);
                }
                else if (len == SH_217)
                {
                    uint32_t bit = ((shA >> 2) ^ (shA >> 1)) & 1u; shA = ((shA << 1) | bit) & 7u; if (! shA) shA = 1;
                    bit = ((shB >> 4) ^ (shB >> 2)) & 1u; shB = ((shB << 1) | bit) & 31u; if (! shB) shB = 1;
                    shState = ((shA * 0x49u) ^ (shB * 0x21u)) & 0xFFFu;
                }
                else
                {
                    const uint32_t nb = N.externallyDriven[SH_DATA] ? (inV (SH_DATA) > 5.0f ? 1u : 0u) : ((shMem16 >> 15) & 1u);
                    shMem16 = ((shMem16 << 1) | nb) & 0xFFFFu;
                    shState = shMem16;
                }
                if (! N.externallyDriven[SH_SH_IN])
                {
                    shSh1 = ((shState >> 1) & 1u) * 10.0f;
                    shSh3 = (float) ((shState >> 3) & 7u) / 7.0f * 10.0f;
                }
            }
            if (N.externallyDriven[SH_SH_IN] && shShIn.process (inV (SH_SH_IN)) > 0)
            {
                shSh1 = ((shState >> 1) & 1u) * 10.0f;
                shSh3 = (float) ((shState >> 3) & 7u) / 7.0f * 10.0f;
            }
            out[SH_1BIT_DIR] = (shState & 1u) * 10.0f;
            out[SH_2BIT_DIR] = (float) ((shState >> 2) & 3u) / 3.0f * 10.0f;
            out[SH_1BIT_SH] = shSh1;
            out[SH_3BIT_SH] = shSh3;
        }

        // ---------------- LFO ----------------
        {
            const int range = (int) p[P_LFO_RANGE];
            const float lo = range == LFO_LOW ? 0.01f : (range == LFO_HI ? 10.0f : 0.1f);
            const float hi = range == LFO_LOW ? 2.0f : (range == LFO_HI ? 2000.0f : 40.0f);
            const float hz = lo * std::pow (hi / lo, p[P_LFO_FREQ]) * std::exp2 (p[P_LFO_AMT] * cv01 (inV (LFO_MOD)) * 6.0f);
            if (lfoSync.process (inV (LFO_SYNC)) > 0) lfoPhase = 0.0;
            lfoPhase += hz / fs;
            lfoPhase -= std::floor (lfoPhase);
            const float s = clampf (p[P_LFO_SHAPE], 0.001f, 0.999f);
            const float ph = (float) lfoPhase;
            const float tri = ph < s ? ph / s : 1.0f - (ph - s) / (1.0f - s);
            out[LFO_TRI] = tri * 10.0f;
            out[LFO_SQR] = ph < 0.5f ? 10.0f : 0.0f;
        }

        // ---------------- FX ----------------
        const int volP[4] = { P_BD_VOL, P_BASS_VOL, P_SD_VOL, P_HHT_VOL };
        const int fxP[4] = { P_BD_FX, P_BASS_FX, P_SD_FX, P_HHT_FX };
        float send = 0.0f, dry = 0.0f;
        for (int v = 0; v < 4; ++v)
        {
            const float vo = out[voicePins (v).out];
            send += vo * p[fxP[v]];             // pre-fader send
            dry += vo * volCurve (p[volP[v]]);
        }
        const int route = (int) p[P_FX_ROUTE];
        const float dIn = (route != ROUTE_REV ? send : 0.0f) + inV (FX_DLY_IN);
        const float rIn = (route != ROUTE_DLY ? send : 0.0f) + inV (FX_REV_IN);
        FxProcessor::Params fp;
        fp.mode = (int) p[P_FX_MODE];
        fp.time = clampf (p[P_FX_TIME] + inV (FX_TIME_MOD) * 0.1f, 0.0f, 1.0f);
        fp.tune = clampf (p[P_FX_TUNE] + inV (FX_TUNE_MOD) * 0.1f, 0.0f, 1.0f);
        fp.fb = clampf (p[P_FX_FB] + inV (FX_FB_MOD) * 0.1f, 0.0f, 1.0f);
        fp.clockFactor = 1.0f - p[P_FX_CLKMOD] * cv01 (inV (FX_CLKMOD_MOD)) * (6.0f / 7.0f);
        fp.mad = inV (FX_MAD);
        fxOut = fx.process (dIn, rIn, fp);
        clipAny |= fxOut.clip;
        out[FX_DLY_OUT] = fxOut.stereo ? fxOut.l : fxOut.dly;
        out[FX_REV_OUT] = fxOut.stereo ? fxOut.r : fxOut.rev;

        // ---------------- MAIN MIX ----------------
        dry += inV (MIXIN);
        float mix[2];
        if (fxOut.stereo)
        {
            const float g = 0.5f * (volCurve (p[P_FX_DLYOUT]) + volCurve (p[P_FX_REVOUT]));
            mix[0] = dry + fxOut.l * g; mix[1] = dry + fxOut.r * g;
        }
        else
            mix[0] = mix[1] = dry + out[FX_DLY_OUT] * volCurve (p[P_FX_DLYOUT]) + out[FX_REV_OUT] * volCurve (p[P_FX_REVOUT]);

        // ---------------- DISTORTION (parallel) + CRUSH SEND ----------------
        float crushMod = 0.5f;
        switch ((int) p[P_CRUSH_MOD_SRC])
        {
            case CR_LFO_TRI: crushMod = out[LFO_TRI] * 0.1f; break;
            case CR_LFO_SQR: crushMod = out[LFO_SQR] * 0.1f; break;
            case CR_SHAOS_3BIT: crushMod = out[SH_3BIT_SH] * 0.1f; break;
            case CR_SHAOS_1BIT: crushMod = out[SH_1BIT_DIR] * 0.1f; break;
            case CR_BASS: crushMod = clampf (out[BASS_OUT] * 0.1f + 0.5f, 0.0f, 1.0f); break;
            case CR_NOISE: crushMod = clampf (out[NOISE] * 0.1f + 0.5f, 0.0f, 1.0f); break;
            default: break;
        }
        const float crushRate = 100.0f * std::exp2 (p[P_CRUSH_RATE] * 8.0f
                                + (p[P_CRUSH_MOD_SRC] >= 1.0f ? p[P_CRUSH_MOD_AMT] * (crushMod - 0.5f) * 6.0f : 0.0f));
        crushPhase += clampf (crushRate, 1.0f, f) / f;
        const bool crushTick = crushPhase >= 1.0f;
        if (crushTick) crushPhase -= std::floor (crushPhase);
        const float steps = std::exp2 (2.0f + p[P_CRUSH_BITS] * 14.0f) * 0.5f;

        const float drive = 1.0f + p[P_DIST_DRIVE] * p[P_DIST_DRIVE] * 60.0f;
        const float pushFc = 40.0f * std::exp2 (p[P_DIST_PUSH_FREQ] * 7.0f);
        const float slewFc = 20000.0f * std::exp2 (-p[P_DIST_SLEW] * 4.0f);
        const float glueFc = 18000.0f * std::exp2 (-p[P_CRUSH_GLUE] * 4.5f);
        float res[2];
        const int nch = fxOut.stereo ? 2 : 1;
        for (int c = 0; c < nch; ++c)
        {
            const float x = mix[c] * 0.2f; // volts -> +-1
            // resonant low-pass push into the clipper
            distPushSvf[c].set (pushFc, resoToDamping (p[P_DIST_PUSH_RES] * 0.9f), f);
            distPushSvf[c].process (x, true);
            const float pre = x + p[P_DIST_PUSH] * distPushSvf[c].lp * 3.0f;
            float wet = asymClip (pre * drive, p[P_DIST_ASYM]);
            wet = distDc[c].process (wet);
            distSlew[c].setCutoff (slewFc, f);
            wet = distSlew[c].lp (wet);                          // RC slew / capacitor drag
            float y = x * (1.0f - 0.5f * p[P_DIST_MIX]) + wet * p[P_DIST_MIX] * 0.8f;

            // clock-starved crusher on a parallel send, glued back with LP + saturation
            if (crushTick) crushHold[c] = std::round (x * steps) / steps;
            crushGlueLp[c].setCutoff (glueFc, f);
            const float glued = lerp (crushHold[c], softClip (crushGlueLp[c].lp (crushHold[c]) * (1.0f + 2.0f * p[P_CRUSH_GLUE])), p[P_CRUSH_GLUE]);
            y += p[P_CRUSH_MIX] * glued;
            res[c] = y;
        }
        if (nch == 1) res[1] = res[0];

        const float master = volCurve (p[P_MASTER]);
        float L = res[0] * master, R = res[1] * master;
        if (! std::isfinite (L) || ! std::isfinite (R)) { L = R = 0.0f; reset(); }
        o.mainL[i] = L; o.mainR[i] = R;

        const bool post = p[P_DIRECT_POST] >= 0.5f;
        for (int v = 0; v < 4; ++v)
            if (o.direct[v]) o.direct[v][i] = out[voicePins (v).out] * 0.2f * (post ? volCurve (p[volP[v]]) : 1.0f);
        if (o.fxL) o.fxL[i] = out[FX_DLY_OUT] * 0.2f;
        if (o.fxR) o.fxR[i] = out[FX_REV_OUT] * 0.2f;
        for (int j = 0; j < 6; ++j)
            if (o.jack[j]) o.jack[j][i] = inV (JACK1 + j) * 0.2f;

        for (auto& v : out) if (! std::isfinite (v)) v = 0.0f;
    }

    // ---------------- indicators ----------------
    for (int v = 0; v < 4; ++v) ui.gateLed[v] = eg[(size_t) v].env;
    ui.bankLed = looper.getBank();
    ui.looperRunning = looper.isRunning();
    ui.clockLed = (clkCounter & 7) < 1 ? (clkCounter == 0 ? 1.0f : 0.5f) : 0.0f;
    ui.lfoLed = out[LFO_TRI] * 0.1f;
    ui.shaosLed = (shState & 1u) ? 1.0f : 0.0f;
    if (clipAny) clipHold = 0.15f;
    clipHold -= (float) numSamples / f;
    ui.clip = clipHold > 0.0f;
    midiLedHold -= (float) numSamples / f;
    if (midiLedHold <= 0.0f) ui.midiLed = 0;
    for (int pin = 0; pin < NumPins; ++pin)
        ui.pinV[pin] = (pinInfo (pin).kind == PinKind::In || pinInfo (pin).kind == PinKind::Passive) ? inV (pin) : out[(size_t) pin];
}
} // namespace gp
