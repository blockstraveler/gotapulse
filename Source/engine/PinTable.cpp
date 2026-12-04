#include "PinTable.h"
#include <cstring>

namespace gp
{
using K = PinKind;

static const PinInfo kPins[NumPins] = {
    { MJ1_JACK, "e0001", 20, 17,  "EURORACK 1", "EURORACK", K::Out },
    { MJ2_JACK, "e0002", 20, 40,  "EURORACK 2", "EURORACK", K::Out },
    { MJ3_JACK, "e0003", 20, 66,  "EURORACK 3", "EURORACK", K::Out },
    { MJ4_JACK, "e0004", 20, 91,  "EURORACK 4", "EURORACK", K::Out },
    { MJ5_JACK, "e0005", 20, 118, "EURORACK 5", "EURORACK", K::Out },
    { MJ6_JACK, "e0006", 20, 145, "EURORACK 6", "EURORACK", K::Out },
    { MJ7_JACK, "e0007", 20, 173, "EURORACK 7", "EURORACK", K::Out },
    { MJ8_JACK, "e0008", 20, 200, "EURORACK 8", "EURORACK", K::Out },
    { MJ1_PIN,  "e0018", 61, 16,  "EURORACK 1 PIN", "EURORACK", K::In },
    { MJ2_PIN,  "e0019", 61, 41,  "EURORACK 2 PIN", "EURORACK", K::In },
    { MJ3_PIN,  "e0020", 61, 66,  "EURORACK 3 PIN", "EURORACK", K::In },
    { MJ4_PIN,  "e0021", 61, 90,  "EURORACK 4 PIN", "EURORACK", K::In },
    { MJ5_PIN,  "e0022", 61, 118, "EURORACK 5 PIN", "EURORACK", K::In },
    { MJ6_PIN,  "e0023", 61, 145, "EURORACK 6 PIN", "EURORACK", K::In },
    { MJ7_PIN,  "e0024", 61, 173, "EURORACK 7 PIN", "EURORACK", K::In },
    { MJ8_PIN,  "e0025", 61, 200, "EURORACK 8 PIN", "EURORACK", K::In },

    { MIDICV1, "e0009", 21, 238, "MIDI CV 1 (KTR)", "MIDI CV", K::Out },
    { MIDICV2, "e0010", 21, 266, "MIDI CV 2", "MIDI CV", K::Out },
    { MIDICV3, "e0011", 21, 300, "MIDI CV 3", "MIDI CV", K::Out },
    { MIDICV4, "e0012", 21, 333, "MIDI CV 4", "MIDI CV", K::Out },

    { ATT1_OUT, "e0013", 21, 376,  "ATT 1 OUT", "ATT", K::Out },
    { ATT1_IN,  "e0030", 61, 376,  "ATT 1 IN",  "ATT", K::In },
    { ATT2_OUT, "e0014", 21, 470,  "ATT 2 OUT", "ATT", K::Out },
    { ATT2_IN,  "e0032", 61, 470,  "ATT 2 IN",  "ATT", K::In },
    { ATT3_OUT, "e0046", 100, 376, "ATT 3 OUT", "ATT", K::Out },
    { ATT3_IN,  "e0061", 140, 376, "ATT 3 IN",  "ATT", K::In },
    { ATT4_OUT, "e0047", 100, 470, "ATT 4 OUT", "ATT", K::Out },
    { ATT4_IN,  "e0063", 141, 470, "ATT 4 IN",  "ATT", K::In },

    { JACK1, "e0015", 21, 569, "1/4 JACK 1", "1/4 JACKS", K::In },
    { JACK2, "e0034", 61, 569, "1/4 JACK 2", "1/4 JACKS", K::In },
    { JACK3, "e0016", 21, 593, "1/4 JACK 3", "1/4 JACKS", K::In },
    { JACK4, "e0035", 61, 593, "1/4 JACK 4", "1/4 JACKS", K::In },
    { JACK5, "e0017", 21, 616, "1/4 JACK 5", "1/4 JACKS", K::In },
    { JACK6, "e0036", 61, 616, "1/4 JACK 6", "1/4 JACKS", K::In },

    { DIODE_A, "e0037", 100, 17, "DIODE ANODE",   "COMPONENTS", K::Passive },
    { DIODE_K, "e0049", 140, 17, "DIODE CATHODE", "COMPONENTS", K::Passive },
    { CAP01_A, "e0038", 100, 40, "CAP 0.1uF",     "COMPONENTS", K::Passive },
    { CAP01_B, "e0050", 140, 40, "CAP 0.1uF",     "COMPONENTS", K::Passive },
    { CAP10_A, "e0039", 100, 66, "CAP 10uF",      "COMPONENTS", K::Passive },
    { CAP10_B, "e0051", 140, 66, "CAP 10uF",      "COMPONENTS", K::Passive },
    { PULSE1_IN,  "e0040", 100, 89,  "PULSE CONV 1 IN",  "COMPONENTS", K::In },
    { PULSE1_OUT, "e0052", 140, 89,  "PULSE CONV 1 OUT", "COMPONENTS", K::Out },
    { PULSE2_IN,  "e0041", 100, 117, "PULSE CONV 2 IN",  "COMPONENTS", K::In },
    { PULSE2_OUT, "e0053", 140, 117, "PULSE CONV 2 OUT", "COMPONENTS", K::Out },

    { SH_1BIT_DIR, "e0042", 100, 159, "1BIT DIR", "SHAOS", K::Out },
    { SH_2BIT_DIR, "e0054", 140, 159, "2BIT DIR", "SHAOS", K::Out },
    { SH_1BIT_SH,  "e0043", 100, 181, "1BIT S/H", "SHAOS", K::Out },
    { SH_3BIT_SH,  "e0055", 140, 181, "3BIT S/H", "SHAOS", K::Out },
    { SH_SH_IN,    "e0044", 100, 255, "S/H",      "SHAOS", K::In },
    { SH_DATA,     "e0058", 140, 255, "DATA",     "SHAOS", K::In },
    { SH_CLK,      "e0045", 100, 277, "CLK",      "SHAOS", K::In },
    { SH_MOD,      "e0059", 140, 277, "MOD",      "SHAOS", K::In },

    { CLK_CLK,  "e0067", 196, 17, "CLK",  "CLOCK", K::Bi },
    { CLK_D16,  "e0077", 221, 17, "16",   "CLOCK", K::Out },
    { CLK_D8,   "e0091", 248, 17, "8",    "CLOCK", K::Out },
    { CLK_D4,   "e0092", 270, 17, "4",    "CLOCK", K::Out },
    { CLK_D2,   "e0068", 196, 40, "2",    "CLOCK", K::Out },
    { CLK_D1,   "e0078", 221, 40, "1",    "CLOCK", K::Out },
    { CLK_D05,  "e0093", 248, 40, "0.5",  "CLOCK", K::Out },
    { CLK_D025, "e0094", 270, 40, "0.25", "CLOCK", K::Out },
    { CLK_MOD,  "e0095", 270, 71, "MOD",  "CLOCK", K::In },

    { LRST,  "e0102", 309, 17, "LRST",  "UTILITY", K::In },
    { NOISE, "e0103", 309, 40, "NOISE", "UTILITY", K::Out },
    { P10V,  "e0104", 309, 63, "+10V",  "UTILITY", K::Out },
    { GND,   "e0105", 309, 85, "GND",   "UTILITY", K::Out },
    { MIXIN, "e0128", 418, 17, "MIX IN", "MIX IN", K::In },

    { VCA1_IN,  "e0137", 458, 17, "VCA 1 IN",  "VCA", K::In },
    { VCA1_OUT, "e0138", 458, 40, "VCA 1 OUT", "VCA", K::Out },
    { VCA1_CV,  "e0139", 458, 64, "VCA 1 CV",  "VCA", K::In },
    { VCA2_IN,  "e0141", 497, 17, "VCA 2 IN",  "VCA", K::In },
    { VCA2_OUT, "e0142", 497, 40, "VCA 2 OUT", "VCA", K::Out },
    { VCA2_CV,  "e0143", 497, 64, "VCA 2 CV",  "VCA", K::In },
    { INV_IN,   "e0150", 533, 17, "INV IN",    "INV", K::In },
    { INV_OUT,  "e0151", 533, 40, "INV OUT",   "INV", K::Out },
    { CINV_IN,  "e0161", 568, 17, "C.INV IN",  "C.INV", K::In },
    { CINV_OUT, "e0162", 568, 40, "C.INV OUT", "C.INV", K::Out },
    { CINV_CV,  "e0163", 568, 64, "C.INV CV",  "C.INV", K::In },
    { SW1_IN,   "e0171", 607, 17, "SWITCH 1 IN",  "SWITCH", K::In },
    { SW1_OUT,  "e0172", 607, 40, "SWITCH 1 OUT", "SWITCH", K::Out },
    { SW1_CV,   "e0173", 607, 64, "SWITCH 1 CV",  "SWITCH", K::In },
    { SW2_IN,   "e0175", 647, 17, "SWITCH 2 IN",  "SWITCH", K::In },
    { SW2_OUT,  "e0176", 647, 40, "SWITCH 2 OUT", "SWITCH", K::Out },
    { SW2_CV,   "e0177", 647, 64, "SWITCH 2 CV",  "SWITCH", K::In },

    { BD_MOD,  "e0081", 234, 181, "MOD",  "BD", K::In },
    { BD_WTF,  "e0082", 234, 255, "WTF?", "BD", K::Bi },
    { BD_OMG,  "e0083", 234, 277, "OMG!", "BD", K::Bi },
    { BD_EXT,  "e0084", 234, 352, "EXT",  "BD", K::In },
    { BD_OUT,  "e0085", 234, 374, "OUT",  "BD", K::Out },
    { BD_ENV,  "e0086", 234, 450, "ENV",  "BD", K::Out },
    { BD_TRIG, "e0087", 234, 472, "TRIG", "BD", K::Bi },
    { BD_CLK,  "e0106", 289, 569, "CLK",  "BD", K::In },

    { BASS_CVIN,      "e0107", 348, 17,  "CV IN",     "BASS", K::In },
    { BASS_SHAPE_MOD, "e0117", 385, 63,  "SHAPE MOD", "BASS", K::In },
    { BASS_WARP_MOD,  "e0118", 385, 84,  "WARP MOD",  "BASS", K::In },
    { BASS_TUNE_MOD,  "e0119", 383, 181, "MOD",       "BASS", K::In },
    { BASS_LPF_MOD,   "e0120", 383, 277, "LPF MOD",   "BASS", K::In },
    { BASS_EXT,       "e0121", 383, 352, "EXT",       "BASS", K::In },
    { BASS_OUT,       "e0122", 383, 374, "OUT",       "BASS", K::Out },
    { BASS_ENV,       "e0123", 383, 450, "ENV",       "BASS", K::Out },
    { BASS_TRIG,      "e0124", 383, 472, "TRIG",      "BASS", K::Bi },
    { BASS_CLK,       "e0135", 438, 569, "CLK",       "BASS", K::In },

    { SD_TUNE_MOD, "e0152", 533, 85,  "MOD",     "SD", K::In },
    { SD_BPF_MOD,  "e0153", 533, 277, "BPF MOD", "SD", K::In },
    { SD_EXT,      "e0154", 533, 352, "EXT",     "SD", K::In },
    { SD_OUT,      "e0155", 533, 374, "OUT",     "SD", K::Out },
    { SD_ENV,      "e0156", 533, 450, "ENV",     "SD", K::Out },
    { SD_TRIG,     "e0157", 533, 472, "TRIG",    "SD", K::Bi },
    { SD_CLK,      "e0169", 588, 569, "CLK",     "SD", K::In },

    { HHT_TUNE_MOD, "e0188", 682, 181, "MOD",     "HHT", K::In },
    { HHT_HPF_MOD,  "e0190", 682, 277, "HPF MOD", "HHT", K::In },
    { HHT_EXT,      "e0192", 682, 352, "EXT",     "HHT", K::In },
    { HHT_OUT,      "e0193", 682, 374, "OUT",     "HHT", K::Out },
    { HHT_ENV,      "e0195", 682, 450, "ENV",     "HHT", K::Out },
    { HHT_TRIG,     "e0196", 682, 472, "TRIG",    "HHT", K::Bi },
    { HHT_CLK,      "e0202", 737, 569, "CLK",     "HHT", K::In },

    { FX_TIME_MOD,   "e0204", 775, 73,  "TIME MOD",    "FX", K::In },
    { FX_MAD,        "e0214", 830, 73,  "MAD! / STEREO","FX", K::In },
    { FX_CLKMOD_MOD, "e0233", 885, 73,  "CLK MOD",     "FX", K::In },
    { FX_DLY_IN,     "e0215", 830, 157, "DLY IN",      "FX", K::In },
    { FX_REV_IN,     "e0216", 830, 181, "REV IN",      "FX", K::In },
    { FX_TUNE_MOD,   "e0206", 775, 181, "TUNE MOD",    "FX", K::In },
    { FX_FB_MOD,     "e0234", 885, 181, "FB MOD",      "FX", K::In },
    { FX_DLY_OUT,    "e0217", 830, 255, "DLY OUT",     "FX", K::Out },
    { FX_REV_OUT,    "e0218", 830, 277, "REV OUT",     "FX", K::Out },

    { LFO_MOD,  "e0219", 830, 374, "MOD",      "LFO", K::In },
    { LFO_SQR,  "e0221", 830, 450, "SQUARE",   "LFO", K::Out },
    { LFO_TRI,  "e0222", 830, 472, "TRIANGLE", "LFO", K::Out },
    { LFO_SYNC, "e0229", 866, 472, "SYNC",     "LFO", K::In },

    { TOUCH1, "e0211", 796, 569, "TOUCH CV 1", "CV", K::Out },
    { TOUCH2, "e0231", 868, 569, "TOUCH CV 2", "CV", K::Out },
};

const PinInfo& pinInfo (int pin) { return kPins[pin]; }

int pinForEditorId (const char* id)
{
    for (int i = 0; i < NumPins; ++i)
        if (std::strcmp (kPins[i].editorId, id) == 0)
            return i;
    return -1;
}

static const VoicePins kVoicePins[4] = {
    { BD_TRIG,   BD_ENV,   BD_OUT,   BD_EXT,   BD_CLK },
    { BASS_TRIG, BASS_ENV, BASS_OUT, BASS_EXT, BASS_CLK },
    { SD_TRIG,   SD_ENV,   SD_OUT,   SD_EXT,   SD_CLK },
    { HHT_TRIG,  HHT_ENV,  HHT_OUT,  HHT_EXT,  HHT_CLK },
};

const VoicePins& voicePins (int v) { return kVoicePins[v]; }
} // namespace gp
