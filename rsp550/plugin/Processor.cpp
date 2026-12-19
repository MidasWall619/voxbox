#include "Processor.h"
#include "Editor.h"

using namespace rsp;

namespace {
juce::String slotId (int i) { return "slot" + juce::String (i + 1).paddedLeft ('0', 2); }
juce::String ctlId (int i) { return "ctl" + juce::String (i + 1); }
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout RSP550Processor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "input", 1 }, "Input Level",
                                                             juce::NormalisableRange<float> (-60.0f, 6.0f, 0.1f, 2.5f), 0.0f));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "bypass", 1 }, "Bypass", false));
    layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "program", 1 }, "Program", 1, Engine::kPrograms, 1));
    for (int i = 0; i < 4; ++i)
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { ctlId (i), 1 }, "Control " + juce::String (i + 1),
                                                                 juce::NormalisableRange<float> (0.0f, 1.0f), 0.0f));
    for (int i = 0; i < kSlots; ++i)
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { slotId (i), 1 }, "Param " + juce::String (i + 1),
                                                                 juce::NormalisableRange<float> (0.0f, 1.0f), 0.0f));
    return layout;
}

RSP550Processor::RSP550Processor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "RSP550", createLayout())
{
    for (int i = 0; i < 128; ++i) programChangeMap[static_cast<size_t> (i)] = i + 1; // factory map: PC n -> program n
    apvts.addParameterListener ("program", this);
    apvts.addParameterListener ("bypass", this);
    apvts.addParameterListener ("input", this);
    for (int i = 0; i < 4; ++i) apvts.addParameterListener (ctlId (i), this);
    for (int i = 0; i < kSlots; ++i) apvts.addParameterListener (slotId (i), this);
    sysexIn.reserve (1 << 16);
    syncSlotsToHost();
}

RSP550Processor::~RSP550Processor() { cancelPendingUpdate(); }

bool RSP550Processor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() && (l.getMainInputChannelSet() == juce::AudioChannelSet::stereo() || l.getMainInputChannelSet() == juce::AudioChannelSet::mono());
}

void RSP550Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    rate.prepare (sampleRate, samplesPerBlock);
    engine.reset();
    setLatencySamples (rate.latencySamples());
}

void RSP550Processor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isController())
    {
        const int cc = m.getControllerNumber();
        if (cc <= 31 || (cc >= 64 && cc <= 120)) engine.controlEvent (CtlSource::CC, cc, m.getControllerValue() / 127.0f);
    }
    else if (m.isPitchWheel()) engine.controlEvent (CtlSource::PitchBend, 0, m.getPitchWheelValue() / 16383.0f);
    else if (m.isChannelPressure()) engine.controlEvent (CtlSource::Aftertouch, 0, m.getChannelPressureValue() / 127.0f);
    else if (m.isNoteOn())
    {
        engine.controlEvent (CtlSource::NoteNumber, 0, m.getNoteNumber() / 127.0f, m.getNoteNumber());
        engine.controlEvent (CtlSource::Velocity, 0, m.getVelocity() / 127.0f);
    }
    else if (m.isSysEx())
    {
        const juce::SpinLock::ScopedLockType sl (sysexLock);
        if (sysexIn.size() + static_cast<size_t> (m.getRawDataSize()) <= sysexIn.capacity())
            sysexIn.insert (sysexIn.end(), m.getRawData(), m.getRawData() + m.getRawDataSize());
        triggerAsyncUpdate();
    }
    else if (m.isProgramChange())
    {
        pendingProgram = programChangeMap[static_cast<size_t> (m.getProgramChangeNumber() & 127)];
        triggerAsyncUpdate();
    }
}

void RSP550Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (getTotalNumInputChannels() == 1) buffer.copyFrom (1, 0, buffer, 0, 0, n);
    const juce::SpinLock::ScopedTryLockType sl (lock);
    if (! sl.isLocked()) { buffer.clear(); return; } // the program is being swapped on the message thread

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm()) engine.setHostTempo (*bpm);

    for (const auto meta : midi) handleMidi (meta.getMessage());
    midi.clear();
    {
        // SysEx out, at least 20 ms between packets as the unit requires.
        const juce::SpinLock::ScopedTryLockType ol (sysexLock);
        samplesUntilNextSysex -= n;
        if (ol.isLocked() && ! sysexOut.empty() && samplesUntilNextSysex <= 0)
        {
            const auto& m = sysexOut.front();
            midi.addEvent (m.data(), static_cast<int> (m.size()), 0);
            sysexOut.pop_front();
            samplesUntilNextSysex = static_cast<int> (getSampleRate() * 0.025);
        }
    }

    float* l = buffer.getWritePointer (0);
    float* r = buffer.getWritePointer (1);
    rate.process (l, r, n, [this] (float* a, float* b, int m) { engine.process (a, b, m); });
    meterL = std::max (engine.meterL, meterL.load() * 0.9f);
    meterR = std::max (engine.meterR, meterR.load() * 0.9f);
}

