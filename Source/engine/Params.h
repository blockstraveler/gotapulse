#pragma once
// Parameter table shared by the engine, the plugin (APVTS) and the patch format.
namespace gp
{
enum ParamIndex : int
{
    // CLOCK
    P_CLK_TEMP, P_CLK_AMT, P_CLK_SRC,
    // BD
    P_BD_TUNE, P_BD_AMT, P_BD_PITCH, P_BD_DRIVE, P_BD_VOL, P_BD_FX, P_BD_ATT, P_BD_REL, P_BD_REC,
    // BASS
    P_BASS_SHAPE, P_BASS_WARP, P_BASS_TUNE, P_BASS_AMT, P_BASS_LPF, P_BASS_Q, P_BASS_VOL, P_BASS_FX,
    P_BASS_ATT, P_BASS_REL, P_BASS_MODE, P_BASS_REC,
    // SD
    P_SD_TUNE, P_SD_AMT, P_SD_CLAP, P_SD_MIX, P_SD_BPF, P_SD_Q, P_SD_VOL, P_SD_FX, P_SD_ATT, P_SD_REL, P_SD_REC,
    // HHT
    P_HHT_TUNE, P_HHT_WARP, P_HHT_HPF, P_HHT_Q, P_HHT_VOL, P_HHT_FX, P_HHT_ATT, P_HHT_REL, P_HHT_REC,
    // SHAOS
    P_SHAOS_FREQ, P_SHAOS_LEN,
    // FX
    P_FX_ROUTE, P_FX_MODE, P_FX_TIME, P_FX_CLKMOD, P_FX_TUNE, P_FX_FB, P_FX_DLYOUT, P_FX_REVOUT,
    // DISTORTION
    P_DIST_DRIVE, P_DIST_MIX,
    // LFO
    P_LFO_FREQ, P_LFO_AMT, P_LFO_SHAPE, P_LFO_RANGE,
    // Attenuators, master, touch CV
    P_ATT1, P_ATT2, P_ATT3, P_ATT4, P_MASTER, P_TOUCH1, P_TOUCH2,
    // ---- Extended (plugin-only) ----
    P_DIST_ASYM, P_DIST_PUSH, P_DIST_PUSH_FREQ, P_DIST_PUSH_RES, P_DIST_SLEW,
    P_CRUSH_MIX, P_CRUSH_RATE, P_CRUSH_BITS, P_CRUSH_MOD_SRC, P_CRUSH_MOD_AMT, P_CRUSH_GLUE,
    P_DIODE_TYPE, P_DIRECT_POST,
    NumParams
};

struct ParamDef
{
    const char* id;
    const char* name;
    float defaultValue;   // normalised 0..1 for continuous, index for choices
    int numChoices;       // 0 = continuous
    const char* choices;  // '|' separated
};

const ParamDef& paramDef (int index);
int paramIndexForId (const char* id); // -1 if unknown

enum ClockSource { CLK_INT = 0, CLK_EXT = 1, CLK_HOST = 2 };
enum RecMode { REC_REC = 0, REC_MUTE = 1, REC_PLAY = 2 };
enum BassMode { BASS_CV = 0, BASS_MIDI = 1, BASS_PRC = 2 };
enum FxRoute { ROUTE_DLY = 0, ROUTE_BOTH = 1, ROUTE_REV = 2 };
enum FxMode { FXM_BPF = 0, FXM_DBL = 1, FXM_PCH = 2 };
enum ShaosLen { SH_63 = 0, SH_16 = 1, SH_217 = 2 };
enum LfoRange { LFO_LOW = 0, LFO_HI = 1, LFO_MID = 2 };
enum CrushSrc { CR_OFF = 0, CR_LFO_TRI, CR_LFO_SQR, CR_SHAOS_3BIT, CR_SHAOS_1BIT, CR_BASS, CR_NOISE };
} // namespace gp
