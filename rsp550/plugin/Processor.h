#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#include "Resampler.h"
#include "Sysex.h"
#include <deque>

class RSP550Processor : public juce::AudioProcessor,
                        private juce::AudioProcessorValueTreeState::Listener,
                        private juce::AsyncUpdater
{
public:
    static constexpr int kSlots = 64; // host-automatable parameter slots for the current algorithm

    RSP550Processor();
    ~RSP550Processor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "RSP-550"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }   // SysEx requests to the unit
    double getTailLengthSeconds() const override { return 10.0; }
    int getNumPrograms() override { return rsp::Engine::kPrograms; }
    int getCurrentProgram() override { return engine.currentProgram() - 1; }
    void setCurrentProgram (int index) override { selectProgram (index + 1); }
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- Message-thread editing API (used by the editor) ----
    void selectProgram (int number);
    void setAlgorithm (int number);
    void setParam (int index, int value);
    void storeProgram (int number);
    void renameProgram (const juce::String& name);
    void setControlAssign (int slot, const rsp::ControlAssign& ca);
    void setBypassMode (rsp::BypassMode m);
    rsp::BypassMode bypassMode() { const juce::SpinLock::ScopedLockType sl (lock); return engine.bypassMode; }

    // Read-only snapshots for the UI.
    struct ParamView { rsp::ParamDef def; int value; };
    std::vector<ParamView> currentParams();
    int currentAlgorithm();
    juce::String programName (int number);
    rsp::Program editBuffer();
    void meters (float& l, float& r) const { l = meterL.load(); r = meterR.load(); }
    juce::String formatValue (int index, int value);

    // ---- SysEx (message thread) ----
    juce::String importSyx (const juce::File& f);           // returns a one-line summary
    bool exportBank (const juce::File& f);                  // programs 1-160 + edit buffer
    bool exportEditBuffer (const juce::File& f);            // the current program, to the temporary area
    void requestDumpFromUnit();                             // RQ1 for 1-160 on MIDI out
    void sendEditBufferToUnit();                            // DT1 to the unit's temporary area
    int deviceId = 0;                                       // unit's Device ID = its MIDI channel - 1
    juce::String sysexStatus;                               // last receive summary, for the UI

    juce::AudioProcessorValueTreeState apvts;
    std::function<void()> onProgramChanged; // UI rebuild hook (message thread)

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void parameterChanged (const juce::String& id, float value) override;
    void handleAsyncUpdate() override;
    void syncSlotsToHost();
    void handleMidi (const juce::MidiMessage& m);

    rsp::Engine engine;
    juce::SpinLock lock;
    RateAdapter rate;
    std::atomic<int> pendingProgram { 0 };
    std::atomic<bool> syncing { false };
    std::atomic<float> meterL { 0 }, meterR { 0 };
    std::atomic<bool> lastBypass { false };
    std::array<int, 128> programChangeMap {};

    // SysEx in: raw bytes collected on the audio thread, decoded on the message thread.
    juce::SpinLock sysexLock;
    std::vector<uint8_t> sysexIn;
    std::deque<rsp::sysex::Bytes> sysexOut;  // queued for MIDI out, >= 20 ms apart
    int samplesUntilNextSysex = 0;
    rsp::sysex::Receiver receiver;
    void applyReceived (const std::vector<rsp::sysex::Receiver::Result>& got, juce::String& summary);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RSP550Processor)
};
