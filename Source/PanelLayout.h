#pragma once
#include <vector>

// Positions of the front-panel controls in the online editor's coordinate
// space (908 x 641). Knob markers in editor patches are matched against these.
namespace gp
{
enum class CtlType { Knob, Switch };

struct ControlPos
{
    int param;
    float x, y, r;
    const char* label;
    CtlType type;
    const char* posLabels; // switch position captions, '|' separated
};

struct SectionBox
{
    float x, y, w, h;
    const char* title; // nullptr = untitled
};

struct ButtonPos { const char* id; float x, y, r; const char* label; };
struct LedPos { const char* id; float x, y; unsigned colour; };

constexpr float kPanelW = 908.0f, kPanelH = 641.0f, kExtH = 96.0f;

const std::vector<ControlPos>& panelControls();     // knobs + switches on the hardware panel
const std::vector<ControlPos>& extendedControls();  // plugin-only strip under the panel
const std::vector<SectionBox>& panelSections();
const std::vector<ButtonPos>& panelButtons();
const std::vector<LedPos>& panelLeds();
const ControlPos* findControl (int param);
} // namespace gp
