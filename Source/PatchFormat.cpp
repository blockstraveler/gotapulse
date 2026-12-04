#include "PatchFormat.h"
#include "PanelLayout.h"
#include "engine/Params.h"
#include "engine/PinTable.h"
#include <cmath>

namespace gp
{
const char* const kCableColours[18] = {
    "#ff3366", "#ff6600", "#ffcc00", "#00cc66", "#00ccff", "#000fff", "#9933ff", "#ffffff", "#ff99cc",
    "#99ff99", "#ff0000", "#cc6600", "#999900", "#006633", "#0066cc", "#6600cc", "#ff66cc", "#333333"
};

static constexpr double kPi = 3.14159265358979323846;
static constexpr double kStart = 2.0 * kPi / 3.0;   // 7 o'clock, screen angle (y down)
static constexpr double kSweep = 5.0 * kPi / 3.0;   // 300 degrees

static double wrap2Pi (double a)
{
    a = std::fmod (a, 2.0 * kPi);
    return a < 0 ? a + 2.0 * kPi : a;
}

double knobAngleForValue (float v)
{
    double a = kStart + juce::jlimit (0.0f, 1.0f, v) * kSweep;
    a = wrap2Pi (a);
    return a > kPi ? a - 2.0 * kPi : a; // atan2 range like the editor
}

float knobValueForAngle (double angle)
{
    const double rel = wrap2Pi (angle - kStart);
    if (rel <= kSweep) return (float) (rel / kSweep);
    // inside the dead zone at the bottom: snap to the nearer end
    return rel < kSweep + (2.0 * kPi - kSweep) * 0.5 ? 1.0f : 0.0f;
}

double switchAngleForIndex (int index, int n)
{
    if (n <= 2) return index == 0 ? kPi : 0.0;
    if (n == 3) return index == 0 ? kPi : (index == 1 ? -kPi / 2.0 : 0.0);
    // many positions: spread across the upper half (left -> right)
    return kPi + (double) index / (double) (n - 1) * kPi;
}

int switchIndexForAngle (double angle, int n)
{
    const double x = std::cos (angle), y = std::sin (angle);
    if (n <= 2) return x < 0 ? 0 : 1;
    if (n == 3)
    {
        if (y < -0.5 && std::abs (x) < 0.87) return 1;
        return x < 0 ? 0 : 2;
    }
    double a = wrap2Pi (angle - kPi); // 0 .. pi across the top
    if (a > kPi) a = a > 1.5 * kPi ? 0.0 : kPi;
    return juce::jlimit (0, n - 1, (int) std::lround (a / kPi * (n - 1)));
}

juce::String exportEditorJson (const PatchDocument& doc, const float* pv, const std::vector<int>& learn, bool markers)
{
    auto* root = new juce::DynamicObject();
    root->setProperty ("name", doc.name);
    root->setProperty ("notes", doc.notes);

    juce::Array<juce::var> conns;
    for (const auto& c : doc.cables)
    {
        if (c.a < 0 || c.b < 0 || c.a >= NumPins || c.b >= NumPins) continue;
        auto* o = new juce::DynamicObject();
        o->setProperty ("from", pinInfo (c.a).editorId);
        o->setProperty ("to", pinInfo (c.b).editorId);
        o->setProperty ("color", c.colour);
        conns.add (juce::var (o));
    }
    root->setProperty ("connections", conns);
    root->setProperty ("drawings", doc.drawings.isArray() ? doc.drawings : juce::var (juce::Array<juce::var>()));

    juce::Array<juce::var> km;
    if (markers)
    {
        for (const auto& c : panelControls())
        {
            const auto& d = paramDef (c.param);
            const double angle = c.type == CtlType::Knob ? knobAngleForValue (pv[c.param])
                                                         : switchAngleForIndex ((int) pv[c.param], d.numChoices);
            auto* o = new juce::DynamicObject();
            o->setProperty ("cx", c.x);
            o->setProperty ("cy", c.y);
            o->setProperty ("angle", angle);
            o->setProperty ("color", c.type == CtlType::Knob ? "#ff6600" : "#00ccff");
            o->setProperty ("size", c.type == CtlType::Knob ? juce::roundToInt (c.r * 1.6f) : 18);
            km.add (juce::var (o));
        }
    }
    root->setProperty ("knobMarkers", km);
    root->setProperty ("textAnnotations", doc.textAnnotations.isArray() ? doc.textAnnotations : juce::var (juce::Array<juce::var>()));

    auto* ext = new juce::DynamicObject();
    ext->setProperty ("format", 1);
    auto* params = new juce::DynamicObject();
    for (int i = 0; i < NumParams; ++i)
        params->setProperty (paramDef (i).id, pv[i]);
    ext->setProperty ("params", juce::var (params));
    juce::Array<juce::var> lv;
    for (int v : learn) lv.add (v);
    ext->setProperty ("midiLearn", lv);
    root->setProperty ("gotapulse", juce::var (ext));

    return juce::JSON::toString (juce::var (root), false);
}

ImportResult importEditorJson (const juce::String& json)
{
    ImportResult r;
    juce::var root;
    const auto parse = juce::JSON::parse (json, root);
    if (parse.failed() || ! root.isObject())
    {
        r.error = "Not a valid patch file (" + parse.getErrorMessage() + ")";
        return r;
    }

    r.doc.name = root.getProperty ("name", "Imported").toString();
    r.doc.notes = root.getProperty ("notes", "").toString();

    if (auto* conns = root.getProperty ("connections", {}).getArray())
    {
        int ci = 1;
        for (const auto& c : *conns)
        {
            const int a = pinForEditorId (c.getProperty ("from", "").toString().toRawUTF8());
            const int b = pinForEditorId (c.getProperty ("to", "").toString().toRawUTF8());
            if (a < 0 || b < 0) { ++r.unknownPoints; continue; }
            if (a == b) continue;
            bool dup = false;
            for (auto& e : r.doc.cables)
                if ((e.a == a && e.b == b) || (e.a == b && e.b == a)) dup = true;
            if (dup) continue;
            PatchCable pc;
            pc.a = a; pc.b = b;
            pc.colour = c.getProperty ("color", kCableColours[ci++ % 18]).toString();
            r.doc.cables.push_back (pc);
        }
    }
    if (root.getProperty ("drawings", {}).isArray()) r.doc.drawings = root.getProperty ("drawings", {});
    if (root.getProperty ("textAnnotations", {}).isArray()) r.doc.textAnnotations = root.getProperty ("textAnnotations", {});

    // Knob markers: snap each to the nearest control on the panel.
    if (auto* markers = root.getProperty ("knobMarkers", {}).getArray())
    {
        for (const auto& m : *markers)
        {
            const float x = (float) (double) m.getProperty ("cx", -1000.0);
            const float y = (float) (double) m.getProperty ("cy", -1000.0);
            const double angle = (double) m.getProperty ("angle", 0.0);
            const ControlPos* best = nullptr;
            float bestD = 1.0e9f;
            for (const auto& c : panelControls())
            {
                const float d = std::hypot (c.x - x, c.y - y);
                if (d < bestD) { bestD = d; best = &c; }
            }
            if (best == nullptr || bestD > juce::jmax (26.0f, best->r + 6.0f)) continue;
            const auto& d = paramDef (best->param);
            const float v = best->type == CtlType::Knob ? knobValueForAngle (angle)
                                                        : (float) switchIndexForAngle (angle, d.numChoices);
            r.paramValues.emplace_back (best->param, v);
            ++r.markersMatched;
        }
    }

    // Exact values written by this plugin override the markers.
    const auto ext = root.getProperty ("gotapulse", {});
    if (ext.isObject())
    {
        if (auto* obj = ext.getProperty ("params", {}).getDynamicObject())
        {
            r.paramValues.clear();
            for (const auto& prop : obj->getProperties())
            {
                const int idx = paramIndexForId (prop.name.toString().toRawUTF8());
                if (idx >= 0) r.paramValues.emplace_back (idx, (float) (double) prop.value);
            }
            r.exactParams = true;
        }
        if (auto* lv = ext.getProperty ("midiLearn", {}).getArray())
            for (const auto& v : *lv) r.learn.push_back ((int) v);
    }

    r.ok = true;
    return r;
}
} // namespace gp
