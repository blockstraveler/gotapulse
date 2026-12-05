#include "PluginEditor.h"

using namespace gp;

GotaPulseEditor::GotaPulseEditor (GotaPulseProcessor& p)
    : AudioProcessorEditor (&p), proc (p), panel (p)
{
    setLookAndFeel (&lnf);
    juce::LookAndFeel::setDefaultLookAndFeel (&lnf); // popup menus, file choosers, alerts
    addAndMakeVisible (panel);

    nameBox.setText (proc.getPatch().name, false);
    nameBox.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    nameBox.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff1a1a1a));
    nameBox.setColour (juce::TextEditor::outlineColourId, juce::Colour (0xff333333));
    nameBox.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::white);
    nameBox.onTextChange = [this] { proc.setPatchName (nameBox.getText()); };
    addAndMakeVisible (nameBox);

    for (auto* b : { &importBtn, &exportBtn, &clearBtn, &notesBtn, &menuBtn })
    {
        b->setColour (juce::TextButton::buttonColourId, juce::Colour (0xff1a1a1a));
        b->setColour (juce::TextButton::textColourOffId, juce::Colour (0xffe0e0e0));
        addAndMakeVisible (*b);
    }
    exportBtn.setColour (juce::TextButton::buttonColourId, juce::Colours::white);
    exportBtn.setColour (juce::TextButton::textColourOffId, juce::Colours::black);
    importBtn.setTooltip ("Load a patch .json from the online PULSAR-23 patch editor (or one exported here)");
    exportBtn.setTooltip ("Save the patch as .json for the online PULSAR-23 patch editor");
    importBtn.onClick = [this] { importPatch(); };
    exportBtn.onClick = [this] { exportPatch(); };
    clearBtn.onClick = [this] { proc.clearCables(); };
    notesBtn.onClick = [this] { showNotes(); };
    menuBtn.onClick = [this] { showMenu(); };

    colourBox.addItem ("Auto colours", 1);
    for (int i = 0; i < 18; ++i) colourBox.addItem (kCableColours[i], i + 2);
    colourBox.setSelectedId (1, juce::dontSendNotification);
    colourBox.onChange = [this]
    {
        const int id = colourBox.getSelectedId();
        panel.cables().autoColour = id == 1;
        if (id > 1) panel.cables().currentColour = kCableColours[id - 2];
    };
    colourBox.setTooltip ("Cable colour");
    addAndMakeVisible (colourBox);

    proc.onPatchChanged = [this] { refreshFromPatch(); };

    const float aspect = kPanelW / (kPanelH + kExtH);
    setResizable (true, true);
    if (auto* c = getConstrainer())
    {
        c->setFixedAspectRatio (0.0);
        juce::ignoreUnused (aspect);
    }
    setResizeLimits (700, 600, 2400, 2100);
    setSize (juce::roundToInt (kPanelW * 1.2f), juce::roundToInt ((kPanelH + kExtH) * 1.2f) + kBar);
}

GotaPulseEditor::~GotaPulseEditor()
{
    proc.onPatchChanged = nullptr;
    if (&juce::LookAndFeel::getDefaultLookAndFeel() == &lnf)
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void GotaPulseEditor::refreshFromPatch()
{
    panel.cables().rebuild();
    if (! nameBox.hasKeyboardFocus (true)) nameBox.setText (proc.getPatch().name, false);
}

void GotaPulseEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff0a0a0a));
    g.setColour (juce::Colour (0xff111111));
    g.fillRect (0, 0, getWidth(), kBar);
    g.setColour (juce::Colour (0xff333333));
    g.drawHorizontalLine (kBar - 1, 0.0f, (float) getWidth());
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawText ("GOTAPULSE", 10, 0, 110, kBar, juce::Justification::centredLeft);
    g.setColour (juce::Colour (0xff888888));
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (status, getWidth() - 330, 0, 320, kBar, juce::Justification::centredRight);
}

void GotaPulseEditor::resized()
{
    auto bar = getLocalBounds().removeFromTop (kBar).reduced (6, 5);
    bar.removeFromLeft (110);
    nameBox.setBounds (bar.removeFromLeft (200));
    bar.removeFromLeft (8);
    for (auto* b : { &importBtn, &exportBtn, &clearBtn, &notesBtn, &menuBtn })
    {
        b->setBounds (bar.removeFromLeft (b == &clearBtn ? 100 : 66));
        bar.removeFromLeft (4);
    }
    colourBox.setBounds (bar.removeFromLeft (120));

    auto area = getLocalBounds().withTrimmedTop (kBar);
    const float s = juce::jmin ((float) area.getWidth() / kPanelW, (float) area.getHeight() / (kPanelH + kExtH));
    const float ox = (float) area.getX() + ((float) area.getWidth() - kPanelW * s) * 0.5f;
    panel.setTransform (juce::AffineTransform::scale (s).translated (ox, (float) area.getY()));
}

