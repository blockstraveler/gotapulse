#include "Params.h"
#include <cstring>

namespace gp
{
static const ParamDef kParams[NumParams] = {
    { "clk_temp",  "Clock Tempo",        0.45f, 0, nullptr },
    { "clk_amt",   "Clock Mod Amount",   0.0f,  0, nullptr },
    { "clk_src",   "Clock Source",       2.0f,  3, "INT|EXT|MIDI/HOST" },

    { "bd_tune",   "BD Tune",            0.35f, 0, nullptr },
    { "bd_amt",    "BD Mod Amount",      0.0f,  0, nullptr },
    { "bd_pitch",  "BD Pitch",           0.5f,  0, nullptr },
    { "bd_drive",  "BD Drive",           0.3f,  0, nullptr },
    { "bd_vol",    "BD Volume",          0.8f,  0, nullptr },
    { "bd_fx",     "BD FX Send",         0.0f,  0, nullptr },
    { "bd_att",    "BD Attack",          0.0f,  0, nullptr },
    { "bd_rel",    "BD Release",         0.45f, 0, nullptr },
    { "bd_rec",    "BD Rec/Play",        2.0f,  3, "REC|MUTE|PLAY" },

    { "bass_shape","BASS Shape",         0.3f,  0, nullptr },
    { "bass_warp", "BASS Warp",          0.1f,  0, nullptr },
    { "bass_tune", "BASS Tune",          0.5f,  0, nullptr },
    { "bass_amt",  "BASS Mod Amount",    0.0f,  0, nullptr },
    { "bass_lpf",  "BASS LPF Freq",      0.6f,  0, nullptr },
    { "bass_q",    "BASS LPF Q",         0.2f,  0, nullptr },
    { "bass_vol",  "BASS Volume",        0.7f,  0, nullptr },
    { "bass_fx",   "BASS FX Send",       0.0f,  0, nullptr },
    { "bass_att",  "BASS Attack",        0.0f,  0, nullptr },
    { "bass_rel",  "BASS Release",       0.4f,  0, nullptr },
    { "bass_mode", "BASS CV/MIDI/PRC",   1.0f,  3, "CV|MIDI|PRC" },
    { "bass_rec",  "BASS Rec/Play",      2.0f,  3, "REC|MUTE|PLAY" },

    { "sd_tune",   "SD Tune",            0.5f,  0, nullptr },
    { "sd_amt",    "SD Mod Amount",      0.0f,  0, nullptr },
    { "sd_clap",   "SD Clap",            0.0f,  0, nullptr },
    { "sd_mix",    "SD Noise Mix",       0.5f,  0, nullptr },
    { "sd_bpf",    "SD BPF Freq",        0.45f, 0, nullptr },
    { "sd_q",      "SD BPF Q",           0.5f,  0, nullptr },
    { "sd_vol",    "SD Volume",          0.7f,  0, nullptr },
    { "sd_fx",     "SD FX Send",         0.1f,  0, nullptr },
    { "sd_att",    "SD Attack",          0.0f,  0, nullptr },
    { "sd_rel",    "SD Release",         0.35f, 0, nullptr },
    { "sd_rec",    "SD Rec/Play",        2.0f,  3, "REC|MUTE|PLAY" },

    { "hht_tune",  "HHT Tune",           0.6f,  0, nullptr },
    { "hht_warp",  "HHT Warp",           0.0f,  0, nullptr },
    { "hht_hpf",   "HHT HPF Freq",       0.6f,  0, nullptr },
    { "hht_q",     "HHT HPF Q",          0.2f,  0, nullptr },
    { "hht_vol",   "HHT Volume",         0.6f,  0, nullptr },
    { "hht_fx",    "HHT FX Send",        0.0f,  0, nullptr },
    { "hht_att",   "HHT Attack",         0.0f,  0, nullptr },
    { "hht_rel",   "HHT Release",        0.2f,  0, nullptr },
    { "hht_rec",   "HHT Rec/Play",       2.0f,  3, "REC|MUTE|PLAY" },

    { "shaos_freq","SHAOS Freq",         0.4f,  0, nullptr },
    { "shaos_len", "SHAOS Length",       0.0f,  3, "63|16|217" },

    { "fx_route",  "FX DLY/REV",         0.0f,  3, "DLY|BOTH|REV" },
    { "fx_mode",   "FX BPF/DBL/PCH",     1.0f,  3, "BPF|DBL|PCH" },
    { "fx_time",   "FX Time",            0.5f,  0, nullptr },
    { "fx_clkmod", "FX Clock Mod",       0.0f,  0, nullptr },
    { "fx_tune",   "FX Tune",            0.5f,  0, nullptr },
    { "fx_fb",     "FX Feedback",        0.4f,  0, nullptr },
    { "fx_dlyout", "FX Delay Return",    0.3f,  0, nullptr },
    { "fx_revout", "FX Reverb Return",   0.3f,  0, nullptr },

    { "dist_drive","Distortion Drive",   0.2f,  0, nullptr },
    { "dist_mix",  "Distortion Mix",     0.0f,  0, nullptr },

    { "lfo_freq",  "LFO Freq",           0.4f,  0, nullptr },
    { "lfo_amt",   "LFO Mod Amount",     0.0f,  0, nullptr },
    { "lfo_shape", "LFO Shape",          0.5f,  0, nullptr },
    { "lfo_range", "LFO Range",          0.0f,  3, "LOW|HI|MID" },

    { "att1",      "Attenuator 1",       0.5f,  0, nullptr },
    { "att2",      "Attenuator 2",       0.5f,  0, nullptr },
    { "att3",      "Attenuator 3",       0.5f,  0, nullptr },
    { "att4",      "Attenuator 4",       0.5f,  0, nullptr },
    { "master",    "Master Volume",      0.75f, 0, nullptr },
    { "touch1",    "Touch CV 1",         0.0f,  0, nullptr },
    { "touch2",    "Touch CV 2",         0.0f,  0, nullptr },

    { "x_asym",      "Dist Asymmetry",     0.5f,  0, nullptr },
    { "x_push",      "Dist LP Push",       0.0f,  0, nullptr },
    { "x_push_freq", "Dist Push Freq",     0.3f,  0, nullptr },
    { "x_push_res",  "Dist Push Res",      0.4f,  0, nullptr },
    { "x_slew",      "Dist Slew (RC)",     0.3f,  0, nullptr },
    { "x_crush_mix", "Crush Send",         0.0f,  0, nullptr },
    { "x_crush_rate","Crush Clock",        0.5f,  0, nullptr },
    { "x_crush_bits","Crush Bits",         0.6f,  0, nullptr },
    { "x_crush_src", "Crush Clock Mod",    0.0f,  7, "OFF|LFO TRI|LFO SQR|SHAOS 3BIT|SHAOS 1BIT|BASS|NOISE" },
    { "x_crush_mod", "Crush Mod Depth",    0.5f,  0, nullptr },
    { "x_crush_glue","Crush Glue",         0.5f,  0, nullptr },
    { "x_diode",     "Diode Type",         0.0f,  2, "SILICON|GERMANIUM" },
    { "x_direct",    "Direct Outs",        0.0f,  2, "PRE-FADER|POST-FADER" },
};

const ParamDef& paramDef (int index) { return kParams[index]; }

int paramIndexForId (const char* id)
{
    for (int i = 0; i < NumParams; ++i)
        if (std::strcmp (kParams[i].id, id) == 0)
            return i;
    return -1;
}
} // namespace gp
