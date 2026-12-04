#pragma once
#include <juce_core/juce_core.h>
#include <vector>

// Reads and writes the JSON patch files of the online PULSAR-23 patch editor
// (https://p23.000fff.studio/):
//   { name, notes, connections:[{from,to,color}], drawings, knobMarkers, textAnnotations }
// Exported files additionally carry a "gotapulse" block with exact parameter
// values; the web editor ignores it, and knob markers keep the settings
// visible (and recoverable) there.
namespace gp
{
struct PatchCable
{
    int a = -1, b = -1;
    juce::String colour { "#ff6600" };
};

struct PatchDocument
{
    juce::String name { "Untitled" };
    juce::String notes;
    std::vector<PatchCable> cables;
    juce::var drawings { juce::Array<juce::var>() };
    juce::var textAnnotations { juce::Array<juce::var>() };
};

struct ImportResult
{
    bool ok = false;
    juce::String error;
    PatchDocument doc;
    std::vector<std::pair<int, float>> paramValues; // param index -> value (choices as index)
    bool exactParams = false;                        // came from a "gotapulse" block
    std::vector<int> learn;                          // packed MIDI-learn slots, if present
    int unknownPoints = 0;
    int markersMatched = 0;
};

// value -> marker angle in screen radians (as used by the editor)
double knobAngleForValue (float normalised);
float knobValueForAngle (double angle);
double switchAngleForIndex (int index, int numPositions);
int switchIndexForAngle (double angle, int numPositions);

juce::String exportEditorJson (const PatchDocument& doc, const float* paramValues,
                               const std::vector<int>& learn, bool includeKnobMarkers = true);
ImportResult importEditorJson (const juce::String& json);

extern const char* const kCableColours[18];
} // namespace gp
