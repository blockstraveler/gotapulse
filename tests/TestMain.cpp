// Headless checks for the engine and the editor-compatible patch format.
#include <juce_core/juce_core.h>
#include <set>
#include "PatchFormat.h"
#include "PanelLayout.h"
#include "engine/Engine.h"

using namespace gp;

static int failures = 0;
#define CHECK(cond, msg) do { if (! (cond)) { ++failures; std::printf ("FAIL: %s  (%s:%d)\n", msg, __FILE__, __LINE__); } \
                              else std::printf ("ok    %s\n", msg); } while (0)

static int pin (const char* id) { return pinForEditorId (id); }

struct Render
{
    double rms[16] {}; double peak[16] {}; double minV[16] {};
    bool finite = true;
};

static Render render (Engine& e, const std::vector<Cable>& cables, float* params, double seconds,
                      HostTime host = {}, std::function<void (int)> perBlock = {})
{
    auto nl = Netlist::build (cables);
    e.setNetlist (nl.get());
    const int bs = 256;
    std::vector<std::vector<float>> buf (16, std::vector<float> (bs));
    EngineOutputs o;
    o.mainL = buf[0].data(); o.mainR = buf[1].data();
    for (int v = 0; v < 4; ++v) o.direct[v] = buf[(size_t) (2 + v)].data();
    o.fxL = buf[6].data(); o.fxR = buf[7].data();
    for (int j = 0; j < 6; ++j) o.jack[j] = buf[(size_t) (8 + j)].data();
    Render r;
    for (auto& m : r.minV) m = 1e9;
    const int blocks = (int) (seconds * 48000.0 / bs);
    for (int b = 0; b < blocks; ++b)
    {
        if (perBlock) perBlock (b);
        e.process (bs, params, nullptr, nullptr, nullptr, 0, host, o);
        if (host.valid && host.playing) host.ppq += bs * host.bpm / 60.0 / 48000.0;
        for (int c = 0; c < 14; ++c)
            for (float x : buf[(size_t) c])
            {
                if (! std::isfinite (x)) r.finite = false;
                r.rms[c] += (double) x * x;
                r.peak[c] = std::max (r.peak[c], (double) std::abs (x));
                r.minV[c] = std::min (r.minV[c], (double) x);
            }
    }
    for (auto& x : r.rms) x = std::sqrt (x / (blocks * bs));
    e.setNetlist (nullptr);
    return r;
}

static void defaults (float* p) { for (int i = 0; i < NumParams; ++i) p[i] = paramDef (i).defaultValue; }