// ---------------------------------------------------------------------------
void RSP550Processor::parameterChanged (const juce::String& id, float value)
{
    if (id == "program") { pendingProgram = juce::roundToInt (value); triggerAsyncUpdate(); return; }
    const juce::SpinLock::ScopedLockType sl (lock);
    if (id == "bypass") { engine.setBypass (value > 0.5f); return; }
    if (id == "input") { engine.inputGainDb = value; return; }
    if (id.startsWith ("ctl")) { engine.performControl (id.getTrailingIntValue() - 1, value); return; }
    if (id.startsWith ("slot") && ! syncing)
    {
        const int i = id.getTrailingIntValue() - 1;
        const auto& defs = engine.algorithm().params();
        if (i < 0 || i >= static_cast<int> (defs.size())) return;
        const auto& d = defs[static_cast<size_t> (i)];
        engine.setParam (i, d.min + juce::roundToInt (value * static_cast<float> (d.max - d.min)));
    }
}

void RSP550Processor::handleAsyncUpdate()
{
    const int p = pendingProgram.exchange (0);
    if (p > 0 && p != engine.currentProgram()) selectProgram (p);

    std::vector<uint8_t> bytes;
    { const juce::SpinLock::ScopedLockType sl (sysexLock); bytes.swap (sysexIn); sysexIn.reserve (1 << 16); }
    if (! bytes.empty())
    {
        juce::String summary;
        applyReceived (receiver.feedStream (bytes.data(), bytes.size()), summary);
        if (summary.isNotEmpty()) sysexStatus = summary;
    }
}

// ---------------------------------------------------------------------------
// SysEx
void RSP550Processor::applyReceived (const std::vector<sysex::Receiver::Result>& got, juce::String& summary)
{
    if (got.empty()) return;
    int stored = 0; bool edit = false;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        for (const auto& r : got)
        {
            if (r.number == 0) { engine.loadEditBuffer (r.program); edit = true; }
            else if (r.number >= 1 && r.number <= 160) { engine.program (r.number) = r.program; ++stored; }
        }
        if (! edit && stored > 0 && engine.currentProgram() <= 160) engine.selectProgram (engine.currentProgram()); // hear the new data
    }
    summary = "Received " + juce::String (stored) + " program" + (stored == 1 ? "" : "s") + (edit ? " + edit buffer" : "");
    syncSlotsToHost();
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
    if (onProgramChanged) onProgramChanged();
}

juce::String RSP550Processor::importSyx (const juce::File& f)
{
    juce::MemoryBlock mb;
    if (! f.loadFileAsData (mb)) return "Could not read " + f.getFileName();
    sysex::Receiver rx;
    const auto got = rx.feedStream (static_cast<const uint8_t*> (mb.getData()), mb.getSize());
    juce::String summary;
    applyReceived (got, summary);
    if (got.empty()) summary = "No RSP-550 programs found in " + f.getFileName();
    if (rx.badChecksums) summary << " (" << rx.badChecksums << " bad checksums skipped)";
    sysexStatus = summary;
    return summary;
}

bool RSP550Processor::exportBank (const juce::File& f)
{
    sysex::Bytes b;
    { const juce::SpinLock::ScopedLockType sl (lock); b = sysex::exportBank (engine, deviceId, &engine.editBuffer()); }
    return f.replaceWithData (b.data(), b.size());
}

bool RSP550Processor::exportEditBuffer (const juce::File& f)
{
    sysex::Bytes b;
    { const juce::SpinLock::ScopedLockType sl (lock); b = sysex::programMessage (deviceId, 0, engine.editBuffer()); }
    return f.replaceWithData (b.data(), b.size());
}

