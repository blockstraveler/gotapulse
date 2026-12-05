#include "PanelComponent.h"

namespace gp
{
static juce::Colour colourFromHex (const juce::String& s)
{
    auto h = s.trim().trimCharactersAtStart ("#");
    if (h.length() == 3) h = juce::String::charToString (h[0]) + h[0] + h[1] + h[1] + h[2] + h[2];
    return juce::Colour ((juce::uint32) (0xff000000u | (juce::uint32) h.getHexValue32()));
}

// The UI is monochrome: cable/annotation colours are kept in the patch (for
// the web editor) but drawn as grey levels, bright enough to read on black.
static juce::Colour mono (juce::Colour c)
{
    const float lum = 0.2126f * c.getFloatRed() + 0.7152f * c.getFloatGreen() + 0.0722f * c.getFloatBlue();
    return juce::Colour::greyLevel (0.35f + 0.65f * lum).withAlpha (c.getFloatAlpha());
}

static juce::String shortLabel (int pin)
{
    switch (pin)
    {
        case MJ1_JACK: case MJ2_JACK: case MJ3_JACK: case MJ4_JACK: case MJ5_JACK: case MJ6_JACK: case MJ7_JACK: case MJ8_JACK:
        case MJ1_PIN: case MJ2_PIN: case MJ3_PIN: case MJ4_PIN: case MJ5_PIN: case MJ6_PIN: case MJ7_PIN: case MJ8_PIN:
        case MIDICV1: case MIDICV2: case MIDICV3: case MIDICV4:
        case ATT1_IN: case ATT1_OUT: case ATT2_IN: case ATT2_OUT: case ATT3_IN: case ATT3_OUT: case ATT4_IN: case ATT4_OUT:
        case TOUCH1: case TOUCH2:
            return {};
        case JACK1: return "1"; case JACK2: return "2"; case JACK3: return "3";
        case JACK4: return "4"; case JACK5: return "5"; case JACK6: return "6";
        case DIODE_A: return "D+"; case DIODE_K: return "D-";
        case CAP01_A: case CAP01_B: return "0.1u";
        case CAP10_A: case CAP10_B: return "10u";
        case PULSE1_IN: case PULSE2_IN: return "PLS IN";
        case PULSE1_OUT: case PULSE2_OUT: return "PLS OUT";
        case SH_1BIT_DIR: return "1BIT"; case SH_2BIT_DIR: return "2BIT";
        case SH_1BIT_SH: return "1B S/H"; case SH_3BIT_SH: return "3B S/H";
        case FX_MAD: return "MAD!";
        case FX_DLY_IN: case FX_DLY_OUT: return "DLY";
        case FX_REV_IN: case FX_REV_OUT: return "REV";
        case LFO_SQR: return "SQR"; case LFO_TRI: return "TRI";
        default: break;
    }
    juce::String l (pinInfo (pin).label);
    if (l.contains ("MOD")) return "MOD";
    if (l.startsWith ("VCA") || l.startsWith ("INV") || l.startsWith ("C.INV") || l.startsWith ("SWITCH"))
    {
        const auto mod = l.startsWith ("SWITCH") ? juce::String ("SW") : l.upToFirstOccurrenceOf (" ", false, false);
        return mod + " " + l.fromLastOccurrenceOf (" ", false, false);
    }
    return l;
}

// ============================================================================
CableLayer::CableLayer (GotaPulseProcessor& p) : proc (p)
{
    setRepaintsOnMouseActivity (false);
    rebuild();
}

juce::Path CableLayer::cablePath (juce::Point<float> a, juce::Point<float> b) const
{
    const float dist = a.getDistanceFrom (b);
    const auto mid = (a + b) * 0.5f;
    const juce::Point<float> ctrl (mid.x, mid.y + 12.0f + dist * 0.22f);
    juce::Path p;
    p.startNewSubPath (a);
    p.quadraticTo (ctrl, b);
    return p;
}

void CableLayer::rebuild()
{
    paths.clear();
    for (auto& c : proc.getPatch().cables)
    {
        const auto& A = pinInfo (c.a); const auto& B = pinInfo (c.b);
        paths.push_back (cablePath ({ A.x, A.y }, { B.x, B.y }));
    }
    repaint();
}

int CableLayer::pinAt (juce::Point<float> p) const
{
    int best = -1; float bestD = 7.5f;
    for (int i = 0; i < NumPins; ++i)
    {
        const float d = p.getDistanceFrom ({ pinInfo (i).x, pinInfo (i).y });
        if (d < bestD) { bestD = d; best = i; }
    }
    return best;
}

int CableLayer::cableAt (juce::Point<float> p) const
{
    for (int i = (int) paths.size() - 1; i >= 0; --i)
    {
        juce::Point<float> n;
        paths[(size_t) i].getNearestPoint (p, n);
        if (n.getDistanceFrom (p) < 4.0f) return i;
    }
    return -1;
}

bool CableLayer::hitTest (int x, int y)
{
    if (dragFrom >= 0 || pendingFrom >= 0) return true;
    const juce::Point<float> p ((float) x, (float) y);
    return pinAt (p) >= 0 || cableAt (p) >= 0;
}

juce::String CableLayer::nextColour()
{
    if (! autoColour) return currentColour;
    static const int order[] = { 1, 4, 2, 3, 0, 6, 8, 9, 10, 14, 16, 11 };
    return kCableColours[order[(colourCycle++) % 12]];
}

void CableLayer::mouseMove (const juce::MouseEvent& e)
{
    const int p = pinAt (e.position);
    if (p != hoverPin) { hoverPin = p; repaint(); }
    if (p >= 0)
    {
        const auto& info = pinInfo (p);
        setTooltip (juce::String (info.group) + " " + info.label + "  [" + info.editorId + "]  "
                    + juce::String (proc.engine.ui.pinV[p].load(), 2) + " V");
    }
    else if (cableAt (e.position) >= 0) setTooltip ("Cable: click to remove (right-click for options)");
    else setTooltip ({});
    if (pendingFrom >= 0) { dragPos = e.position; repaint(); }
}

void CableLayer::mouseExit (const juce::MouseEvent&) { hoverPin = -1; repaint(); }

void CableLayer::mouseDown (const juce::MouseEvent& e)
{
    const int p = pinAt (e.position);
    if (e.mods.isPopupMenu())
    {
        if (p >= 0)
        {
            juce::PopupMenu m;
            m.addSectionHeader (juce::String (pinInfo (p).group) + " " + pinInfo (p).label);
            m.addItem (1, "Disconnect all cables here");
            m.showMenuAsync ({}, [this, p] (int r) { if (r == 1) proc.removeCablesAt (p); });
        }
        else if (const int c = cableAt (e.position); c >= 0)
        {
            juce::PopupMenu m, colours;
            m.addItem (1, "Remove cable");
            for (int i = 0; i < 18; ++i) colours.addColouredItem (100 + i, kCableColours[i], mono (colourFromHex (kCableColours[i])));
            m.addSubMenu ("Colour", colours);
            m.showMenuAsync ({}, [this, c] (int r)
            {
                if (r == 1) proc.removeCable (c);
                else if (r >= 100)
                {
                    auto doc = proc.getPatch();
                    if (c < (int) doc.cables.size()) { doc.cables[(size_t) c].colour = kCableColours[r - 100]; proc.setPatch (doc); }
                }
            });
        }
        pendingFrom = -1;
        return;
    }

    if (p >= 0)
    {
        if (pendingFrom >= 0 && pendingFrom != p)
        {
            proc.addCable (pendingFrom, p, nextColour());
            pendingFrom = -1;
            repaint();
            return;
        }
        dragFrom = p; dragPos = e.position; dragged = false;
        return;
    }
    if (pendingFrom >= 0) { pendingFrom = -1; repaint(); return; }
    if (const int c = cableAt (e.position); c >= 0) proc.removeCable (c);
}

void CableLayer::mouseDrag (const juce::MouseEvent& e)
{
    if (dragFrom < 0) return;
    dragPos = e.position;
    if (e.getDistanceFromDragStart() > 4) dragged = true;
    hoverPin = pinAt (e.position);
    repaint();
}

void CableLayer::mouseUp (const juce::MouseEvent& e)
{
    if (dragFrom < 0) return;
    const int target = pinAt (e.position);
    if (dragged && target >= 0 && target != dragFrom)
        proc.addCable (dragFrom, target, nextColour());
    else if (! dragged)
        pendingFrom = (pendingFrom == dragFrom) ? -1 : dragFrom; // click-click patching like the web editor
    dragFrom = -1;
    repaint();
}

void CableLayer::tick()
{
    if (hoverPin >= 0 || pendingFrom >= 0) repaint();
}

void CableLayer::paintAnnotations (juce::Graphics& g)
{
    const auto& doc = proc.getPatch();
    if (auto* arr = doc.drawings.getArray())
    {
        for (const auto& d : *arr)
        {
            const auto colour = mono (colourFromHex (d.getProperty ("color", "#ffffff").toString())).withAlpha (0.6f);
            const float w = (float) (double) d.getProperty ("width", 4.0);
            g.setColour (colour);
            if (d.getProperty ("type", "").toString() == "path")
            {
                juce::Path p;
                auto toks = juce::StringArray::fromTokens (d.getProperty ("d", "").toString().replaceCharacters ("ML,", "   "), " ", "");
                toks.removeEmptyStrings();
                for (int i = 0; i + 1 < toks.size(); i += 2)
                {
                    const juce::Point<float> pt (toks[i].getFloatValue(), toks[i + 1].getFloatValue());
                    if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
                }
                g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            else if (d.getProperty ("type", "").toString() == "arrow")
            {
                juce::Line<float> l ((float) (double) d.getProperty ("x1", 0.0), (float) (double) d.getProperty ("y1", 0.0),
                                     (float) (double) d.getProperty ("x2", 0.0), (float) (double) d.getProperty ("y2", 0.0));
                g.drawArrow (l, juce::jmax (1.5f, w * 0.5f), w * 2.0f + 4.0f, w * 2.0f + 4.0f);
            }
        }
    }
    if (auto* arr = doc.textAnnotations.getArray())
    {
        for (const auto& t : *arr)
        {
            const auto text = t.getProperty ("text", "").toString();
            const float size = juce::jlimit (8.0f, 40.0f, (float) (double) t.getProperty ("size", 12.0));
            const juce::Font f { juce::FontOptions (size) };
            const float x = (float) (double) t.getProperty ("x", 0.0), y = (float) (double) t.getProperty ("y", 0.0);
            const float w = juce::GlyphArrangement::getStringWidth (f, text) + 12.0f;
            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.fillRoundedRectangle (x, y, w, size + 4.0f, 3.0f);
            g.setColour (mono (colourFromHex (t.getProperty ("color", "#ffffff").toString())));
            g.setFont (f);
            g.drawText (text, juce::Rectangle<float> (x + 6.0f, y + 2.0f, w, size), juce::Justification::centredLeft);
        }
    }
}

void CableLayer::paint (juce::Graphics& g)
{
    if (showAnnotations) paintAnnotations (g);

    // pins
    for (int i = 0; i < NumPins; ++i)
    {
        const auto& info = pinInfo (i);
        const bool jack = i >= MJ1_JACK && i <= MJ8_JACK;
        const float r = jack ? 7.0f : 4.6f;
        g.setColour (juce::Colour (jack ? 0xffc8c8c8 : 0xffa8a8a8));
        g.fillEllipse (info.x - r, info.y - r, 2 * r, 2 * r);
        g.setColour (juce::Colour (0xff222222));
        g.fillEllipse (info.x - r * 0.45f, info.y - r * 0.45f, r * 0.9f, r * 0.9f);
        if (i == hoverPin || i == dragFrom || i == pendingFrom)
        {
            g.setColour (juce::Colours::white);
            g.drawEllipse (info.x - r - 2, info.y - r - 2, 2 * r + 4, 2 * r + 4, 2.0f);
        }
    }

    // cables
    const auto& cables = proc.getPatch().cables;
    for (size_t i = 0; i < cables.size() && i < paths.size(); ++i)
    {
        const auto col = mono (colourFromHex (cables[i].colour));
        g.setColour (juce::Colours::black.withAlpha (0.5f * cableAlpha));
        g.strokePath (paths[i], juce::PathStrokeType (4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (col.withAlpha (cableAlpha));
        g.strokePath (paths[i], juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        for (int end : { cables[i].a, cables[i].b }) // alligator clip
        {
            const auto& pi = pinInfo (end);
            g.setColour (col);
            g.fillEllipse (pi.x - 3.5f, pi.y - 3.5f, 7.0f, 7.0f);
        }
    }

    // cable being patched
    const int from = dragFrom >= 0 ? dragFrom : pendingFrom;
    if (from >= 0)
    {
        const auto& A = pinInfo (from);
        g.setColour (mono (colourFromHex (autoColour ? juce::String ("#ffffff") : currentColour)).withAlpha (0.7f));
        juce::Path p = cablePath ({ A.x, A.y }, dragPos);
        g.strokePath (p, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    if (hoverPin >= 0)
    {
        const auto& info = pinInfo (hoverPin);
        const juce::String txt = juce::String (info.group) + " " + info.label + "  " + juce::String (proc.engine.ui.pinV[hoverPin].load(), 2) + " V";
        const juce::Font f { juce::FontOptions (10.0f, juce::Font::bold) };
        const float w = juce::GlyphArrangement::getStringWidth (f, txt) + 10.0f;
        float x = juce::jlimit (2.0f, (float) getWidth() - w - 2.0f, info.x + 10.0f);
        g.setColour (juce::Colour (0xee111111));
        g.fillRoundedRectangle (x, info.y - 20.0f, w, 15.0f, 3.0f);
        g.setColour (juce::Colours::white);
        g.setFont (f);
        g.drawText (txt, juce::Rectangle<float> (x, info.y - 20.0f, w, 15.0f), juce::Justification::centred);
    }
}

// ============================================================================
PanelComponent::PanelComponent (GotaPulseProcessor& p) : proc (p), cableLayer (p)
{
    setLookAndFeel (&lnf);
    setSize ((int) kPanelW, (int) (kPanelH + kExtH));

    auto addControl = [this] (const ControlPos& c)
    {
        const auto& d = paramDef (c.param);
        if (c.type == CtlType::Knob)
        {
            auto k = std::make_unique<Knob> (proc.apvts, d.id);
            k->setBounds (juce::roundToInt (c.x - c.r), juce::roundToInt (c.y - c.r), juce::roundToInt (2 * c.r), juce::roundToInt (2 * c.r));
            addAndMakeVisible (*k);
            owned.push_back (std::move (k));
        }
        else
        {
            auto caps = juce::StringArray::fromTokens (c.posLabels ? c.posLabels : d.choices, "|", "");
            const float w = caps.size() > 3 ? 72.0f : 42.0f;
            auto s = std::make_unique<ToggleSwitch> (*proc.apvts.getParameter (d.id), caps, true);
            s->setBounds (juce::roundToInt (c.x - w * 0.5f), juce::roundToInt (c.y - 7.0f), juce::roundToInt (w), 26);
            addAndMakeVisible (*s);
            owned.push_back (std::move (s));
        }
    };
    for (auto& c : panelControls()) addControl (c);
    for (auto& c : extendedControls()) addControl (c);
    for (auto& b : panelButtons()) addButton (b);

    auto& ui = proc.engine.ui;
    for (auto& l : panelLeds())
    {
        const juce::String id (l.id);
        std::function<float()> level;
        if (id == "clock") level = [&ui] { return ui.clockLed.load(); };
        else if (id.startsWith ("bank")) { const int k = id.getLastCharacters (1).getIntValue(); level = [&ui, k] { return ui.bankLed.load() == k ? 1.0f : 0.0f; }; }
        else if (id.startsWith ("gate")) { const int k = id.getLastCharacters (1).getIntValue(); level = [&ui, k] { return ui.gateLed[k].load(); }; }
        else if (id == "pwr") level = [] { return 1.0f; };
        else if (id == "midi") level = [&ui] { return ui.midiLed.load() > 0 ? 1.0f : 0.0f; };
        else if (id == "clip") level = [&ui] { return ui.clip.load() ? 1.0f : 0.0f; };
        else if (id == "lfo") level = [&ui] { return ui.lfoLed.load(); };
        else if (id == "shaos") level = [&ui] { return ui.shaosLed.load(); };
        auto led = std::make_unique<Led> (juce::Colour (l.colour), level);
        if (id == "midi")
            led->colourFn = [&ui] { return ui.midiLed.load() == 1 ? juce::Colour (0xff7a7a7a) : juce::Colours::white; }; // unassigned = grey, assigned = white
        led->setBounds (juce::roundToInt (l.x - 5), juce::roundToInt (l.y - 5), 10, 10);
        addAndMakeVisible (*led);
        leds.push_back (led.get());
        owned.push_back (std::move (led));
    }

    for (int t = 0; t < 2; ++t)
    {
        auto tp = std::make_unique<TouchPads> (*proc.apvts.getParameter (paramDef (t == 0 ? P_TOUCH1 : P_TOUCH2).id));
        tp->setBounds (t == 0 ? 763 : 836, 588, 66, 36);
        addAndMakeVisible (*tp);
        owned.push_back (std::move (tp));
    }

    addAndMakeVisible (cableLayer);
    cableLayer.setBounds (getLocalBounds());
    startTimerHz (30);
}

PanelComponent::~PanelComponent()
{
    sensors.clear();
    releaseLatches();
    setLookAndFeel (nullptr);
}

void PanelComponent::releaseLatches()
{
    auto& ui = proc.engine.ui;
    for (int i = 0; i < 4; ++i) { ui.add[i] = false; ui.del[i] = false; }
    ui.L = false; ui.M = false; ui.bank = false;
    for (auto* s : sensors) s->setLatched (false);
}

void PanelComponent::armLearn (int target, const juce::MouseEvent& e)
{
    auto& ui = proc.engine.ui;
    if (e.mods.isPopupMenu())
    {
        juce::PopupMenu m;
        m.addItem (1, "Learn (then play a key or move a controller)");
        m.addItem (2, "Forget this assignment");
        m.addSeparator();
        m.addItem (3, "Clear ALL MIDI assignments");
        m.addItem (4, "Restore default assignments");
        m.addItem (5, "MIDI panic (stop all MIDI triggers)");
        m.showMenuAsync ({}, [this, target] (int r)
        {
            auto& u = proc.engine.ui;
            if (r == 1) u.learnArm = target;
            else if (r == 2) u.learn[target] = 0;
            else if (r == 3) u.clearLearn = true;
            else if (r == 4) proc.engine.setDefaultLearn();
            else if (r == 5) u.panic = true;
        });
        return;
    }
    const int armed = ui.learnArm.load();
    // pressing SHAPE and WARP LRN together = panic (as on the hardware)
    if ((armed == L_SHAPE && target == L_WARP) || (armed == L_WARP && target == L_SHAPE)) { ui.panic = true; ui.learnArm = -1; return; }
    ui.learnArm = armed == target ? -1 : target;
}

void PanelComponent::addButton (const ButtonPos& b)
{
    const juce::String id (b.id);
    const bool plate = id.startsWith ("add") || id.startsWith ("del") || id == "bank" || id == "L" || id == "M";
    auto btn = std::make_unique<SensorButton> (plate ? SensorButton::Plate : SensorButton::SmallBlack, b.label);
    btn->setBounds (juce::roundToInt (b.x - b.r), juce::roundToInt (b.y - b.r), juce::roundToInt (2 * b.r), juce::roundToInt (2 * b.r));
    auto& ui = proc.engine.ui;
    static const char* voices[4] = { "bd", "bass", "sd", "hht" };

    if (id == "rst")
    {
        btn->onChange = [&ui] (bool on) { ui.rst = on; };
        btn->setTooltip ("RST: reset clock dividers and looper");
    }
    else if (id.startsWith ("lrn_"))
    {
        int target = -1;
        const auto key = id.fromFirstOccurrenceOf ("_", false, false);
        if (key == "shape") target = L_SHAPE; else if (key == "warp") target = L_WARP;
        else if (key.startsWith ("cv")) target = L_CV1 + key.getLastCharacters (1).getIntValue() - 1;
        else for (int v = 0; v < 4; ++v) if (key == voices[v]) target = v;
        btn->onClick = [this, target] (const juce::MouseEvent& e) { armLearn (target, e); };
        btn->highlight = [this, target] { return proc.engine.ui.learnArm.load() == target ? ((blink / 8) % 2 ? 1.0f : 0.3f) : 0.0f; };
        btn->setTooltip ("LRN: click, then play a key or move a controller. Right-click for options.");
    }
    else if (id.startsWith ("add") || id.startsWith ("del"))
    {
        const bool add = id.startsWith ("add");
        int v = 0;
        for (int k = 0; k < 4; ++k) if (id.endsWith (voices[k])) v = k;
        btn->onChange = [&ui, add, v] (bool on) { if (add) ui.add[v] = on; else ui.del[v] = on; };
        btn->setTooltip (juce::String (add ? "ADD" : "DEL") + " sensor. Shift-click or right-click to latch (for combinations).");
        sensors.push_back (btn.get());
    }
    else
    {
        if (id == "bank") btn->onChange = [&ui] (bool on) { ui.bank = on; };
        if (id == "L") btn->onChange = [&ui] (bool on) { ui.L = on; };
        if (id == "M") btn->onChange = [&ui] (bool on) { ui.M = on; };
        btn->setTooltip (id == "bank" ? "BANK. Shift-click to latch, then touch ADD/DEL to switch banks."
                                      : id + " velocity sensor. Shift-click to latch.");
        sensors.push_back (btn.get());
    }
    addAndMakeVisible (*btn);
    owned.push_back (std::move (btn));
}

void PanelComponent::timerCallback()
{
    ++blink;
    for (auto* l : leds) l->refresh();
    for (auto& c : owned)
        if (auto* s = dynamic_cast<SensorButton*> (c.get()); s != nullptr && s->highlight) s->repaint();
    cableLayer.tick();
}

void PanelComponent::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff0b0b0b));
    g.setColour (juce::Colour (0xff141414));
    g.fillRoundedRectangle (1, 1, kPanelW - 2, kPanelH - 2, 8.0f);

    const auto white = juce::Colour (0xffeeeeee);
    for (const auto& s : panelSections())
    {
        g.setColour (juce::Colour (0xff050505));
        g.fillRoundedRectangle (s.x, s.y, s.w, s.h, 7.0f);
        g.setColour (white);
        g.drawRoundedRectangle (s.x, s.y, s.w, s.h, 7.0f, 1.4f);
        if (s.title != nullptr)
        {
            const juce::Font f { juce::FontOptions (9.5f, juce::Font::bold) };
            const float w = juce::GlyphArrangement::getStringWidth (f, s.title) + 14.0f;
            juce::Rectangle<float> pill (s.x + (s.w - w) * 0.5f, s.y + s.h - 7.0f, w, 12.0f);
            g.setColour (white);
            g.fillRoundedRectangle (pill, 6.0f);
            g.setColour (juce::Colours::black);
            g.setFont (f);
            g.drawText (s.title, pill, juce::Justification::centred);
        }
    }

    // knob captions
    g.setFont (juce::FontOptions (8.5f, juce::Font::bold));
    g.setColour (white);
    for (const auto& c : panelControls())
        if (c.type == CtlType::Knob && c.label[0] != 0)
            g.drawText (c.label, juce::Rectangle<float> (c.x - 30, c.y + c.r + 1, 60, 10), juce::Justification::centred);

    // pin captions (under each pin)
    g.setFont (juce::FontOptions (7.0f, juce::Font::bold));
    for (int i = 0; i < NumPins; ++i)
    {
        const auto txt = shortLabel (i);
        if (txt.isEmpty()) continue;
        const auto& info = pinInfo (i);
        g.drawText (txt, juce::Rectangle<float> (info.x - 22, info.y + 5, 44, 9), juce::Justification::centred);
    }

    // a few hand-placed captions and symbols
    auto text = [&g] (const juce::String& s, float x, float y, float size = 7.5f)
    {
        g.setFont (juce::FontOptions (size, juce::Font::bold));
        g.drawText (s, juce::Rectangle<float> (x - 30, y - 5, 60, 10), juce::Justification::centred);
    };
    for (int i = 0; i < 8; ++i)
    {
        const float y = pinInfo (MJ1_JACK + i).y;
        g.drawArrow ({ 31.0f, y, 52.0f, y }, 1.0f, 5.0f, 5.0f);
    }
    text ("KTR", 21, 226); for (int i = 0; i < 4; ++i) text (juce::String (i + 1), 38, pinInfo (MIDICV1 + i).y);
    for (int i = 0; i < 4; ++i)
    {
        const float ox = (i % 2 == 0) ? 0.0f : 79.0f, oy = (i < 2) ? 376.0f : 470.0f;
        g.drawArrow ({ 52.0f + ox, oy, 30.0f + ox, oy }, 1.0f, 5.0f, 5.0f);
        text ("ATT " + juce::String (i % 2 == 0 ? (i < 2 ? 1 : 2) : (i < 2 ? 3 : 4)), 41 + ox, oy - 10, 6.5f);
    }
    text ("STOP", 98, 560, 6.5f); text ("PLAY", 143, 560, 6.5f);
    text ("PWR", 700, 15); text ("MIDI", 683, 73, 6.5f);
    text ("CLIP", 850, 17); text ("LRN", 349, 72, 6.5f); text ("LRN", 418, 72, 6.5f);
    for (int v = 0; v < 4; ++v)
    {
        const float x = (float) (233 + v * 150 - (v > 1 ? 1 : 0));
        text ("LRN", x, 531, 6.5f);
    }

    // extended strip
    const float ey = kPanelH + 4.0f;
    g.setColour (juce::Colour (0xff050505));
    g.fillRoundedRectangle (4, ey, kPanelW - 8, kExtH - 8, 7.0f);
    g.setColour (white);
    g.drawRoundedRectangle (4, ey, kPanelW - 8, kExtH - 8, 7.0f, 1.4f);
    g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
    g.drawText ("PARALLEL ASYM DISTORTION", juce::Rectangle<float> (14, ey + 4, 270, 12), juce::Justification::centred);
    g.drawText ("CLOCK-STARVED CRUSH SEND", juce::Rectangle<float> (320, ey + 4, 360, 12), juce::Justification::centred);
    g.drawText ("COMPONENTS / OUTPUTS", juce::Rectangle<float> (715, ey + 4, 180, 12), juce::Justification::centred);
    g.setColour (white);
    g.setFont (juce::FontOptions (8.0f, juce::Font::bold));
    for (const auto& c : extendedControls())
    {
        const float yy = c.type == CtlType::Knob ? c.y + c.r + 1.0f : c.y - 18.0f;
        g.drawText (c.label, juce::Rectangle<float> (c.x - 40, yy, 80, 10), juce::Justification::centred);
    }
}
} // namespace gp