int main()
{
    // ---------------- pin table ----------------
    {
        std::set<std::string> ids;
        for (int i = 0; i < NumPins; ++i) ids.insert (pinInfo (i).editorId);
        CHECK (NumPins == 130 && ids.size() == 130, "130 unique patch points, matching the online editor");
        CHECK (pin ("e0085") == BD_OUT && pin ("e0094") == CLK_D025 && pin ("e0231") == TOUCH2, "editor ids map to functions");
        bool inOrder = true;
        for (int i = 0; i < NumPins; ++i) if (pinInfo (i).pin != i) inOrder = false;
        CHECK (inOrder, "pin table order matches enum");
    }

    // ---------------- knob angle maths ----------------
    {
        bool ok = true;
        for (float v = 0.0f; v <= 1.0f; v += 0.05f)
            if (std::abs (knobValueForAngle (knobAngleForValue (v)) - v) > 1e-4f) ok = false;
        CHECK (ok, "knob value <-> marker angle round trip");
        CHECK (std::abs (knobValueForAngle (-juce::MathConstants<double>::halfPi) - 0.5f) < 1e-4f, "pointer straight up = 50%");
        for (int n : { 2, 3 })
            for (int i = 0; i < n; ++i)
                CHECK (switchIndexForAngle (switchAngleForIndex (i, n), n) == i, "switch position <-> marker angle");
    }

    // ---------------- editor JSON ----------------
    {
        PatchDocument doc;
        doc.name = "Round trip";
        doc.notes = "notes";
        doc.cables.push_back ({ CLK_D4, PULSE2_IN, "#ff6600" });
        doc.cables.push_back ({ PULSE2_OUT, BD_TRIG, "#00ccff" });
        float pv[NumParams]; defaults (pv);
        pv[P_BD_TUNE] = 0.123f; pv[P_FX_MODE] = 2.0f;
        const auto json = exportEditorJson (doc, pv, { 1, 2, 3 });
        juce::var v = juce::JSON::parse (json);
        CHECK (v["connections"].size() == 2 && v["connections"][0]["from"].toString() == "e0092", "export writes editor connections");
        CHECK (v["knobMarkers"].size() == (int) panelControls().size(), "export writes a knob marker per control");
        auto r = importEditorJson (json);
        CHECK (r.ok && r.doc.cables.size() == 2 && r.doc.cables[1].b == BD_TRIG, "import restores cables");
        float tune = -1, mode = -1;
        for (auto [i, val] : r.paramValues) { if (i == P_BD_TUNE) tune = val; if (i == P_FX_MODE) mode = val; }
        CHECK (r.exactParams && std::abs (tune - 0.123f) < 1e-6f && mode == 2.0f, "import restores exact parameters");
        CHECK (r.learn.size() == 3 && r.learn[2] == 3, "import restores MIDI learn");

        // A file as the web editor writes it: no plugin block, only markers.
        const juce::String editorFile = R"({
          "name": "From web", "notes": "",
          "connections": [ {"from":"e0068","to":"e0040","color":"#ff3366"},
                           {"from":"e0052","to":"e0157","color":"#ff6600"},
                           {"from":"e9999","to":"e0157","color":"#ff6600"} ],
          "drawings": [ {"id":1,"type":"path","d":"M10,10 L20,20","color":"#ff6600","width":12} ],
          "knobMarkers": [ {"id":2,"cx":200,"cy":120,"angle":-1.5707963,"color":"#ff6600","size":48},
                           {"id":3,"cx":869,"cy":40,"angle":0.0,"color":"#ff6600","size":20} ],
          "textAnnotations": [ {"id":4,"x":50,"y":50,"text":"hello","color":"#fff","size":12} ] })";
        auto r2 = importEditorJson (editorFile);
        CHECK (r2.ok && r2.doc.cables.size() == 2 && r2.unknownPoints == 1, "web-editor file: cables imported, unknown ids skipped");
        CHECK (r2.markersMatched == 2, "web-editor knob markers matched to controls");
        float temp = -1, fxm = -1;
        for (auto [i, val] : r2.paramValues) { if (i == P_CLK_TEMP) temp = val; if (i == P_FX_MODE) fxm = val; }
        CHECK (std::abs (temp - 0.5f) < 0.01f && fxm == 2.0f, "marker angles become knob/switch values");
        CHECK (r2.doc.drawings.size() == 1 && r2.doc.textAnnotations.size() == 1, "drawings and text preserved");
        const auto again = juce::JSON::parse (exportEditorJson (r2.doc, std::vector<float> (NumParams, 0.0f).data(), {}));
        CHECK (again["drawings"].size() == 1 && again["textAnnotations"][0]["text"].toString() == "hello", "annotations survive re-export");

        CHECK (! importEditorJson ("not json").ok, "garbage is rejected");
    }

    // ---------------- example patches in the repo ----------------
    {
        auto dir = juce::File (GP_SOURCE_DIR).getChildFile ("examples");
        int n = 0;
        for (auto& f : dir.findChildFiles (juce::File::findFiles, false, "*.json"))
        {
            auto r = importEditorJson (f.loadFileAsString());
            CHECK (r.ok && r.unknownPoints == 0 && ! r.doc.cables.empty(), ("example loads: " + f.getFileName()).toRawUTF8());
            ++n;
        }
        CHECK (n > 0, "examples folder has patches");
    }

    // ---------------- engine ----------------
    Engine e;
    e.prepare (48000.0, 256);
    float p[NumParams];

    {
        defaults (p); p[P_CLK_SRC] = CLK_INT; p[P_CLK_TEMP] = 0.82f;
        e.looper.loadDemoPattern();
        auto r = render (e, {}, p, 3.0);
        CHECK (r.finite, "demo render is finite");
        CHECK (r.rms[0] > 0.05 && r.peak[0] < 4.0, "unpatched machine plays the looper (clock -> LR -> voices -> out)");
        bool all = true; for (int v = 0; v < 4; ++v) if (r.rms[2 + v] < 0.005) all = false;
        std::printf ("      direct rms BD %.3f BASS %.3f SD %.3f HHT %.3f\n", r.rms[2], r.rms[3], r.rms[4], r.rms[5]);
        CHECK (all, "every voice reaches its own direct output");
        e.looper.clearAll();
    }
    {
        // Manual's basic techno recipe: 2 -> pulse 1 -> SD, 4 -> pulse 2 -> BD, 16 -> HHT
        e.reset();
        defaults (p); p[P_CLK_SRC] = CLK_INT; p[P_CLK_TEMP] = 0.82f;
        std::vector<Cable> c = { { CLK_D2, PULSE1_IN }, { PULSE1_OUT, SD_TRIG }, { CLK_D4, PULSE2_IN },
                                 { PULSE2_OUT, BD_TRIG }, { CLK_D16, HHT_TRIG }, { BD_ENV, JACK1 } };
        auto r = render (e, c, p, 3.0);
        CHECK (r.rms[2] > 0.01 && r.rms[4] > 0.005 && r.rms[5] > 0.005, "techno recipe triggers BD, SD and HHT");
        CHECK (r.rms[3] < 1e-4, "BASS stays silent when not triggered");
        CHECK (r.peak[8] > 1.0, "BD ENV patched to 1/4 jack 1 reaches its output");
    }
    {
        // Sidechain recipe: BD ENV -> INV -> VCA CV, NOISE -> VCA IN, VCA OUT -> MIX IN
        defaults (p); p[P_CLK_SRC] = CLK_INT; p[P_CLK_TEMP] = 0.82f;
        std::vector<Cable> c = { { BD_ENV, INV_IN }, { INV_OUT, VCA1_CV }, { NOISE, VCA1_IN }, { VCA1_OUT, MIXIN },
                                 { CLK_D4, BD_TRIG } };
        auto r = render (e, c, p, 2.0);
        CHECK (r.rms[0] > 0.05, "sidechained noise reaches the main mix via MIX IN");
    }
    {
        // Diode as a rectifier: an audio-rate LFO through the diode can't go negative
        defaults (p); p[P_LFO_RANGE] = LFO_HI; p[P_LFO_FREQ] = 0.3f;
        std::vector<Cable> c = { { LFO_TRI, INV_IN }, { INV_OUT, ATT1_IN }, { ATT1_OUT, DIODE_A }, { DIODE_K, JACK2 },
                                 { LFO_TRI, JACK3 } };
        p[P_ATT1] = 1.0f;
        auto r = render (e, c, p, 1.0);
        CHECK (r.minV[9] > -0.05 && r.peak[9] > 1.0, "diode output follows its anode minus the drop and never goes negative");
        CHECK (r.peak[10] > 1.9, "LFO triangle reaches 10 V on a jack");
    }
    {
        // Capacitor to ground low-passes; in series it passes only changes
        defaults (p); p[P_LFO_RANGE] = LFO_LOW; p[P_LFO_FREQ] = 1.0f; p[P_LFO_SHAPE] = 0.5f;
        std::vector<Cable> c = { { LFO_SQR, CAP10_A }, { CAP10_B, JACK4 } };
        auto r = render (e, c, p, 2.0);
        CHECK (r.peak[11] > 0.5 && r.minV[11] < -0.5, "series capacitor turns a square into decaying spikes (both polarities)");
    }
    {
        // Host sync: at 120 BPM output "4" toggles every 8th note
        defaults (p); p[P_CLK_SRC] = CLK_HOST;
        HostTime h; h.valid = true; h.playing = true; h.ppq = 0.0; h.bpm = 120.0;
        std::vector<Cable> c = { { CLK_D4, JACK5 } };
        int edges = 0; float last = 0;
        auto nl = Netlist::build (c);
        e.setNetlist (nl.get());
        std::vector<float> a (256), b (256), j5 (256);
        EngineOutputs o; o.mainL = a.data(); o.mainR = b.data(); o.jack[4] = j5.data();
        for (int blk = 0; blk < (int) (48000 * 2 / 256); ++blk)
        {
            e.process (256, p, nullptr, nullptr, nullptr, 0, h, o);
            h.ppq += 256 * 2.0 / 48000.0;
            for (float x : j5) { if (x > 1.0f && last <= 1.0f) ++edges; last = x; }
        }
        e.setNetlist (nullptr);
        CHECK (edges >= 3 && edges <= 5, "host sync: divider 4 gives one cycle per quarter note (4 in 2 s at 120 BPM)");
    }
    {
        // MIDI: note 36 on channel 10 triggers BD
        defaults (p);
        auto nl = Netlist::build ({});
        e.setNetlist (nl.get());
        std::vector<float> a (256), b (256), bd (256);
        EngineOutputs o; o.mainL = a.data(); o.mainR = b.data(); o.direct[0] = bd.data();
        MidiMsg on { 0, 0x99, 36, 120 }, off { 200, 0x89, 36, 0 };
        double sum = 0;
        e.process (256, p, nullptr, nullptr, &on, 1, {}, o);
        for (float x : bd) sum += std::abs (x);
        e.process (256, p, nullptr, nullptr, &off, 1, {}, o);
        e.setNetlist (nullptr);
        CHECK (sum > 1.0, "MIDI note triggers its learned voice");
    }
    {
        // Asymmetric clipper creates even harmonics (DC/asymmetry)
        double pos = 0, neg = 0;
        for (int i = 0; i < 1000; ++i)
        {
            const float x = 3.0f * std::sin (6.2831853f * i / 1000.0f);
            const float y = asymClip (x, 1.0f);
            if (y > 0) pos += y; else neg -= y;
        }
        CHECK (pos > neg * 1.3, "asymmetrical clipper squashes the negative half harder");
        defaults (p); p[P_DIST_MIX] = 1.0f; p[P_DIST_DRIVE] = 0.8f; p[P_CRUSH_MIX] = 1.0f; p[P_CRUSH_MOD_SRC] = CR_SHAOS_3BIT;
        p[P_DIST_PUSH] = 1.0f; p[P_CLK_SRC] = CLK_INT; p[P_CLK_TEMP] = 0.82f;
        e.looper.loadDemoPattern();
        auto r = render (e, {}, p, 2.0);
        CHECK (r.finite && r.rms[0] > 0.05 && r.peak[0] < 6.0, "distortion + push + crush send stays finite and bounded");
        e.looper.clearAll();
    }
    {
        // Every pin patched to every other pin class shouldn't blow up: random patches
        defaults (p); p[P_CLK_SRC] = CLK_INT;
        juce::Random rnd (1234);
        bool ok = true;
        for (int t = 0; t < 12; ++t)
        {
            std::vector<Cable> c;
            for (int k = 0; k < 25; ++k) c.push_back ({ rnd.nextInt (NumPins), rnd.nextInt (NumPins) });
            for (int i = 0; i < NumParams; ++i)
                if (paramDef (i).numChoices == 0) p[i] = rnd.nextFloat();
            auto r = render (e, c, p, 0.5);
            if (! r.finite || r.peak[0] > 50.0) ok = false;
        }
        CHECK (ok, "random patches and settings stay finite");
    }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
