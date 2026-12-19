// RSP-550 fader panel: every parameter of the current algorithm is a vertical
// fader (or a switch), all visible at once, grouped into colour-coded sections
// in signal order. No menu diving.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Processor.h"

class FaderLookAndFeel : public juce::LookAndFeel_V4
{
public:
    FaderLookAndFeel();
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
};

// One fader (or switch) bound to a parameter index of the current algorithm.
class ParamStrip : public juce::Component
{
public:
    ParamStrip (RSP550Processor&, int index, const rsp::ParamDef&, int value, juce::Colour accent);
    void resized() override;
    void paint (juce::Graphics&) override;
    void refresh (int value);   // external change (MIDI, automation, program change)
    int index() const { return idx; }
    static constexpr int kWidth = 58;

private:
    RSP550Processor& proc;
    int idx;
    rsp::ParamDef def;
    juce::Colour accent;
    juce::Slider fader;
    juce::ToggleButton toggle;
    juce::Label value, name;
    int last = 0;
    void setFromUser (int v);
    juce::String text (int v) const;
};

// A colour-coded block: title bar plus a row of strips.
class SectionPanel : public juce::Component
{
public:
    SectionPanel (juce::String t, juce::Colour c) : title (std::move (t)), colour (c) {}
    void paint (juce::Graphics&) override;
    void resized() override;
    std::vector<std::unique_ptr<ParamStrip>> strips;
    int preferredWidth() const { return 12 + static_cast<int> (strips.size()) * ParamStrip::kWidth; }

private:
    juce::String title;
    juce::Colour colour;
};

// Performance fader = one Control Assign slot of the program.
class PerformanceStrip : public juce::Component
{
public:
    PerformanceStrip (RSP550Processor&, int slot);
    void resized() override;
    void paint (juce::Graphics&) override;
    void reload();                 // after a program / algorithm change

private:
    RSP550Processor& proc;
    int slot;
    juce::Slider fader;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
    juce::ComboBox source, cc, target;
    juce::Slider lo, hi;
    juce::Label title;
    bool loading = false;
    void push();
};

class RSP550Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RSP550Editor (RSP550Processor&);
    ~RSP550Editor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void rebuild();
    void fillProgramBox();

    RSP550Processor& proc;
    FaderLookAndFeel laf;

    juce::ComboBox programBox, algorithmBox, bypassModeBox, storeTarget;
    juce::TextEditor nameEdit;
    juce::TextButton storeButton { "STORE" }, sysexButton { "SYSEX" };
    juce::Label statusLine;
    std::unique_ptr<juce::FileChooser> chooser;
    void showSysexMenu();
    juce::ToggleButton bypassButton { "BYPASS" };
    juce::Slider inputKnob;
    juce::Label inputLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inputAttach;

    juce::Viewport viewport;
    juce::Component content;
    std::vector<std::unique_ptr<SectionPanel>> sections;
    std::array<std::unique_ptr<PerformanceStrip>, 4> perf;

    float meterL = 0, meterR = 0;
    juce::Rectangle<int> meterArea;
    int refreshTick = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RSP550Editor)
};
