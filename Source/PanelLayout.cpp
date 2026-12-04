#include "PanelLayout.h"
#include "engine/Params.h"

namespace gp
{
static constexpr float R = 23.0f;   // main knob radius
static constexpr float RS = 21.0f;  // attenuator knobs

const std::vector<ControlPos>& panelControls()
{
    static const std::vector<ControlPos> c = {
        { P_CLK_TEMP,   198, 121, R, "TEMP",    CtlType::Knob, nullptr },
        { P_CLK_AMT,    270, 121, R, "AMT",     CtlType::Knob, nullptr },
        { P_BASS_SHAPE, 348, 121, R, "SHAPE",   CtlType::Knob, nullptr },
        { P_BASS_WARP,  418, 121, R, "WARP",    CtlType::Knob, nullptr },
        { P_SD_TUNE,    497, 121, R, "TUNE",    CtlType::Knob, nullptr },
        { P_SD_AMT,     568, 121, R, "AMT",     CtlType::Knob, nullptr },
        { P_DIST_DRIVE, 644, 121, R, "DRIVE",   CtlType::Knob, nullptr },
        { P_DIST_MIX,   716, 121, R, "MIX",     CtlType::Knob, nullptr },
        { P_FX_TIME,    795, 121, R, "TIME",    CtlType::Knob, nullptr },
        { P_FX_CLKMOD,  866, 121, R, "CLK MOD", CtlType::Knob, nullptr },

        { P_BD_TUNE,    198, 218, R, "TUNE",  CtlType::Knob, nullptr },
        { P_BD_AMT,     270, 218, R, "AMT",   CtlType::Knob, nullptr },
        { P_BASS_TUNE,  348, 218, R, "TUNE",  CtlType::Knob, nullptr },
        { P_BASS_AMT,   418, 218, R, "AMT",   CtlType::Knob, nullptr },
        { P_SD_CLAP,    497, 218, R, "CLAP",  CtlType::Knob, nullptr },
        { P_SD_MIX,     568, 218, R, "MIX",   CtlType::Knob, nullptr },
        { P_HHT_TUNE,   644, 218, R, "TUNE",  CtlType::Knob, nullptr },
        { P_HHT_WARP,   716, 218, R, "WARP",  CtlType::Knob, nullptr },
        { P_FX_TUNE,    795, 218, R, "TUNE",  CtlType::Knob, nullptr },
        { P_FX_FB,      866, 218, R, "FB",    CtlType::Knob, nullptr },

        { P_BD_PITCH,   198, 315, R, "PITCH",   CtlType::Knob, nullptr },
        { P_BD_DRIVE,   270, 315, R, "DRIVE",   CtlType::Knob, nullptr },
        { P_BASS_LPF,   348, 315, R, "LPF FR",  CtlType::Knob, nullptr },
        { P_BASS_Q,     418, 315, R, "LPF Q",   CtlType::Knob, nullptr },
        { P_SD_BPF,     497, 315, R, "BPF FR",  CtlType::Knob, nullptr },
        { P_SD_Q,       568, 315, R, "BPF Q",   CtlType::Knob, nullptr },
        { P_HHT_HPF,    644, 315, R, "HPF FR",  CtlType::Knob, nullptr },
        { P_HHT_Q,      716, 315, R, "HPF Q",   CtlType::Knob, nullptr },
        { P_FX_DLYOUT,  795, 315, R, "DLY OUT", CtlType::Knob, nullptr },
        { P_FX_REVOUT,  866, 315, R, "REV OUT", CtlType::Knob, nullptr },
        { P_SHAOS_FREQ, 121, 315, R, "FREQ",    CtlType::Knob, nullptr },

        { P_BD_VOL,   198, 413, R, "VOL",  CtlType::Knob, nullptr },
        { P_BD_FX,    270, 413, R, "FX",   CtlType::Knob, nullptr },
        { P_BASS_VOL, 348, 413, R, "VOL",  CtlType::Knob, nullptr },
        { P_BASS_FX,  418, 413, R, "FX",   CtlType::Knob, nullptr },
        { P_SD_VOL,   497, 413, R, "VOL",  CtlType::Knob, nullptr },
        { P_SD_FX,    568, 413, R, "FX",   CtlType::Knob, nullptr },
        { P_HHT_VOL,  644, 413, R, "VOL",  CtlType::Knob, nullptr },
        { P_HHT_FX,   716, 413, R, "FX",   CtlType::Knob, nullptr },
        { P_LFO_FREQ, 794, 413, R, "FREQ", CtlType::Knob, nullptr },
        { P_LFO_AMT,  866, 413, R, "AMT",  CtlType::Knob, nullptr },

        { P_ATT1, 42,  412, RS, "", CtlType::Knob, nullptr },
        { P_ATT3, 121, 412, RS, "", CtlType::Knob, nullptr },
        { P_ATT2, 42,  507, RS, "", CtlType::Knob, nullptr },
        { P_ATT4, 121, 507, RS, "", CtlType::Knob, nullptr },

        { P_BD_ATT,   198, 512, R, "ATT", CtlType::Knob, nullptr },
        { P_BD_REL,   270, 512, R, "REL", CtlType::Knob, nullptr },
        { P_BASS_ATT, 348, 512, R, "ATT", CtlType::Knob, nullptr },
        { P_BASS_REL, 418, 512, R, "REL", CtlType::Knob, nullptr },
        { P_SD_ATT,   497, 512, R, "ATT", CtlType::Knob, nullptr },
        { P_SD_REL,   568, 512, R, "REL", CtlType::Knob, nullptr },
        { P_HHT_ATT,  644, 512, R, "ATT", CtlType::Knob, nullptr },
        { P_HHT_REL,  716, 512, R, "REL", CtlType::Knob, nullptr },
        { P_LFO_SHAPE, 794, 512, R, "SHAPE", CtlType::Knob, nullptr },

        { P_MASTER, 718, 42, 26.0f, "VOLUME", CtlType::Knob, nullptr },

        { P_CLK_SRC,    233, 71,  9, "",          CtlType::Switch, "INT|EXT|MIDI" },
        { P_BASS_MODE,  383, 30,  9, "",          CtlType::Switch, "CV|MIDI|PRC" },
        { P_SHAOS_LEN,  119, 218, 9, "",          CtlType::Switch, "63|16|217" },
        { P_FX_ROUTE,   798, 38,  9, "FX",        CtlType::Switch, "DLY|BOTH|REV" },
        { P_FX_MODE,    868, 38,  9, "",          CtlType::Switch, "BPF|DBL|PCH" },
        { P_LFO_RANGE,  866, 515, 9, "",          CtlType::Switch, "LOW|HI|MID" },
        { P_BD_REC,     238, 569, 9, "",          CtlType::Switch, "REC|MUTE|PLAY" },
        { P_BASS_REC,   386, 569, 9, "",          CtlType::Switch, "REC|MUTE|PLAY" },
        { P_SD_REC,     536, 569, 9, "",          CtlType::Switch, "REC|MUTE|PLAY" },
        { P_HHT_REC,    684, 569, 9, "",          CtlType::Switch, "REC|MUTE|PLAY" },
    };
    return c;
}

const std::vector<ControlPos>& extendedControls()
{
    const float y = kPanelH + 44.0f, r = 15.0f;
    static const std::vector<ControlPos> c = {
        { P_DIST_ASYM,      40,  y, r, "ASYM",      CtlType::Knob, nullptr },
        { P_DIST_PUSH,      95,  y, r, "LP PUSH",   CtlType::Knob, nullptr },
        { P_DIST_PUSH_FREQ, 150, y, r, "PUSH FR",   CtlType::Knob, nullptr },
        { P_DIST_PUSH_RES,  205, y, r, "PUSH RES",  CtlType::Knob, nullptr },
        { P_DIST_SLEW,      260, y, r, "RC SLEW",   CtlType::Knob, nullptr },
        { P_CRUSH_MIX,      345, y, r, "CRUSH",     CtlType::Knob, nullptr },
        { P_CRUSH_RATE,     400, y, r, "CLOCK",     CtlType::Knob, nullptr },
        { P_CRUSH_BITS,     455, y, r, "BITS",      CtlType::Knob, nullptr },
        { P_CRUSH_MOD_AMT,  510, y, r, "MOD DEPTH", CtlType::Knob, nullptr },
        { P_CRUSH_GLUE,     565, y, r, "GLUE",      CtlType::Knob, nullptr },
        { P_CRUSH_MOD_SRC,  650, y, 9, "CLOCK MOD", CtlType::Switch, nullptr },
        { P_DIODE_TYPE,     760, y, 9, "DIODE",     CtlType::Switch, "Si|Ge" },
        { P_DIRECT_POST,    850, y, 9, "DIRECT OUTS", CtlType::Switch, "PRE|POST" },
    };
    return c;
}

const std::vector<SectionBox>& panelSections()
{
    static const std::vector<SectionBox> s = {
        { 4, 4, 74, 206, nullptr },            // eurorack adapters
        { 82, 4, 76, 134, nullptr },           // components
        { 82, 142, 76, 212, "SHAOS" },
        { 4, 214, 74, 140, "MIDI CV" },
        { 4, 358, 74, 90, nullptr },  { 82, 358, 76, 90, nullptr },
        { 4, 452, 74, 94, nullptr },  { 82, 452, 76, 94, nullptr },
        { 4, 550, 74, 87, "1/4 JACKS" },
        { 82, 550, 76, 87, "REC.CONT" },
        { 161, 4, 126, 160, "CLOCK" },
        { 291, 4, 37, 98, nullptr },           // LRST / NOISE / +10V / GND
        { 331, 4, 64, 38, nullptr },           // CV IN + mode switch
        { 399, 4, 38, 30, nullptr },           // MIX IN
        { 440, 4, 222, 80, nullptr },          // VCA / INV / SWITCHES
        { 666, 4, 88, 78, nullptr },           // VOLUME
        { 758, 4, 146, 352, "FX" },
        { 161, 168, 146, 469, "BD" },
        { 310, 46, 147, 591, "BASS" },
        { 460, 88, 146, 549, "SD" },
        { 609, 86, 146, 78, "DISTORTION" },
        { 609, 168, 146, 469, "HHT" },
        { 758, 360, 146, 188, "LFO" },
        { 758, 552, 72, 85, "CV" },
        { 832, 552, 72, 85, "CV" },
    };
    return s;
}

const std::vector<ButtonPos>& panelButtons()
{
    static const std::vector<ButtonPos> b = {
        { "rst",      195, 71, 8, "RST" },
        { "lrn_shape", 349, 60, 7, "LRN" }, { "lrn_warp", 418, 60, 7, "LRN" },
        { "lrn_cv1", 60, 235, 7, "LRN" }, { "lrn_cv2", 60, 267, 7, "LRN" },
        { "lrn_cv3", 60, 300, 7, "LRN" }, { "lrn_cv4", 60, 331, 7, "LRN" },
        { "lrn_bd", 233, 543, 7, "LRN" }, { "lrn_bass", 383, 543, 7, "LRN" },
        { "lrn_sd", 533, 543, 7, "LRN" }, { "lrn_hht", 681, 543, 7, "LRN" },
        { "add_bd", 198, 606, 16, "ADD" },   { "del_bd", 270, 606, 16, "DEL" },
        { "add_bass", 348, 606, 16, "ADD" }, { "del_bass", 418, 606, 16, "DEL" },
        { "add_sd", 497, 606, 16, "ADD" },   { "del_sd", 568, 606, 16, "DEL" },
        { "add_hht", 644, 606, 16, "ADD" },  { "del_hht", 716, 606, 16, "DEL" },
        { "bank", 120, 568, 14, "BANK" }, { "L", 100, 607, 13, "L" }, { "M", 141, 607, 13, "M" },
    };
    return b;
}

const std::vector<LedPos>& panelLeds()
{
    static const std::vector<LedPos> l = {
        { "clock", 233, 121, 0xff36d65au },
        { "bank0", 178, 569, 0xffffd400u }, { "bank1", 328, 569, 0xffffd400u },
        { "bank2", 477, 569, 0xffffd400u }, { "bank3", 626, 569, 0xffffd400u },
        { "gate0", 233, 606, 0xffff3030u }, { "gate1", 383, 606, 0xffff3030u },
        { "gate2", 533, 606, 0xffff3030u }, { "gate3", 681, 606, 0xffff3030u },
        { "pwr", 683, 15, 0xffffd400u }, { "midi", 683, 60, 0xff36d65au },
        { "clip", 830, 17, 0xffffd400u }, { "lfo", 830, 413, 0xff36d65au },
        { "shaos", 119, 196, 0xff36d65au },
    };
    return l;
}

const ControlPos* findControl (int param)
{
    for (auto& c : panelControls()) if (c.param == param) return &c;
    for (auto& c : extendedControls()) if (c.param == param) return &c;
    return nullptr;
}
} // namespace gp
