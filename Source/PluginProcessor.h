#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PatchFormat.h"
#include "engine/Engine.h"

class GotaPulseProcessor : public juce::AudioProcessor
{
public:
    // Output buses (all stereo; mono sources are sent to both sides).
    enum OutBus { OB_MAIN = 0, OB_BD, OB_BASS, OB_SD, OB_HHT, OB_FX, OB_JACK12, OB_JACK34, OB_JACK56, NumOutBuses };

    GotaPulseProcessor();
    ~GotaPulseProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- patch (message thread) ----
    const gp::PatchDocument& getPatch() const { return patch; }
    void setPatch (const gp::PatchDocument& doc);
    void addCable (int a, int b, const juce::String& colour);
    void removeCable (int index);
    void removeCablesAt (int pin);
    void clearCables();
    void setPatchName (const juce::String& n) { patch.name = n; }
    void setPatchNotes (const juce::String& n) { patch.notes = n; }

    juce::String exportPatchJson();
    gp::ImportResult importPatchJson (const juce::String& json);

    std::vector<int> getLearn() const;
    void setLearn (const std::vector<int>& v);

    juce::AudioProcessorValueTreeState apvts;
    gp::Engine engine;
    std::function<void()> onPatchChanged; // UI hook

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static BusesProperties makeBuses();
    void publishNetlist();
    void readParams (float* dest) const;

    gp::PatchDocument patch;
    std::array<std::atomic<float>*, gp::NumParams> raw {};

    juce::SpinLock netLock;
    std::unique_ptr<gp::Netlist> pendingNet, activeNet, retiredNet;

    std::vector<gp::MidiMsg> midiScratch;
    juce::AudioBuffer<float> scratch;
    float paramScratch[gp::NumParams] {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GotaPulseProcessor)
};