void GotaPulseEditor::importPatch()
{
    chooser = std::make_unique<juce::FileChooser> ("Import PULSAR-23 patch", juce::File(), "*.json");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (! f.existsAsFile()) return;
        const auto r = proc.importPatchJson (f.loadFileAsString());
        if (! r.ok)
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Import failed", r.error);
            return;
        }
        status = juce::String ((int) r.doc.cables.size()) + " cables";
        if (r.exactParams) status << ", exact settings";
        else if (r.markersMatched > 0) status << ", " << r.markersMatched << " knob markers";
        if (r.unknownPoints > 0) status << ", " << r.unknownPoints << " unknown points skipped";
        refreshFromPatch();
        repaint();
    });
}

void GotaPulseEditor::exportPatch()
{
    auto name = proc.getPatch().name.isEmpty() ? juce::String ("Untitled") : proc.getPatch().name;
    auto safe = name.replaceCharacters (" /\\:*?\"<>|", "__________");
    chooser = std::make_unique<juce::FileChooser> ("Export patch for the online editor",
                                                   juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (safe + ".json"), "*.json");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& fc)
    {
        auto f = fc.getResult();
        if (f == juce::File()) return;
        if (! f.hasFileExtension ("json")) f = f.withFileExtension ("json");
        if (f.replaceWithText (proc.exportPatchJson()))
            status = "Exported " + f.getFileName();
        else
            status = "Could not write " + f.getFileName();
        repaint();
    });
}

void GotaPulseEditor::showNotes()
{
    auto* ed = new juce::TextEditor();
    ed->setMultiLine (true);
    ed->setReturnKeyStartsNewLine (true);
    ed->setText (proc.getPatch().notes, false);
    ed->setSize (360, 220);
    ed->onTextChange = [this, ed] { proc.setPatchNotes (ed->getText()); };
    juce::CallOutBox::launchAsynchronously (std::unique_ptr<juce::Component> (ed), notesBtn.getScreenBounds(), nullptr);
}

void GotaPulseEditor::showMenu()
{
    juce::PopupMenu m, looper, view;
    looper.addItem (1, "Load demo groove into bank 1");
    looper.addItem (2, "Clear all looper banks");
    m.addSubMenu ("Looper", looper);
    view.addItem (10, "Show editor drawings / text", true, panel.cables().showAnnotations);
    view.addItem (11, "Translucent cables", true, panel.cables().cableAlpha < 0.8f);
    m.addSubMenu ("View", view);
    m.addItem (20, "Copy patch JSON to clipboard");
    m.addItem (21, "Paste patch JSON from clipboard");
    m.addSeparator();
    m.addItem (30, "Clear all MIDI assignments");
    m.addItem (31, "Restore default MIDI assignments");
    m.addItem (32, "Release latched sensors");
    m.addSeparator();
    m.addItem (40, "Open the online patch editor");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&menuBtn), [this] (int r)
    {
        auto& cl = panel.cables();
        switch (r)
        {
            case 1: proc.suspendProcessing (true); proc.engine.looper.loadDemoPattern(); proc.suspendProcessing (false); break;
            case 2: proc.suspendProcessing (true); proc.engine.looper.clearAll(); proc.suspendProcessing (false); break;
            case 10: cl.showAnnotations = ! cl.showAnnotations; cl.repaint(); break;
            case 11: cl.cableAlpha = cl.cableAlpha < 0.8f ? 0.85f : 0.45f; cl.repaint(); break;
            case 20: juce::SystemClipboard::copyTextToClipboard (proc.exportPatchJson()); status = "Patch JSON copied"; break;
            case 21:
            {
                const auto r2 = proc.importPatchJson (juce::SystemClipboard::getTextFromClipboard());
                status = r2.ok ? juce::String ("Pasted ") + juce::String ((int) r2.doc.cables.size()) + " cables" : r2.error;
                refreshFromPatch();
                break;
            }
            case 30: proc.engine.ui.clearLearn = true; break;
            case 31: proc.engine.setDefaultLearn(); break;
            case 32: panel.releaseLatches(); break;
            case 40: juce::URL ("https://p23.000fff.studio/").launchInDefaultBrowser(); break;
            default: break;
        }
        repaint();
    });
}

juce::AudioProcessorEditor* GotaPulseProcessor::createEditor() { return new GotaPulseEditor (*this); }
