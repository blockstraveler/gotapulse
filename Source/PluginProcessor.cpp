#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace gp;

juce::AudioProcessor::BusesProperties GotaPulseProcessor::makeBuses()
{
    auto st = juce::AudioChannelSet::stereo();
    return BusesProperties()
        .withInput ("Eurorack In", st, false)
        .withOutput ("Main", st, true)
        .withOutput ("BD", st, false)
        .withOutput ("BASS", st, false)
        .withOutput ("SD", st, false)
        .withOutput ("HHT", st, false)
        .withOutput ("FX (DLY/REV)", st, false)
        .withOutput ("Jacks 1-2", st, false)
        .withOutput ("Jacks 3-4", st, false)
        .withOutput ("Jacks 5-6", st, false);
}

GotaPulseProcessor::GotaPulseProcessor()
    : AudioProcessor (makeBuses()),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    for (int i = 0; i < NumParams; ++i)
        raw[(size_t) i] = apvts.getRawParameterValue (paramDef (i).id);
    publishNetlist();
}

juce::AudioProcessorValueTreeState::ParameterLayout GotaPulseProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int i = 0; i < NumParams; ++i)
    {
        const auto& d = paramDef (i);
        const juce::ParameterID id { d.id, 1 };
        if (d.numChoices > 0)
            layout.add (std::make_unique<juce::AudioParameterChoice> (id, d.name,
                            juce::StringArray::fromTokens (d.choices, "|", ""), (int) d.defaultValue));
        else
            layout.add (std::make_unique<juce::AudioParameterFloat> (id, d.name,
                            juce::NormalisableRange<float> (0.0f, 1.0f), d.defaultValue));
    }
    return layout;
}

bool GotaPulseProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono())
        return false;
    for (int i = 1; i < layouts.outputBuses.size(); ++i)
    {
        const auto& s = layouts.outputBuses.getReference (i);
        if (! s.isDisabled() && s != juce::AudioChannelSet::stereo() && s != juce::AudioChannelSet::mono())
            return false;
    }
    for (const auto& s : layouts.inputBuses)
        if (! s.isDisabled() && s != juce::AudioChannelSet::stereo() && s != juce::AudioChannelSet::mono())
            return false;
    return true;
}

void GotaPulseProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    midiScratch.reserve (2048);
    scratch.setSize (24, juce::jmax (1, samplesPerBlock));
}

void GotaPulseProcessor::readParams (float* dest) const
{
    for (int i = 0; i < NumParams; ++i) dest[i] = raw[(size_t) i]->load();
}

void GotaPulseProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (scratch.getNumSamples() < n) scratch.setSize (24, n, false, false, true);

    // pick up a new patch, if any
    {
        const juce::SpinLock::ScopedTryLockType tl (netLock);
        if (tl.isLocked() && pendingNet != nullptr)
        {
            retiredNet = std::move (activeNet);
            activeNet = std::move (pendingNet);
            engine.setNetlist (activeNet.get());
        }
    }

    // Eurorack input (copied first: input and output channels alias)
    float* inL = nullptr; float* inR = nullptr;
    if (getBus (true, 0) != nullptr && getBus (true, 0)->isEnabled())
    {
        auto in = getBusBuffer (buffer, true, 0);
        if (in.getNumChannels() > 0)
        {
            scratch.copyFrom (20, 0, in, 0, 0, n);
            scratch.copyFrom (21, 0, in, juce::jmin (1, in.getNumChannels() - 1), 0, n);
            inL = scratch.getWritePointer (20); inR = scratch.getWritePointer (21);
        }
    }

    midiScratch.clear();
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.getRawDataSize() >= 2 && midiScratch.size() < midiScratch.capacity())
        {
            const auto* d = m.getRawData();
            midiScratch.push_back ({ meta.samplePosition, d[0], d[1], m.getRawDataSize() > 2 ? d[2] : (uint8_t) 0 });
        }
    }

    HostTime ht;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto ppq = pos->getPpqPosition())
            {
                ht.valid = true;
                ht.ppq = *ppq;
                ht.playing = pos->getIsPlaying();
                ht.bpm = pos->getBpm().orFallback (120.0);
            }

    // map engine outputs to buses; disabled buses write into scratch
    buffer.clear();
    EngineOutputs eo;
    int scratchCh = 0;
    auto busPtr = [&] (int bus, int ch) -> float*
    {
        auto* b = getBus (false, bus);
        if (b != nullptr && b->isEnabled())
        {
            auto bb = getBusBuffer (buffer, false, bus);
            if (ch < bb.getNumChannels()) return bb.getWritePointer (ch);
            if (bb.getNumChannels() > 0 && ch > 0) return nullptr; // mono bus: right side dropped
        }
        return scratch.getWritePointer (scratchCh++);
    };
    eo.mainL = busPtr (OB_MAIN, 0);
    eo.mainR = busPtr (OB_MAIN, 1);
    if (eo.mainR == nullptr) eo.mainR = scratch.getWritePointer (scratchCh++);
    for (int v = 0; v < 4; ++v) eo.direct[v] = busPtr (OB_BD + v, 0);
    eo.fxL = busPtr (OB_FX, 0);
    eo.fxR = busPtr (OB_FX, 1);
    for (int j = 0; j < 6; ++j) eo.jack[j] = busPtr (OB_JACK12 + j / 2, j % 2);

    readParams (paramScratch);
    engine.process (n, paramScratch, inL, inR, midiScratch.data(), (int) midiScratch.size(), ht, eo);

    // per-voice buses are dual-mono
    for (int v = 0; v < 4; ++v)
    {
        auto* b = getBus (false, OB_BD + v);
        if (b != nullptr && b->isEnabled())
        {
            auto bb = getBusBuffer (buffer, false, OB_BD + v);
            if (bb.getNumChannels() > 1) bb.copyFrom (1, 0, bb, 0, 0, n);
        }
    }
    // mono main: sum
    {
        auto main = getBusBuffer (buffer, false, OB_MAIN);
        if (main.getNumChannels() == 1)
            main.addFrom (0, 0, eo.mainR, n, 1.0f), main.applyGain (0.5f);
    }
}