void RSP550Processor::requestDumpFromUnit()
{
    const juce::SpinLock::ScopedLockType sl (sysexLock);
    for (auto& m : sysex::requestAll (deviceId)) sysexOut.push_back (std::move (m));
    sysexStatus = "Requested programs 1-160 from the unit (Device ID " + juce::String (deviceId + 1) + ")";
}

void RSP550Processor::sendEditBufferToUnit()
{
    sysex::Bytes b;
    { const juce::SpinLock::ScopedLockType sl (lock); b = sysex::programMessage (deviceId, 0, engine.editBuffer()); }
    const juce::SpinLock::ScopedLockType sl (sysexLock);
    sysexOut.push_back (std::move (b));
    sysexStatus = "Sent the current program to the unit's edit buffer";
}

void RSP550Processor::syncSlotsToHost()
{
    std::vector<float> norm (kSlots, 0.0f);
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        const auto& defs = engine.algorithm().params();
        for (size_t i = 0; i < defs.size() && i < kSlots; ++i)
        {
            const auto& d = defs[i];
            norm[i] = d.max > d.min ? static_cast<float> (engine.algorithm().value (static_cast<int> (i)) - d.min) / static_cast<float> (d.max - d.min) : 0.0f;
        }
    }
    syncing = true;
    for (int i = 0; i < kSlots; ++i)
        if (auto* p = apvts.getParameter (slotId (i))) p->setValueNotifyingHost (norm[static_cast<size_t> (i)]);
    syncing = false;
}

void RSP550Processor::selectProgram (int number)
{
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        engine.selectProgram (number);
        engine.reset();
    }
    if (auto* p = apvts.getParameter ("program"))
        if (juce::roundToInt (p->convertFrom0to1 (p->getValue())) != number) p->setValueNotifyingHost (p->convertTo0to1 (static_cast<float> (number)));
    syncSlotsToHost();
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
    if (onProgramChanged) onProgramChanged();
}

void RSP550Processor::setAlgorithm (int number)
{
    { const juce::SpinLock::ScopedLockType sl (lock); engine.setAlgorithm (number); engine.reset(); }
    syncSlotsToHost();
    if (onProgramChanged) onProgramChanged();
}

void RSP550Processor::setParam (int index, int value)
{
    float norm = 0;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        engine.setParam (index, value);
        const auto& d = engine.algorithm().params()[static_cast<size_t> (index)];
        norm = d.max > d.min ? static_cast<float> (engine.algorithm().value (index) - d.min) / static_cast<float> (d.max - d.min) : 0.0f;
    }
    if (index < kSlots)
        if (auto* p = apvts.getParameter (slotId (index))) { syncing = true; p->setValueNotifyingHost (norm); syncing = false; }
}

void RSP550Processor::storeProgram (int number)
{
    { const juce::SpinLock::ScopedLockType sl (lock); engine.memoryProtect = false; engine.storeCurrent (number); }
    if (auto* p = apvts.getParameter ("program")) p->setValueNotifyingHost (p->convertTo0to1 (static_cast<float> (engine.currentProgram())));
    if (onProgramChanged) onProgramChanged();
}

void RSP550Processor::renameProgram (const juce::String& name)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    engine.editBuffer().name = name.substring (0, 16).toStdString();
}

void RSP550Processor::setControlAssign (int slot, const ControlAssign& ca)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    if (slot >= 0 && slot < 4) engine.editBuffer().controls[static_cast<size_t> (slot)] = ca;
}

void RSP550Processor::setBypassMode (BypassMode m) { const juce::SpinLock::ScopedLockType sl (lock); engine.bypassMode = m; }

std::vector<RSP550Processor::ParamView> RSP550Processor::currentParams()
{
    const juce::SpinLock::ScopedLockType sl (lock);
    std::vector<ParamView> v;
    const auto& defs = engine.algorithm().params();
    for (size_t i = 0; i < defs.size(); ++i) v.push_back ({ defs[i], engine.editBuffer().values[i] });
    return v;
}

int RSP550Processor::currentAlgorithm() { const juce::SpinLock::ScopedLockType sl (lock); return engine.algorithm().number(); }
rsp::Program RSP550Processor::editBuffer() { const juce::SpinLock::ScopedLockType sl (lock); return engine.editBuffer(); }

juce::String RSP550Processor::programName (int number)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    return juce::String (engine.program (number).name);
}

