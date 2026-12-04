#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace gp
{
// Hardware-style rotary knob (300 degree sweep, matches editor knob markers).
class PanelLookAndFeel : public juce::LookAndFeel_V4
{
public:
    PanelLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
};

class Knob : public juce::Slider
{
public:
    Knob (juce::AudioProcessorValueTreeState& s, const juce::String& paramId);
private:
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

// N-position toggle switch bound to a choice parameter.
class ToggleSwitch : public juce::Component, public juce::SettableTooltipClient
{
public:
    ToggleSwitch (juce::RangedAudioParameter& p, juce::StringArray captions, bool showCaptions);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    int numPositions() const { return captions.size(); }
private:
    juce::RangedAudioParameter& param;
    juce::StringArray captions;
    bool showCaptions;
    int index = 0;
    juce::ParameterAttachment attachment;
};

// Capacitive-sensor style button. Plain click = momentary, Shift/right click = latch.
class SensorButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum Style { Plate, SmallBlack };
    SensorButton (Style s, juce::String label);
    std::function<void (bool)> onChange;
    std::function<void (const juce::MouseEvent&)> onClick; // for non-momentary use (LRN)
    std::function<float()> highlight;                      // 0..1 glow (e.g. armed learn)
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool isLatched() const { return latched; }
    void setLatched (bool l);
private:
    Style style;
    juce::String label;
    bool pressed = false, latched = false;
};

class Led : public juce::Component
{
public:
    Led (juce::Colour c, std::function<float()> level) : colour (c), getLevel (std::move (level)) {}
    void paint (juce::Graphics&) override;
    void refresh();
    std::function<juce::Colour()> colourFn;
private:
    juce::Colour colour;
    std::function<float()> getLevel;
    float shown = -1.0f;
};

// Two touch plates: press and drag vertically for "pressure" (writes a parameter).
class TouchPads : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit TouchPads (juce::RangedAudioParameter& p);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    void setFrom (const juce::MouseEvent&);
    juce::RangedAudioParameter& param;
    bool down = false;
};
} // namespace gp