// ---------------------------------------------------------------------------
// Patch management
// ---------------------------------------------------------------------------
void GotaPulseProcessor::publishNetlist()
{
    std::vector<Cable> c;
    for (auto& pc : patch.cables) c.push_back ({ pc.a, pc.b });
    auto nl = Netlist::build (c);
    const juce::SpinLock::ScopedLockType sl (netLock);
    retiredNet.reset();
    pendingNet = std::move (nl);
    if (onPatchChanged) juce::MessageManager::callAsync ([this] { if (onPatchChanged) onPatchChanged(); });
}

void GotaPulseProcessor::setPatch (const PatchDocument& doc) { patch = doc; publishNetlist(); }

void GotaPulseProcessor::addCable (int a, int b, const juce::String& colour)
{
    if (a == b || a < 0 || b < 0) return;
    for (auto& c : patch.cables)
        if ((c.a == a && c.b == b) || (c.a == b && c.b == a)) return;
    patch.cables.push_back ({ a, b, colour });
    publishNetlist();
}

void GotaPulseProcessor::removeCable (int index)
{
    if (index >= 0 && index < (int) patch.cables.size())
    {
        patch.cables.erase (patch.cables.begin() + index);
        publishNetlist();
    }
}

void GotaPulseProcessor::removeCablesAt (int pin)
{
    patch.cables.erase (std::remove_if (patch.cables.begin(), patch.cables.end(),
                                        [pin] (const PatchCable& c) { return c.a == pin || c.b == pin; }),
                        patch.cables.end());
    publishNetlist();
}

void GotaPulseProcessor::clearCables() { patch.cables.clear(); publishNetlist(); }

std::vector<int> GotaPulseProcessor::getLearn() const
{
    std::vector<int> v;
    for (int i = 0; i < NumLearn; ++i) v.push_back (engine.ui.learn[i].load());
    return v;
}

void GotaPulseProcessor::setLearn (const std::vector<int>& v)
{
    for (int i = 0; i < NumLearn && i < (int) v.size(); ++i) engine.ui.learn[i] = v[(size_t) i];
}

juce::String GotaPulseProcessor::exportPatchJson()
{
    float pv[NumParams];
    readParams (pv);
    return exportEditorJson (patch, pv, getLearn());
}

ImportResult GotaPulseProcessor::importPatchJson (const juce::String& json)
{
    auto r = importEditorJson (json);
    if (! r.ok) return r;
    if (r.exactParams)
        for (int i = 0; i < NumParams; ++i) // start from defaults so the file fully defines the sound
            if (auto* p = apvts.getParameter (paramDef (i).id))
                p->setValueNotifyingHost (p->getDefaultValue());
    for (auto [idx, v] : r.paramValues)
        if (auto* p = apvts.getParameter (paramDef (idx).id))
            p->setValueNotifyingHost (p->convertTo0to1 (v));
    if (! r.learn.empty()) setLearn (r.learn);
    setPatch (r.doc);
    return r;
}

// ---------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------
void GotaPulseProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree state ("GotaPulse");
    state.setProperty ("version", 1, nullptr);
    state.appendChild (apvts.copyState(), nullptr);

    float pv[NumParams]; readParams (pv);
    state.setProperty ("patch", exportEditorJson (patch, pv, getLearn(), false), nullptr);

    // looper memory (gzip + base64)
    juce::MemoryOutputStream mos;
    {
        juce::GZIPCompressorOutputStream gz (mos, 9);
        auto& mem = engine.looper.memory();
        gz.write (mem.data(), mem.size());
    }
    state.setProperty ("looper", mos.getMemoryBlock().toBase64Encoding(), nullptr);
    state.setProperty ("bank", engine.looper.getBank(), nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void GotaPulseProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr) return;
    auto state = juce::ValueTree::fromXml (*xml);
    if (! state.hasType ("GotaPulse")) return;

    auto params = state.getChildWithName (apvts.state.getType());
    if (params.isValid()) apvts.replaceState (params);

    const auto json = state.getProperty ("patch").toString();
    if (json.isNotEmpty())
    {
        auto r = importEditorJson (json);
        if (r.ok)
        {
            if (! r.learn.empty()) setLearn (r.learn);
            setPatch (r.doc);
        }
    }

    juce::MemoryBlock mb;
    if (mb.fromBase64Encoding (state.getProperty ("looper").toString()))
    {
        juce::MemoryInputStream mis (mb, false);
        juce::GZIPDecompressorInputStream gz (mis);
        auto& mem = engine.looper.memory();
        gz.read (mem.data(), (int) mem.size());
    }
    engine.looper.setBank ((int) state.getProperty ("bank", 0));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GotaPulseProcessor(); }
