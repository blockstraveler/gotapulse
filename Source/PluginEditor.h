#pragma once
#include "PluginProcessor.h"
#include "gui/PanelComponent.h"

class GotaPulseEditor : public juce::AudioProcessorEditor
{
public:
    explicit GotaPulseEditor (GotaPulseProcessor&);
    ~GotaPulseEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void importPatch();
    void exportPatch();
    void showNotes();
    void showMenu();
    void refreshFromPatch();

    GotaPulseProcessor& proc;
    gp::PanelLookAndFeel lnf; // declared before every component that uses it
    gp::PanelComponent panel;
    juce::TextEditor nameBox;
    juce::TextButton importBtn { "IMPORT" }, exportBtn { "EXPORT" }, clearBtn { "CLEAR CABLES" },
                     notesBtn { "NOTES" }, menuBtn { "MENU" };
    juce::ComboBox colourBox;
    juce::TooltipWindow tooltips { this, 500 };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String status;
    static constexpr int kBar = 34;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GotaPulseEditor)
};
