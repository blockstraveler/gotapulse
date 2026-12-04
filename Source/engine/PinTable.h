#pragma once
#include <cstdint>

// Every patch point of the instrument. Each pin carries the identifier used by
// the online PULSAR-23 patch editor (https://p23.000fff.studio/) and its
// coordinates in that editor's 908 x 641 panel space, so patches map 1:1.
namespace gp
{
enum class PinKind : uint8_t
{
    Out,   // drives its net
    In,    // reads its net
    Bi,    // drives and reads (TRIG, CLK, bending nodes)
    Passive // single components (diode, capacitors) handled by the solver
};

enum Pin : int
{
    MJ1_JACK, MJ2_JACK, MJ3_JACK, MJ4_JACK, MJ5_JACK, MJ6_JACK, MJ7_JACK, MJ8_JACK,
    MJ1_PIN,  MJ2_PIN,  MJ3_PIN,  MJ4_PIN,  MJ5_PIN,  MJ6_PIN,  MJ7_PIN,  MJ8_PIN,
    MIDICV1, MIDICV2, MIDICV3, MIDICV4,
    ATT1_OUT, ATT1_IN, ATT2_OUT, ATT2_IN, ATT3_OUT, ATT3_IN, ATT4_OUT, ATT4_IN,
    JACK1, JACK2, JACK3, JACK4, JACK5, JACK6,
    DIODE_A, DIODE_K, CAP01_A, CAP01_B, CAP10_A, CAP10_B,
    PULSE1_IN, PULSE1_OUT, PULSE2_IN, PULSE2_OUT,
    SH_1BIT_DIR, SH_2BIT_DIR, SH_1BIT_SH, SH_3BIT_SH, SH_SH_IN, SH_DATA, SH_CLK, SH_MOD,
    CLK_CLK, CLK_D16, CLK_D8, CLK_D4, CLK_D2, CLK_D1, CLK_D05, CLK_D025, CLK_MOD,
    LRST, NOISE, P10V, GND, MIXIN,
    VCA1_IN, VCA1_OUT, VCA1_CV, VCA2_IN, VCA2_OUT, VCA2_CV,
    INV_IN, INV_OUT, CINV_IN, CINV_OUT, CINV_CV,
    SW1_IN, SW1_OUT, SW1_CV, SW2_IN, SW2_OUT, SW2_CV,
    BD_MOD, BD_WTF, BD_OMG, BD_EXT, BD_OUT, BD_ENV, BD_TRIG, BD_CLK,
    BASS_CVIN, BASS_SHAPE_MOD, BASS_WARP_MOD, BASS_TUNE_MOD, BASS_LPF_MOD,
    BASS_EXT, BASS_OUT, BASS_ENV, BASS_TRIG, BASS_CLK,
    SD_TUNE_MOD, SD_BPF_MOD, SD_EXT, SD_OUT, SD_ENV, SD_TRIG, SD_CLK,
    HHT_TUNE_MOD, HHT_HPF_MOD, HHT_EXT, HHT_OUT, HHT_ENV, HHT_TRIG, HHT_CLK,
    FX_TIME_MOD, FX_MAD, FX_CLKMOD_MOD, FX_DLY_IN, FX_REV_IN, FX_TUNE_MOD, FX_FB_MOD,
    FX_DLY_OUT, FX_REV_OUT,
    LFO_MOD, LFO_SQR, LFO_TRI, LFO_SYNC,
    TOUCH1, TOUCH2,
    NumPins
};

struct PinInfo
{
    Pin pin;
    const char* editorId;  // e.g. "e0085"
    float x, y;            // editor panel coordinates
    const char* label;     // functional label
    const char* group;     // module name
    PinKind kind;
};

const PinInfo& pinInfo (int pin);
int pinForEditorId (const char* id); // -1 when unknown

// Per-voice pin groups (BD, BASS, SD, HHT)
struct VoicePins { Pin trig, env, out, ext, clk; };
const VoicePins& voicePins (int voice);
} // namespace gp
