#pragma once
#include "Controls.h"
#include "../PanelLayout.h"
#include "../PluginProcessor.h"

namespace gp
{
class CableLayer : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit CableLayer (GotaPulseProcessor& p);
    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void rebuild();
    void tick();

    juce::String currentColour { "#ff6600" };
    bool autoColour = true;
    bool showAnnotations = true;
    float cableAlpha = 0.85f;

private:
    int pinAt (juce::Point<float> p) const;
    int cableAt (juce::Point<float> p) const;
    juce::Path cablePath (juce::Point<float> a, juce::Point<float> b) const;
    juce::String nextColour();
    void paintAnnotations (juce::Graphics&);

    GotaPulseProcessor& proc;
    std::vector<juce::Path> paths;
    int hoverPin = -1, dragFrom = -1, pendingFrom = -1;
    juce::Point<float> dragPos;
    bool dragged = false;
    int colourCycle = 1;
};

class PanelComponent : public juce::Component, private juce::Timer
{
public:
    explicit PanelComponent (GotaPulseProcessor& p);
    ~PanelComponent() override;
    void paint (juce::Graphics&) override;
    void resized() override {}
    CableLayer& cables() { return cableLayer; }
    void releaseLatches();

private:
    void timerCallback() override;
    void addButton (const ButtonPos& b);
    void armLearn (int target, const juce::MouseEvent& e);

    GotaPulseProcessor& proc;
    PanelLookAndFeel lnf;
    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<Led*> leds;
    std::vector<SensorButton*> sensors;
    CableLayer cableLayer;
    int blink = 0;
};
} // namespace gp