const juce::String RSP550Processor::getProgramName (int index) { return juce::String (index + 1).paddedLeft ('0', 3) + " " + programName (index + 1); }

juce::String RSP550Processor::formatValue (int index, int value)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    const auto& defs = engine.algorithm().params();
    if (index < 0 || index >= static_cast<int> (defs.size())) return {};
    return juce::String (defs[static_cast<size_t> (index)].fmt (value));
}

// ---------------------------------------------------------------------------
// State: the whole 160-program user memory, the edit buffer and settings.
static juce::XmlElement* programToXml (const Program& p, const juce::String& tag)
{
    auto* x = new juce::XmlElement (tag);
    x->setAttribute ("name", juce::String (p.name));
    x->setAttribute ("algorithm", p.algorithm);
    juce::StringArray vals; for (int v : p.values) vals.add (juce::String (v));
    x->setAttribute ("values", vals.joinIntoString (","));
    for (int i = 0; i < 4; ++i)
    {
        const auto& c = p.controls[static_cast<size_t> (i)];
        auto* e = x->createNewChildElement ("control");
        e->setAttribute ("source", static_cast<int> (c.source)); e->setAttribute ("cc", c.cc);
        e->setAttribute ("target", c.target); e->setAttribute ("min", c.min); e->setAttribute ("max", c.max);
        e->setAttribute ("mode", static_cast<int> (c.mode));
    }
    return x;
}

static void programFromXml (const juce::XmlElement& x, Program& p)
{
    p.name = x.getStringAttribute ("name").toStdString();
    p.algorithm = x.getIntAttribute ("algorithm", 161);
    p.values.clear();
    for (auto& s : juce::StringArray::fromTokens (x.getStringAttribute ("values"), ",", "")) p.values.push_back (s.getIntValue());
    int i = 0;
    for (auto* e : x.getChildWithTagNameIterator ("control"))
    {
        if (i >= 4) break;
        auto& c = p.controls[static_cast<size_t> (i++)];
        c.source = static_cast<CtlSource> (e->getIntAttribute ("source")); c.cc = e->getIntAttribute ("cc", 1);
        c.target = e->getIntAttribute ("target", -1); c.min = e->getIntAttribute ("min"); c.max = e->getIntAttribute ("max");
        c.mode = static_cast<SwitchMode> (e->getIntAttribute ("mode"));
    }
}

void RSP550Processor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::XmlElement root ("RSP550State");
    root.setAttribute ("version", 1);
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        root.setAttribute ("current", engine.currentProgram());
        root.setAttribute ("bypassMode", static_cast<int> (engine.bypassMode));
        root.setAttribute ("deviceId", deviceId);
        root.addChildElement (programToXml (engine.editBuffer(), "edit"));
        auto* mem = root.createNewChildElement ("memory");
        for (int n = 1; n <= 160; ++n) { auto* x = programToXml (engine.program (n), "program"); x->setAttribute ("number", n); mem->addChildElement (x); }
    }
    root.addChildElement (apvts.copyState().createXml().release());
    copyXmlToBinary (root, dest);
}

void RSP550Processor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (! xml || ! xml->hasTagName ("RSP550State")) return;
    if (auto* p = xml->getChildByName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*p));
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        if (auto* mem = xml->getChildByName ("memory"))
            for (auto* x : mem->getChildWithTagNameIterator ("program"))
            {
                const int n = x->getIntAttribute ("number");
                if (n >= 1 && n <= 160) programFromXml (*x, engine.program (n));
            }
        engine.bypassMode = static_cast<BypassMode> (xml->getIntAttribute ("bypassMode"));
        deviceId = juce::jlimit (0, 15, xml->getIntAttribute ("deviceId", 0));
        engine.selectProgram (xml->getIntAttribute ("current", 1));
        if (auto* e = xml->getChildByName ("edit"))
        {
            Program p; programFromXml (*e, p);
            if (p.algorithm != engine.algorithm().number()) engine.setAlgorithm (p.algorithm);
            engine.editBuffer() = p;
            for (size_t i = 0; i < p.values.size(); ++i) engine.setParam (static_cast<int> (i), p.values[i]);
        }
    }
    juce::MessageManager::callAsync ([this] { syncSlotsToHost(); if (onProgramChanged) onProgramChanged(); });
}

juce::AudioProcessorEditor* RSP550Processor::createEditor() { return new RSP550Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RSP550Processor(); }
